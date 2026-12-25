// Atlas board adapter. The game worker owns all game state and NVS I/O.
#include "tide_game.h"

#include "bsp_battery.h"
#include "bsp_button.h"
#include "bsp_display.h"
#include "bsp_pins.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include <stddef.h>

enum { FRAME_MS = 80, SAVE_MS = 120000, DIM_MS = 120000, STRIP_ROWS = 16 };
static const char *TAG = "atlas";

// The NVS blob CRC covers both generation and game data. Never retire the
// previous valid slot until the other slot has been successfully committed.
static const char *const slots[] = { "sea0", "sea1" };
static nvs_handle_t store;
static uint32_t last_generation;
static struct {
    uint32_t generation;
    uint8_t data[SAVE_LIMIT];
} record;

static bool restore_game(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_OK) err = nvs_open("atlas", NVS_READWRITE, &store);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Storage unavailable: %s", esp_err_to_name(err));
        return false;
    }
    bool saved = false, loaded = false;
    for (int i = 0; i < 2; ++i) {
        size_t size = sizeof(record);
        err = nvs_get_blob(store, slots[i], &record, &size);
        if (err == ESP_ERR_NVS_NOT_FOUND) continue;
        saved = true;
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "Slot %d unreadable: %s", i, esp_err_to_name(err));
            continue;
        }
        if (size <= sizeof(record.generation) || (record.generation & 1u) != (unsigned)i)
            continue;
        // Serial-number comparison also handles a wrapping generation.
        if (loaded && record.generation - last_generation >= 0x80000000u) continue;
        if (game_load(record.data, size - sizeof(record.generation))) {
            loaded = true;
            last_generation = record.generation;
        }
    }
    if (saved && !loaded) {
        ESP_LOGW(TAG, "No compatible save. Preserving existing slots");
        return false;
    }
    return true;
}

static bool checkpoint(void)
{
    const uint32_t len = game_save(record.data, sizeof(record.data));
    if (!len || len > sizeof(record.data)) return false;
    record.generation = last_generation + 1;
    // A v2 slot uses nearly two NVS pages. Retire only the stale slot,
    // keeping the newest committed world intact through a power failure.
    const char *next = slots[record.generation & 1u];
    esp_err_t err=nvs_erase_key(store,next);
    if(err==ESP_OK)err=nvs_commit(store);
    if(err!=ESP_OK && err!=ESP_ERR_NVS_NOT_FOUND){
        ESP_LOGW(TAG,"Could not rotate save slot (%s)",esp_err_to_name(err));
        return false;
    }
    err = nvs_set_blob(store, next, &record,
                                 sizeof(record.generation) + len);
    if (err == ESP_OK) err = nvs_commit(store);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Checkpoint failed: %s", esp_err_to_name(err));
        return false;
    }
    last_generation = record.generation;
    return true;
}

static DMA_ATTR uint16_t strip[STRIP_ROWS][BSP_LCD_W];
static SemaphoreHandle_t completed;

static bool IRAM_ATTR strip_done(esp_lcd_panel_io_handle_t io,
                                 esp_lcd_panel_io_event_data_t *event, void *ctx)
{
    BaseType_t wake = pdFALSE;
    xSemaphoreGiveFromISR((SemaphoreHandle_t)ctx, &wake);
    return wake == pdTRUE;
}

static esp_err_t present(const uint16_t *pixels)
{
    const int r = BSP_LVGL_SCREEN_RADIUS;
    for (int y = 0; y < BSP_LCD_H; y += STRIP_ROWS) {
        int rows = BSP_LCD_H - y;
        if (rows > STRIP_ROWS) rows = STRIP_ROWS;
        for (int row = 0; row < rows; ++row) {
            const int py = y + row;
            uint16_t *dst = strip[row];
            for (int x = 0; x < BSP_LCD_W; ++x)
                dst[x] = __builtin_bswap16(pixels[py * BSP_LCD_W + x]);
            // Match the BSP's rounded screen even when LVGL is not active.
            if (py < r || py >= BSP_LCD_H - r) {
                const int dy = py < r ? r - py : py - (BSP_LCD_H - 1 - r);
                for (int x = 0; (r - x) * (r - x) + dy * dy > r * r; ++x)
                    dst[x] = dst[BSP_LCD_W - 1 - x] = 0;
            }
        }
        esp_err_t err = esp_lcd_panel_draw_bitmap(bsp_display_panel(), 0, y,
                                                  BSP_LCD_W, y + rows, strip);
        if (err != ESP_OK) return err;
        // Exactly one outstanding transfer. On timeout the strip stays owned
        // by DMA and the caller stops submitting frames.
        if (xSemaphoreTake(completed, pdMS_TO_TICKS(250)) != pdTRUE)
            return ESP_ERR_TIMEOUT;
    }
    return ESP_OK;
}

typedef struct { bsp_btn_t key; bsp_btn_ev_t event; } Button;

static void on_key(bsp_btn_t key, bsp_btn_ev_t event, void *ctx)
{
    if (event != BSP_BTN_PRESS && event != BSP_BTN_LONG && event != BSP_BTN_RELEASE)
        return;
    const Button input = { key, event };
    xQueueSend((QueueHandle_t)ctx, &input, 0);
}

static bool handle_keys(QueueHandle_t keys)
{
    static bool pressed[BSP_BTN_COUNT];
    Button b;
    bool active = false;
    while (xQueueReceive(keys, &b, 0) == pdTRUE) {
        if ((unsigned)b.key >= BSP_BTN_COUNT) continue;
        active = true;
        if (b.event == BSP_BTN_PRESS) {
            pressed[b.key] = true;
        } else if (pressed[b.key]) {
            pressed[b.key] = false;
            game_input((int)b.key + (b.event == BSP_BTN_LONG ? 3 : 0));
        }
    }
    return active;
}

static void sample_battery(void *ctx)
{
    // The BSP initializes shared I2C. A cold gauge may take several seconds.
    const esp_err_t err = bsp_battery_init();
    if (err != ESP_OK && err != ESP_ERR_TIMEOUT) {
        ESP_LOGW(TAG, "No battery reading: %s", esp_err_to_name(err));
        vTaskDelete(NULL);
        return;
    }
    for (;;) {
        const int soc = bsp_battery_soc();
        xQueueOverwrite((QueueHandle_t)ctx, &soc);
        vTaskDelay(pdMS_TO_TICKS(15000));
    }
}

static void run_game(void *arg)
{
    game_init(715u);
    const bool writable = restore_game();
    bool save_error = !writable;
    const QueueHandle_t keys = xQueueCreate(24, sizeof(Button));
    completed = xSemaphoreCreateBinary();
    if (!keys || !completed) {
        ESP_LOGE(TAG, "Insufficient memory for device queues");
        vTaskDelete(NULL);
        return;
    }
    const esp_lcd_panel_io_callbacks_t callbacks = { .on_color_trans_done = strip_done };
    ESP_ERROR_CHECK(bsp_display_init());
    ESP_ERROR_CHECK(esp_lcd_panel_io_register_event_callbacks(bsp_display_io(), &callbacks,
                                                             completed));
    ESP_ERROR_CHECK(bsp_button_init(on_key, keys));
    const QueueHandle_t gauge = xQueueCreate(1, sizeof(int));
    if (!gauge || xTaskCreate(sample_battery, "tide_soc", 4096, gauge, 2, NULL) != pdPASS)
        ESP_LOGW(TAG, "Battery monitoring unavailable");
    int soc = -1, brightness = 0;
    uint32_t previous = esp_timer_get_time() / 1000;
    uint32_t idle_since = previous, saved_at = previous;
    ESP_LOGI(TAG, "Free internal heap %u, largest DMA block %u",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_DMA));
    for (;;) {
        const TickType_t start = xTaskGetTickCount();
        const uint32_t now = esp_timer_get_time() / 1000;
        game_tick(now - previous);
        previous = now;
        if (handle_keys(keys)) idle_since = now;
        if (gauge) xQueueReceive(gauge, &soc, 0);
        if (game_save_requested() || now - saved_at >= SAVE_MS) {
            save_error = !writable || !checkpoint();
            saved_at = now;
        }
        game_status(soc, save_error);
        esp_err_t err = present(game_draw());
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "LCD stopped: %s", esp_err_to_name(err));
            vTaskDelete(NULL);
            return;
        }
        int target = now - idle_since >= DIM_MS ? 34 : 74;
        if (target != brightness) {
            bsp_display_backlight(target);
            brightness = target;
        }
        const TickType_t spent = xTaskGetTickCount() - start;
        const TickType_t budget = pdMS_TO_TICKS(FRAME_MS);
        vTaskDelay(spent < budget ? budget - spent : 1);
    }
}

void app_main(void)
{
    if (xTaskCreate(run_game, "atlas", 12 * 1024, NULL, 4, NULL) != pdPASS)
        ESP_LOGE(TAG, "Insufficient memory for the game worker");
}

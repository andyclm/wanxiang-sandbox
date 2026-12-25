idf_component_register(
    SRCS "tide_device.c"
         "tide_model.c"
         "tide_land.c"
         "tide_civ.c"
         "tide_life.c"
         "tide_era.c"
         "tide_wild.c"
         "tide_game.c"
         "tide_art.c"
         "tide_font.c"
    INCLUDE_DIRS "."
    REQUIRES bsp esp_hw_support esp_lcd esp_timer nvs_flash
)

# Keep the per-pixel map shader and simulation fast on the single-core C3.
target_compile_options(${COMPONENT_LIB} PRIVATE -O2)

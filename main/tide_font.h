#pragma once
#include <stdint.h>
// 16x16 tile, 4 bpp grayscale, 8 bytes per row.
typedef struct { uint16_t code, advance; uint8_t data[128]; } TideGlyph;
extern const TideGlyph tide_glyphs[];
extern const unsigned tide_glyph_count;

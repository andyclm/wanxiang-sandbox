#pragma once
#include <stdint.h>
// 16×16 栅格，灰度 4 bpp，每行 8 字节。
typedef struct { uint16_t code, advance; uint8_t data[128]; } TideGlyph;
extern const TideGlyph tide_glyphs[];
extern const unsigned tide_glyph_count;

/* Tiny 160x80 RGB565 framebuffer renderer. Portable C: no ESP-IDF dependency.
 * emulator/gfx.js mirrors this file line by line; keep both in sync. */
#pragma once
#include <stdint.h>

#define GFX_W 160
#define GFX_H 80

extern uint16_t gfx_fb[GFX_W * GFX_H];

void gfx_clear(uint16_t c);
void gfx_pixel(int x, int y, uint16_t c);
void gfx_fill(int x, int y, int w, int h, uint16_t c);
void gfx_rect(int x, int y, int w, int h, uint16_t c);
void gfx_hline(int x, int y, int w, uint16_t c);
void gfx_vline(int x, int y, int h, uint16_t c);

/* Mix two colors: t = 0 gives a, t = 255 gives b. */
uint16_t gfx_lerp(uint16_t a, uint16_t b, int t);

/* Fade a region toward color `to`: t = 255 keeps pixels, t = 0 gives `to`. */
void gfx_fade_rect(int x, int y, int w, int h, uint16_t to, int t);

/* Palette sprite (SPR_PAL), index 0 is transparent. Draws columns < max_col
 * only; max_col < 0 draws the whole sprite. */
void gfx_sprite(int x, int y, const uint8_t *spr, int w, int h, int max_col);

/* 5x7 font. scale multiplies the glyph, gap is the pixel space between glyphs.
 * max_chars < 0 draws the whole string (used for typewriter effects). */
int gfx_text_width(const char *s, int scale, int gap);
void gfx_text(int x, int y, const char *s, uint16_t c, int scale, int gap, int max_chars);
void gfx_text_center(int cx, int y, const char *s, uint16_t c, int scale, int gap, int max_chars);

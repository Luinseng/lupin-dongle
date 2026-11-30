#include "gfx.h"
#include "assets.h"
#include <string.h>

uint16_t gfx_fb[GFX_W * GFX_H];

void gfx_clear(uint16_t c)
{
    for (int i = 0; i < GFX_W * GFX_H; i++) {
        gfx_fb[i] = c;
    }
}

void gfx_pixel(int x, int y, uint16_t c)
{
    if (x < 0 || y < 0 || x >= GFX_W || y >= GFX_H) {
        return;
    }
    gfx_fb[y * GFX_W + x] = c;
}

void gfx_fill(int x, int y, int w, int h, uint16_t c)
{
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w > GFX_W ? GFX_W : x + w;
    int y1 = y + h > GFX_H ? GFX_H : y + h;
    for (int yy = y0; yy < y1; yy++) {
        for (int xx = x0; xx < x1; xx++) {
            gfx_fb[yy * GFX_W + xx] = c;
        }
    }
}

void gfx_hline(int x, int y, int w, uint16_t c)
{
    gfx_fill(x, y, w, 1, c);
}

void gfx_vline(int x, int y, int h, uint16_t c)
{
    gfx_fill(x, y, 1, h, c);
}

void gfx_rect(int x, int y, int w, int h, uint16_t c)
{
    gfx_hline(x, y, w, c);
    gfx_hline(x, y + h - 1, w, c);
    gfx_vline(x, y, h, c);
    gfx_vline(x + w - 1, y, h, c);
}

uint16_t gfx_lerp(uint16_t a, uint16_t b, int t)
{
    int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31;
    int br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
    int r = ar + (br - ar) * t / 255;
    int g = ag + (bg - ag) * t / 255;
    int bl = ab + (bb - ab) * t / 255;
    return (uint16_t)((r << 11) | (g << 5) | bl);
}

void gfx_fade_rect(int x, int y, int w, int h, uint16_t to, int t)
{
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w > GFX_W ? GFX_W : x + w;
    int y1 = y + h > GFX_H ? GFX_H : y + h;
    for (int yy = y0; yy < y1; yy++) {
        for (int xx = x0; xx < x1; xx++) {
            uint16_t *p = &gfx_fb[yy * GFX_W + xx];
            *p = gfx_lerp(to, *p, t);
        }
    }
}

void gfx_sprite(int x, int y, const uint8_t *spr, int w, int h, int max_col)
{
    int cols = (max_col < 0 || max_col > w) ? w : max_col;
    for (int yy = 0; yy < h; yy++) {
        for (int xx = 0; xx < cols; xx++) {
            uint8_t v = spr[yy * w + xx];
            if (v) {
                gfx_pixel(x + xx, y + yy, SPR_PAL[v]);
            }
        }
    }
}

static int glyph_index(unsigned char ch)
{
    if (ch >= 'a' && ch <= 'z') {
        ch = (unsigned char)(ch - 32);
    }
    if (ch < 32 || ch > 95) {
        ch = '?';
    }
    return ch - 32;
}

int gfx_text_width(const char *s, int scale, int gap)
{
    int n = (int)strlen(s);
    return n == 0 ? 0 : n * 5 * scale + (n - 1) * gap;
}

void gfx_text(int x, int y, const char *s, uint16_t c, int scale, int gap, int max_chars)
{
    for (int i = 0; s[i] != '\0'; i++) {
        if (max_chars >= 0 && i >= max_chars) {
            break;
        }
        const uint8_t *g = FONT5X7[glyph_index((unsigned char)s[i])];
        int gx = x + i * (5 * scale + gap);
        for (int row = 0; row < 7; row++) {
            for (int col = 0; col < 5; col++) {
                if ((g[row] >> (4 - col)) & 1) {
                    gfx_fill(gx + col * scale, y + row * scale, scale, scale, c);
                }
            }
        }
    }
}

void gfx_text_center(int cx, int y, const char *s, uint16_t c, int scale, int gap, int max_chars)
{
    gfx_text(cx - gfx_text_width(s, scale, gap) / 2, y, s, c, scale, gap, max_chars);
}

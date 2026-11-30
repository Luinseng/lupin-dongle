#include "ui.h"
#include "gfx.h"
#include "assets.h"
#include <stdio.h>
#include <string.h>

#define BOOK_X 6
#define BOOK_Y 8
#define BOOK_W 47
#define BOOK_H 64
#define CX 107  /* center of the text column right of the book */

static int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static void draw_diamond(int x, int y, uint16_t c)
{
    gfx_pixel(x, y - 1, c);
    gfx_pixel(x - 1, y, c);
    gfx_pixel(x, y, c);
    gfx_pixel(x + 1, y, c);
    gfx_pixel(x, y + 1, c);
}

/* cover_w: 44 = closed book, less while the cover opens, 0 = open page. */
static void draw_book(int x, int y, int cover_w)
{
    int spine = cover_w < 5 ? cover_w : 5;

    gfx_fill(x + 3, y + 2, 44, 62, C_PAGE);
    gfx_vline(x + 45, y + 3, 60, C_PAGE_DK);
    gfx_hline(x + 4, y + 63, 42, C_PAGE_DK);
    if (cover_w < 44) {
        for (int i = 0; i < 9; i++) {
            gfx_hline(x + 8, y + 10 + i * 5, (i % 3 == 2) ? 22 : 34, C_PAGE_DK);
        }
    }
    if (cover_w <= 0) {
        return;
    }
    gfx_fill(x, y, cover_w, 62, C_BURG);
    gfx_fill(x, y, spine, 62, C_BURG_DK);
    gfx_fill(x, y + 5, spine, 2, C_GOLD);
    gfx_fill(x, y + 55, spine, 2, C_GOLD);
    if (cover_w < 44) {
        return;
    }
    gfx_rect(x + 7, y + 3, 34, 56, C_GOLD);
    gfx_rect(x + 9, y + 5, 30, 37, C_GOLD_DK);
    gfx_fill(x + 12, y + 8, 24, 31, C_IVORY);
    gfx_pixel(x + 12, y + 8, C_BURG);
    gfx_pixel(x + 13, y + 8, C_BURG);
    gfx_pixel(x + 12, y + 9, C_BURG);
    gfx_pixel(x + 34, y + 8, C_BURG);
    gfx_pixel(x + 35, y + 8, C_BURG);
    gfx_pixel(x + 35, y + 9, C_BURG);
    gfx_sprite(x + 12, y + 11, SPR_LUPIN, SPR_LUPIN_W, SPR_LUPIN_H, -1);
    gfx_text_center(x + 24, y + 44, "LUPIN", C_GOLD, 1, 1, -1);
    gfx_hline(x + 16, y + 53, 17, C_GOLD_DK);
    draw_diamond(x + 24, y + 53, C_GOLD);
}

/* Sparkle on the monocle lens; p is ms since the sparkle started. */
static void draw_glint(uint32_t p)
{
    int gx = BOOK_X + 12 + 9;
    int gy = BOOK_Y + 11 + 12;
    int r;

    if (p >= 240u) {
        return;
    }
    r = p < 120u ? 2 : 1;
    for (int i = -r; i <= r; i++) {
        gfx_pixel(gx + i, gy, C_WHITE);
        gfx_pixel(gx, gy + i, C_WHITE);
    }
}

static void draw_wordmark(int arsene, int lupin, int half, int sub_t, int diamond)
{
    gfx_text_center(CX, 10, "ARSENE", C_GOLD, 1, 2, arsene);
    gfx_text_center(CX + 1, 21, "LUPIN", C_BURG, 3, 3, lupin);
    gfx_text_center(CX, 20, "LUPIN", C_IVORY, 3, 3, lupin);
    if (half > 0) {
        gfx_hline(CX - half, 45, half * 2 + 1, C_GOLD_DK);
    }
    if (diamond) {
        draw_diamond(CX, 45, C_GOLD);
    }
    if (sub_t > 0) {
        uint16_t c = gfx_lerp(C_BG, C_IVORY_DIM, sub_t);
        gfx_text_center(CX, 50, "GENTLEMAN", c, 1, 1, -1);
        gfx_text_center(CX, 59, "CAMBRIOLEUR", c, 1, 1, -1);
    }
}

static void screen_splash(uint32_t t)
{
    int ti = t > 100000u ? 100000 : (int)t;

    gfx_clear(C_BG);
    draw_book(BOOK_X, BOOK_Y, 44);
    if (ti < 700) {
        gfx_fade_rect(BOOK_X, BOOK_Y, BOOK_W, BOOK_H, C_BG, ti * 255 / 700);
    }
    draw_wordmark(ti < 700 ? 0 : clampi((ti - 700) / 50 + 1, 0, 6),
                  ti < 1000 ? 0 : clampi((ti - 1000) / 100 + 1, 0, 5),
                  ti < 1500 ? 0 : clampi((ti - 1500) * 30 / 300, 0, 30),
                  ti < 1800 ? 0 : clampi((ti - 1800) * 255 / 600, 0, 255),
                  ti >= 1800);
    if (ti >= 2400) {
        draw_glint((uint32_t)(ti - 2400));
    }
}

static void screen_idle(uint32_t t)
{
    uint32_t p = t % 3000u;

    gfx_clear(C_BG);
    draw_book(BOOK_X, BOOK_Y, 44);
    draw_wordmark(-1, -1, 30, 255, 1);
    if ((t / 600u) % 2u == 0u) {
        gfx_text_center(CX, 70, "PREMI BOOT", C_GREEN, 1, 1, -1);
    }
    if (p >= 1200u) {
        draw_glint(p - 1200u);
    }
}

static void screen_open(uint32_t t)
{
    gfx_clear(C_BG);
    if (t < 500u) {
        int ti = (int)t;
        int f = 255 - clampi(ti * 255 / 400, 0, 255);
        draw_book(BOOK_X, BOOK_Y, 44 * (500 - ti) / 500);
        if (f > 0) {
            draw_wordmark(-1, -1, 30, 255, 1);
            gfx_fade_rect(56, 0, 104, GFX_H, C_BG, f);
        }
    } else if (t < UI_OPEN_MS) {
        int wx = clampi(((int)t - 500) * 160 / 300, 0, 160);
        draw_book(BOOK_X, BOOK_Y, 0);
        gfx_fill(0, 0, wx, GFX_H, C_BG);
        gfx_vline(wx, 0, GFX_H, C_GREEN);
        gfx_vline(wx - 1, 0, GFX_H, C_GREEN_MID);
    } else {
        /* Still waiting for the PC: show that the dongle is connecting. */
        char buf[20];
        int dots = (int)((t / 400u) % 4u);
        snprintf(buf, sizeof buf, "CONNESSIONE%.*s", dots, "...");
        gfx_sprite(80 - SPR_HAT_W / 2, 28, SPR_HAT, SPR_HAT_W, SPR_HAT_H, -1);
        gfx_text(80 - gfx_text_width("CONNESSIONE...", 1, 1) / 2, 42, buf, C_IVORY_DIM, 1, 1, -1);
    }
}

/* Keep the end of long paths: the file name matters more than the folder. */
static void fit_name(char *dst, const char *src)
{
    size_t n = strlen(src);
    if (n <= 25) {
        memcpy(dst, src, n + 1);
        return;
    }
    memcpy(dst, "...", 3);
    memcpy(dst + 3, src + n - 22, 23);
}

static void screen_loading(uint32_t t, const ui_model_t *m)
{
    char buf[48];
    int pm = clampi((int)m->progress_pm, 0, 1000);
    int fw = 150 * pm / 1000;
    int off = (int)((t / 50u) % 8u);
    int dots = (int)((t / 400u) % 4u);
    int w1, w2;

    gfx_clear(C_BG);
    gfx_sprite(4, 2, SPR_HAT, SPR_HAT_W, SPR_HAT_H, -1);
    snprintf(buf, sizeof buf, "%s%.*s", m->demo ? "DEMO" : "CARICAMENTO", dots, "...");
    gfx_text(16, 3, buf, C_GREEN, 1, 1, -1);
    snprintf(buf, sizeof buf, "%u/%u", (unsigned)m->files_done, (unsigned)m->files_total);
    gfx_text(156 - gfx_text_width(buf, 1, 1), 3, buf, C_IVORY_DIM, 1, 1, -1);
    gfx_hline(0, 12, GFX_W, C_GREEN_DK);

    fit_name(buf, m->name);
    gfx_text(4, 17, buf, C_IVORY, 1, 1, -1);

    gfx_rect(4, 28, 152, 16, C_GREEN_MID);
    gfx_fill(5, 29, 150, 14, C_GREEN_DK);
    for (int yy = 0; yy < 14; yy++) {
        for (int xx = 0; xx < fw; xx++) {
            gfx_pixel(5 + xx, 29 + yy, ((xx + yy + 8 - off) % 8) < 4 ? C_GREEN : C_GREEN_MID);
        }
    }
    if (fw > 0) {
        gfx_hline(5, 29, fw, gfx_lerp(C_GREEN, C_WHITE, 110));
    }

    snprintf(buf, sizeof buf, "%d%%", pm / 10);
    gfx_text_center(80, 48, buf, C_GREEN, 2, 2, -1);

    snprintf(buf, sizeof buf, "%u.%u/%u.%u MB",
             (unsigned)(m->mb10_done / 10u), (unsigned)(m->mb10_done % 10u),
             (unsigned)(m->mb10_total / 10u), (unsigned)(m->mb10_total % 10u));
    w1 = gfx_text_width(buf, 1, 1);
    gfx_text(4, 69, buf, C_IVORY_DIM, 1, 1, -1);
    snprintf(buf, sizeof buf, "%u KB/S", (unsigned)m->speed_kbs);
    w2 = gfx_text_width(buf, 1, 1);
    if (4 + w1 + 6 <= 156 - w2) {
        gfx_text(156 - w2, 69, buf, C_IVORY_DIM, 1, 1, -1);
    }
}

/* Arsene Lupin's calling card. */
static void draw_card(int x, int y)
{
    gfx_fill(x, y, 86, 22, C_IVORY);
    gfx_rect(x, y, 86, 22, C_GOLD_DK);
    gfx_text_center(x + 43, y + 4, "ARSENE LUPIN", C_INK, 1, 1, -1);
    gfx_text_center(x + 43, y + 13, "GENTLEMAN", C_BURG, 1, 1, -1);
}

static void screen_done(uint32_t t, const ui_model_t *m)
{
    int ti = t > 100000u ? 100000 : (int)t;
    char buf[40];

    gfx_clear(C_BG);
    draw_book(BOOK_X, BOOK_Y, 44);
    if (ti < 400) {
        gfx_fade_rect(BOOK_X, BOOK_Y, BOOK_W, BOOK_H, C_BG, ti * 255 / 400);
    }
    gfx_sprite(CX - SPR_CHECK_W / 2, 7, SPR_CHECK, SPR_CHECK_W, SPR_CHECK_H,
               ti < 300 ? 0 : clampi((ti - 300) / 30, 0, SPR_CHECK_W));
    gfx_text_center(CX, 21, "COMPLETE", C_GREEN, 2, 2,
                    ti < 700 ? 0 : clampi((ti - 700) / 60 + 1, 0, 8));
    if (ti >= 1300) {
        snprintf(buf, sizeof buf, "%u FILE  %u.%uMB", (unsigned)m->files_total,
                 (unsigned)(m->mb10_total / 10u), (unsigned)(m->mb10_total % 10u));
        if (gfx_text_width(buf, 1, 1) > 100) {
            snprintf(buf, sizeof buf, "%u FILE", (unsigned)m->files_total);
        }
        gfx_text_center(CX, 40, buf,
                        gfx_lerp(C_BG, C_IVORY_DIM, clampi((ti - 1300) * 255 / 400, 0, 255)),
                        1, 1, -1);
    }
    if (ti >= 1500) {
        draw_card(CX - 43, 80 - clampi((ti - 1500) * 28 / 400, 0, 28));
    }
}

static void screen_error(uint32_t t, const ui_model_t *m)
{
    const char *l1 = "ERRORE";
    const char *l2 = "IMPREVISTO";

    switch (m->error) {
    case UI_ERR_NO_CARD: l1 = "SCHEDA TF";     l2 = "NON LEGGIBILE"; break;
    case UI_ERR_EMPTY:   l1 = "NESSUN FILE";   l2 = "SULLA SCHEDA"; break;
    case UI_ERR_NO_PC:   l1 = "RICEVITORE PC"; l2 = "NON AVVIATO";  break;
    case UI_ERR_IO:      l1 = "TRASFERIMENTO"; l2 = "INTERROTTO";   break;
    default: break;
    }
    gfx_clear(C_BG);
    draw_book(BOOK_X, BOOK_Y, 44);
    gfx_fade_rect(BOOK_X, BOOK_Y, BOOK_W, BOOK_H, C_BG, 90);
    gfx_text_center(CX, 12, "ERRORE", C_RED, 2, 2, -1);
    gfx_hline(CX - 35, 29, 71, C_RED_DK);
    gfx_text_center(CX, 35, l1, C_IVORY, 1, 1, -1);
    gfx_text_center(CX, 45, l2, C_IVORY, 1, 1, -1);
    if ((t / 600u) % 2u == 0u) {
        gfx_text_center(CX, 64, "PREMI BOOT", C_GREEN, 1, 1, -1);
    }
}

void ui_render(int screen, uint32_t t, const ui_model_t *m)
{
    switch (screen) {
    case SCR_SPLASH:  screen_splash(t); break;
    case SCR_IDLE:    screen_idle(t); break;
    case SCR_OPEN:    screen_open(t); break;
    case SCR_LOADING: screen_loading(t, m); break;
    case SCR_DONE:    screen_done(t, m); break;
    default:          screen_error(t, m); break;
    }
}

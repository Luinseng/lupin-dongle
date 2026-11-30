/* Line-by-line mirror of main/ui.c. tools/parity.js checks that both draw
 * identical pixels; change them together. Needs assets.js and gfx.js. */
var SCR_SPLASH = 0, SCR_IDLE = 1, SCR_OPEN = 2, SCR_LOADING = 3, SCR_DONE = 4, SCR_ERROR = 5;
var UI_ERR_NONE = 0, UI_ERR_NO_CARD = 1, UI_ERR_EMPTY = 2, UI_ERR_NO_PC = 3, UI_ERR_IO = 4;
var UI_SPLASH_MS = 3200;
var UI_OPEN_MS = 800;

var BOOK_X = 6, BOOK_Y = 8, BOOK_W = 47, BOOK_H = 64, CX = 107;

function clampi(v, lo, hi) { return v < lo ? lo : (v > hi ? hi : v); }
function idiv(a, b) { return Math.trunc(a / b); }

function draw_diamond(x, y, c) {
  gfx_pixel(x, y - 1, c);
  gfx_pixel(x - 1, y, c);
  gfx_pixel(x, y, c);
  gfx_pixel(x + 1, y, c);
  gfx_pixel(x, y + 1, c);
}

function draw_book(x, y, cover_w) {
  var spine = cover_w < 5 ? cover_w : 5;
  gfx_fill(x + 3, y + 2, 44, 62, C_PAGE);
  gfx_vline(x + 45, y + 3, 60, C_PAGE_DK);
  gfx_hline(x + 4, y + 63, 42, C_PAGE_DK);
  if (cover_w < 44) {
    for (var i = 0; i < 9; i++) gfx_hline(x + 8, y + 10 + i * 5, (i % 3 === 2) ? 22 : 34, C_PAGE_DK);
  }
  if (cover_w <= 0) return;
  gfx_fill(x, y, cover_w, 62, C_BURG);
  gfx_fill(x, y, spine, 62, C_BURG_DK);
  gfx_fill(x, y + 5, spine, 2, C_GOLD);
  gfx_fill(x, y + 55, spine, 2, C_GOLD);
  if (cover_w < 44) return;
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

function draw_glint(p) {
  var gx = BOOK_X + 12 + 9, gy = BOOK_Y + 11 + 12;
  if (p >= 240) return;
  var r = p < 120 ? 2 : 1;
  for (var i = -r; i <= r; i++) {
    gfx_pixel(gx + i, gy, C_WHITE);
    gfx_pixel(gx, gy + i, C_WHITE);
  }
}

function draw_wordmark(arsene, lupin, half, sub_t, diamond) {
  gfx_text_center(CX, 10, "ARSENE", C_GOLD, 1, 2, arsene);
  gfx_text_center(CX + 1, 21, "LUPIN", C_BURG, 3, 3, lupin);
  gfx_text_center(CX, 20, "LUPIN", C_IVORY, 3, 3, lupin);
  if (half > 0) gfx_hline(CX - half, 45, half * 2 + 1, C_GOLD_DK);
  if (diamond) draw_diamond(CX, 45, C_GOLD);
  if (sub_t > 0) {
    var c = gfx_lerp(C_BG, C_IVORY_DIM, sub_t);
    gfx_text_center(CX, 50, "GENTLEMAN", c, 1, 1, -1);
    gfx_text_center(CX, 59, "CAMBRIOLEUR", c, 1, 1, -1);
  }
}

function screen_splash(t) {
  var ti = t > 100000 ? 100000 : t;
  gfx_clear(C_BG);
  draw_book(BOOK_X, BOOK_Y, 44);
  if (ti < 700) gfx_fade_rect(BOOK_X, BOOK_Y, BOOK_W, BOOK_H, C_BG, idiv(ti * 255, 700));
  draw_wordmark(ti < 700 ? 0 : clampi(idiv(ti - 700, 50) + 1, 0, 6),
                ti < 1000 ? 0 : clampi(idiv(ti - 1000, 100) + 1, 0, 5),
                ti < 1500 ? 0 : clampi(idiv((ti - 1500) * 30, 300), 0, 30),
                ti < 1800 ? 0 : clampi(idiv((ti - 1800) * 255, 600), 0, 255),
                ti >= 1800);
  if (ti >= 2400) draw_glint(ti - 2400);
}

function screen_idle(t) {
  var p = t % 3000;
  gfx_clear(C_BG);
  draw_book(BOOK_X, BOOK_Y, 44);
  draw_wordmark(-1, -1, 30, 255, 1);
  if (idiv(t, 600) % 2 === 0) gfx_text_center(CX, 70, "PREMI BOOT", C_GREEN, 1, 1, -1);
  if (p >= 1200) draw_glint(p - 1200);
}

function screen_open(t) {
  gfx_clear(C_BG);
  if (t < 500) {
    var f = 255 - clampi(idiv(t * 255, 400), 0, 255);
    draw_book(BOOK_X, BOOK_Y, idiv(44 * (500 - t), 500));
    if (f > 0) {
      draw_wordmark(-1, -1, 30, 255, 1);
      gfx_fade_rect(56, 0, 104, GFX_H, C_BG, f);
    }
  } else if (t < UI_OPEN_MS) {
    var wx = clampi(idiv((t - 500) * 160, 300), 0, 160);
    draw_book(BOOK_X, BOOK_Y, 0);
    gfx_fill(0, 0, wx, GFX_H, C_BG);
    gfx_vline(wx, 0, GFX_H, C_GREEN);
    gfx_vline(wx - 1, 0, GFX_H, C_GREEN_MID);
  } else {
    var dots = idiv(t, 400) % 4;
    gfx_sprite(80 - idiv(SPR_HAT_W, 2), 28, SPR_HAT, SPR_HAT_W, SPR_HAT_H, -1);
    gfx_text(80 - idiv(gfx_text_width("CONNESSIONE...", 1, 1), 2), 42,
             "CONNESSIONE" + "...".slice(0, dots), C_IVORY_DIM, 1, 1, -1);
  }
}

function fit_name(src) {
  var n = src.length;
  if (n <= 25) return src;
  return "..." + src.slice(n - 22);
}

function screen_loading(t, m) {
  var pm = clampi(m.progress_pm, 0, 1000);
  var fw = idiv(150 * pm, 1000);
  var off = idiv(t, 50) % 8;
  var dots = idiv(t, 400) % 4;
  var buf, w1, w2;

  gfx_clear(C_BG);
  gfx_sprite(4, 2, SPR_HAT, SPR_HAT_W, SPR_HAT_H, -1);
  gfx_text(16, 3, (m.demo ? "DEMO" : "CARICAMENTO") + "...".slice(0, dots), C_GREEN, 1, 1, -1);
  buf = m.files_done + "/" + m.files_total;
  gfx_text(156 - gfx_text_width(buf, 1, 1), 3, buf, C_IVORY_DIM, 1, 1, -1);
  gfx_hline(0, 12, GFX_W, C_GREEN_DK);

  gfx_text(4, 17, fit_name(m.name), C_IVORY, 1, 1, -1);

  gfx_rect(4, 28, 152, 16, C_GREEN_MID);
  gfx_fill(5, 29, 150, 14, C_GREEN_DK);
  for (var yy = 0; yy < 14; yy++) {
    for (var xx = 0; xx < fw; xx++) {
      gfx_pixel(5 + xx, 29 + yy, ((xx + yy + 8 - off) % 8) < 4 ? C_GREEN : C_GREEN_MID);
    }
  }
  if (fw > 0) gfx_hline(5, 29, fw, gfx_lerp(C_GREEN, C_WHITE, 110));

  gfx_text_center(80, 48, idiv(pm, 10) + "%", C_GREEN, 2, 2, -1);

  buf = idiv(m.mb10_done, 10) + "." + (m.mb10_done % 10) + "/" +
        idiv(m.mb10_total, 10) + "." + (m.mb10_total % 10) + " MB";
  w1 = gfx_text_width(buf, 1, 1);
  gfx_text(4, 69, buf, C_IVORY_DIM, 1, 1, -1);
  buf = m.speed_kbs + " KB/S";
  w2 = gfx_text_width(buf, 1, 1);
  if (4 + w1 + 6 <= 156 - w2) gfx_text(156 - w2, 69, buf, C_IVORY_DIM, 1, 1, -1);
}

function draw_card(x, y) {
  gfx_fill(x, y, 86, 22, C_IVORY);
  gfx_rect(x, y, 86, 22, C_GOLD_DK);
  gfx_text_center(x + 43, y + 4, "ARSENE LUPIN", C_INK, 1, 1, -1);
  gfx_text_center(x + 43, y + 13, "GENTLEMAN", C_BURG, 1, 1, -1);
}

function screen_done(t, m) {
  var ti = t > 100000 ? 100000 : t;
  var buf;
  gfx_clear(C_BG);
  draw_book(BOOK_X, BOOK_Y, 44);
  if (ti < 400) gfx_fade_rect(BOOK_X, BOOK_Y, BOOK_W, BOOK_H, C_BG, idiv(ti * 255, 400));
  gfx_sprite(CX - idiv(SPR_CHECK_W, 2), 7, SPR_CHECK, SPR_CHECK_W, SPR_CHECK_H,
             ti < 300 ? 0 : clampi(idiv(ti - 300, 30), 0, SPR_CHECK_W));
  gfx_text_center(CX, 21, "COMPLETE", C_GREEN, 2, 2, ti < 700 ? 0 : clampi(idiv(ti - 700, 60) + 1, 0, 8));
  if (ti >= 1300) {
    buf = m.files_total + " FILE  " + idiv(m.mb10_total, 10) + "." + (m.mb10_total % 10) + "MB";
    if (gfx_text_width(buf, 1, 1) > 100) buf = m.files_total + " FILE";
    gfx_text_center(CX, 40, buf, gfx_lerp(C_BG, C_IVORY_DIM, clampi(idiv((ti - 1300) * 255, 400), 0, 255)), 1, 1, -1);
  }
  if (ti >= 1500) draw_card(CX - 43, 80 - clampi(idiv((ti - 1500) * 28, 400), 0, 28));
}

function screen_error(t, m) {
  var l1 = "ERRORE", l2 = "IMPREVISTO";
  switch (m.error) {
    case UI_ERR_NO_CARD: l1 = "SCHEDA TF"; l2 = "NON LEGGIBILE"; break;
    case UI_ERR_EMPTY: l1 = "NESSUN FILE"; l2 = "SULLA SCHEDA"; break;
    case UI_ERR_NO_PC: l1 = "RICEVITORE PC"; l2 = "NON AVVIATO"; break;
    case UI_ERR_IO: l1 = "TRASFERIMENTO"; l2 = "INTERROTTO"; break;
  }
  gfx_clear(C_BG);
  draw_book(BOOK_X, BOOK_Y, 44);
  gfx_fade_rect(BOOK_X, BOOK_Y, BOOK_W, BOOK_H, C_BG, 90);
  gfx_text_center(CX, 12, "ERRORE", C_RED, 2, 2, -1);
  gfx_hline(CX - 35, 29, 71, C_RED_DK);
  gfx_text_center(CX, 35, l1, C_IVORY, 1, 1, -1);
  gfx_text_center(CX, 45, l2, C_IVORY, 1, 1, -1);
  if (idiv(t, 600) % 2 === 0) gfx_text_center(CX, 64, "PREMI BOOT", C_GREEN, 1, 1, -1);
}

function ui_render(screen, t, m) {
  switch (screen) {
    case SCR_SPLASH: screen_splash(t); break;
    case SCR_IDLE: screen_idle(t); break;
    case SCR_OPEN: screen_open(t); break;
    case SCR_LOADING: screen_loading(t, m); break;
    case SCR_DONE: screen_done(t, m); break;
    default: screen_error(t, m); break;
  }
}

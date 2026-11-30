/* Line-by-line mirror of main/gfx.c. tools/parity.js checks that both draw
 * identical pixels; change them together. Needs assets.js loaded first. */
var GFX_W = 160;
var GFX_H = 80;
var gfx_fb = new Uint16Array(GFX_W * GFX_H);

function gfx_clear(c) {
  gfx_fb.fill(c);
}

function gfx_pixel(x, y, c) {
  if (x < 0 || y < 0 || x >= GFX_W || y >= GFX_H) return;
  gfx_fb[y * GFX_W + x] = c;
}

function gfx_fill(x, y, w, h, c) {
  var x0 = x < 0 ? 0 : x;
  var y0 = y < 0 ? 0 : y;
  var x1 = x + w > GFX_W ? GFX_W : x + w;
  var y1 = y + h > GFX_H ? GFX_H : y + h;
  for (var yy = y0; yy < y1; yy++) {
    for (var xx = x0; xx < x1; xx++) gfx_fb[yy * GFX_W + xx] = c;
  }
}

function gfx_hline(x, y, w, c) { gfx_fill(x, y, w, 1, c); }
function gfx_vline(x, y, h, c) { gfx_fill(x, y, 1, h, c); }

function gfx_rect(x, y, w, h, c) {
  gfx_hline(x, y, w, c);
  gfx_hline(x, y + h - 1, w, c);
  gfx_vline(x, y, h, c);
  gfx_vline(x + w - 1, y, h, c);
}

/* C integer division truncates toward zero: Math.trunc keeps parity. */
function gfx_lerp(a, b, t) {
  var ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31;
  var br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
  var r = ar + Math.trunc((br - ar) * t / 255);
  var g = ag + Math.trunc((bg - ag) * t / 255);
  var bl = ab + Math.trunc((bb - ab) * t / 255);
  return (r << 11) | (g << 5) | bl;
}

function gfx_fade_rect(x, y, w, h, to, t) {
  var x0 = x < 0 ? 0 : x;
  var y0 = y < 0 ? 0 : y;
  var x1 = x + w > GFX_W ? GFX_W : x + w;
  var y1 = y + h > GFX_H ? GFX_H : y + h;
  for (var yy = y0; yy < y1; yy++) {
    for (var xx = x0; xx < x1; xx++) {
      var i = yy * GFX_W + xx;
      gfx_fb[i] = gfx_lerp(to, gfx_fb[i], t);
    }
  }
}

function gfx_sprite(x, y, spr, w, h, max_col) {
  var cols = (max_col < 0 || max_col > w) ? w : max_col;
  for (var yy = 0; yy < h; yy++) {
    for (var xx = 0; xx < cols; xx++) {
      var v = spr[yy * w + xx];
      if (v) gfx_pixel(x + xx, y + yy, SPR_PAL[v]);
    }
  }
}

function glyph_index(ch) {
  if (ch >= 97 && ch <= 122) ch -= 32;
  if (ch < 32 || ch > 95) ch = 63;
  return ch - 32;
}

function gfx_text_width(s, scale, gap) {
  var n = s.length;
  return n === 0 ? 0 : n * 5 * scale + (n - 1) * gap;
}

function gfx_text(x, y, s, c, scale, gap, max_chars) {
  for (var i = 0; i < s.length; i++) {
    if (max_chars >= 0 && i >= max_chars) break;
    var g = FONT5X7[glyph_index(s.charCodeAt(i))];
    var gx = x + i * (5 * scale + gap);
    for (var row = 0; row < 7; row++) {
      for (var col = 0; col < 5; col++) {
        if ((g[row] >> (4 - col)) & 1) gfx_fill(gx + col * scale, y + row * scale, scale, scale, c);
      }
    }
  }
}

function gfx_text_center(cx, y, s, c, scale, gap, max_chars) {
  gfx_text(cx - Math.floor(gfx_text_width(s, scale, gap) / 2), y, s, c, scale, gap, max_chars);
}

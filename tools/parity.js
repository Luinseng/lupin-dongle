#!/usr/bin/env node
/* Checks that the web emulator draws exactly what the firmware draws.
 * Runs the C renderer (tools/host/host_render) and the JS mirror
 * (emulator/*.js) on the same cases and compares every pixel.
 * Also writes PNG contact sheets of the C frames to tools/out/.
 *
 *   node tools/parity.js        exit code 0 = identical */
'use strict';
const fs = require('fs');
const path = require('path');
const vm = require('vm');
const zlib = require('zlib');
const { execFileSync } = require('child_process');

const ROOT = path.resolve(__dirname, '..');
const EXE = path.join(__dirname, 'host', process.platform === 'win32' ? 'host_render.exe' : 'host_render');
const W = 160, H = 80, FRAME = W * H * 2;

const ctx = {};
vm.createContext(ctx);
for (const f of ['assets.js', 'gfx.js', 'ui.js']) {
  vm.runInContext(fs.readFileSync(path.join(ROOT, 'emulator', f), 'utf8'), ctx, { filename: f });
}

const cases = [];
function add(group, label, screen, t, m) {
  cases.push({ group, label, screen, t, m: Object.assign({
    progress_pm: 0, files_done: 0, files_total: 0, mb10_done: 0, mb10_total: 0,
    speed_kbs: 0, demo: 0, error: 0, name: '' }, m || {}) });
}
for (const t of [0, 350, 700, 900, 1200, 1500, 1650, 1800, 2100, 2450, 2600, 3199]) add('splash', 'splash ' + t, 0, t);
for (const t of [0, 650, 1250, 1350, 2999, 123456]) add('idle', 'idle ' + t, 1, t);
for (const t of [0, 120, 250, 400, 499, 500, 650, 799, 800, 1300, 2000]) add('open', 'open ' + t, 2, t);
const L = { files_done: 37, files_total: 128, progress_pm: 289, mb10_done: 139, mb10_total: 480,
            speed_kbs: 812, name: 'FOTO/LA_COLLANA_DELLA_REGINA.JPG' };
for (const t of [0, 50, 400, 777]) add('loading', 'loading ' + t, 3, t, L);
add('loading', 'loading zero', 3, 0, { files_total: 12, mb10_total: 82, name: 'A.TXT' });
add('loading', 'loading full', 3, 999, Object.assign({}, L, { progress_pm: 1000, files_done: 128, mb10_done: 480 }));
add('loading', 'loading big numbers', 3, 10, Object.assign({}, L, { mb10_done: 123456, mb10_total: 567890, speed_kbs: 12345 }));
add('loading', 'loading demo', 3, 1234, Object.assign({}, L, { demo: 1 }));
add('loading', 'loading lowercase', 3, 0, Object.assign({}, L, { name: 'note/lista spesa [v2]~.txt' }));
for (const t of [0, 200, 400, 650, 800, 1000, 1300, 1450, 1500, 1700, 1900, 5000, 200000]) {
  add('done', 'done ' + t, 4, t, { files_total: 128, mb10_total: 480 });
}
add('done', 'done big', 4, 3000, { files_total: 123456, mb10_total: 9999999 });
for (const e of [0, 1, 2, 3, 4, 9]) add('error', 'error ' + e, 5, 0, { error: e });
add('error', 'error blink', 5, 700, { error: 3 });

const input = cases.map(c => [c.screen, c.t, c.m.progress_pm, c.m.files_done, c.m.files_total,
  c.m.mb10_done, c.m.mb10_total, c.m.speed_kbs, c.m.demo, c.m.error, c.m.name || '-'].join(' ')).join('\n') + '\n';
const out = execFileSync(EXE, [], { input, maxBuffer: 1 << 28 });
if (out.length !== cases.length * FRAME) {
  console.error(`host_render returned ${out.length} bytes, expected ${cases.length * FRAME}`);
  process.exit(2);
}

let failed = 0;
cases.forEach((c, i) => {
  ctx.ui_render(c.screen, c.t, c.m);
  const js = ctx.gfx_fb;
  for (let p = 0; p < W * H; p++) {
    const cv = out.readUInt16LE(i * FRAME + p * 2);
    if (cv !== js[p]) {
      failed++;
      console.error(`MISMATCH ${c.label}: pixel (${p % W},${Math.floor(p / W)}) C=0x${cv.toString(16)} JS=0x${js[p].toString(16)}`);
      return;
    }
  }
});

/* PNG contact sheets: one per group, frames scaled x3, three per row. */
const CRC = new Int32Array(256).map((_, n) => { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ (c >>> 1) : c >>> 1; return c; });
function crc32(buf) { let c = -1; for (const b of buf) c = CRC[(c ^ b) & 255] ^ (c >>> 8); return (c ^ -1) >>> 0; }
function chunk(type, data) {
  const len = Buffer.alloc(4); len.writeUInt32BE(data.length);
  const td = Buffer.concat([Buffer.from(type), data]);
  const crc = Buffer.alloc(4); crc.writeUInt32BE(crc32(td));
  return Buffer.concat([len, td, crc]);
}
function png(w, h, rgb) {
  const raw = Buffer.alloc((w * 3 + 1) * h);
  for (let y = 0; y < h; y++) rgb.copy(raw, y * (w * 3 + 1) + 1, y * w * 3, (y + 1) * w * 3);
  const ihdr = Buffer.alloc(13); ihdr.writeUInt32BE(w, 0); ihdr.writeUInt32BE(h, 4); ihdr[8] = 8; ihdr[9] = 2;
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ihdr),
    chunk('IDAT', zlib.deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]);
}
const S = 3, COLS = 3, PAD = 6;
fs.mkdirSync(path.join(__dirname, 'out'), { recursive: true });
for (const g of [...new Set(cases.map(c => c.group))]) {
  const idx = cases.map((c, i) => i).filter(i => cases[i].group === g);
  const rows = Math.ceil(idx.length / COLS);
  const sw = COLS * (W * S + PAD) + PAD, sh = rows * (H * S + PAD) + PAD;
  const rgb = Buffer.alloc(sw * sh * 3, 60);
  idx.forEach((ci, k) => {
    const ox = PAD + (k % COLS) * (W * S + PAD), oy = PAD + Math.floor(k / COLS) * (H * S + PAD);
    for (let y = 0; y < H * S; y++) for (let x = 0; x < W * S; x++) {
      const v = out.readUInt16LE(ci * FRAME + (Math.floor(y / S) * W + Math.floor(x / S)) * 2);
      const o = ((oy + y) * sw + ox + x) * 3;
      rgb[o] = Math.round((v >> 11) * 255 / 31);
      rgb[o + 1] = Math.round(((v >> 5) & 63) * 255 / 63);
      rgb[o + 2] = Math.round((v & 31) * 255 / 31);
    }
  });
  fs.writeFileSync(path.join(__dirname, 'out', `sheet_${g}.png`), png(sw, sh, rgb));
}

console.log(`${cases.length} cases, ${failed} mismatches. Sheets in tools/out/`);
process.exit(failed ? 1 : 0);

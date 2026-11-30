#!/usr/bin/env python3
"""Generate the shared graphic assets (colors, 5x7 font, sprites).

One source of truth for both targets:
  main/assets.h       -> firmware (C)
  emulator/assets.js  -> web emulator (JavaScript)

Run:  python tools/gen_assets.py
"""
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# Lupin palette (RGB888). Converted to RGB565 for the ST7735.
COLORS = {
    "BG":        (6, 8, 16),
    "INK":       (12, 12, 16),
    "IVORY":     (242, 230, 201),
    "IVORY_DIM": (150, 140, 120),
    "WHITE":     (255, 255, 255),
    "SILVER":    (165, 170, 180),
    "GOLD":      (217, 169, 48),
    "GOLD_DK":   (125, 95, 28),
    "BURG":      (124, 30, 44),
    "BURG_DK":   (72, 14, 24),
    "PAGE":      (226, 213, 182),
    "PAGE_DK":   (160, 145, 115),
    "GREEN":     (34, 221, 85),
    "GREEN_MID": (18, 150, 58),
    "GREEN_DK":  (8, 48, 20),
    "RED":       (232, 60, 72),
    "RED_DK":    (110, 20, 28),
}

# Sprite pixel characters -> color name. '.' is transparent (index 0).
SPRITE_CHARS = {
    "K": "INK", "I": "IVORY", "W": "WHITE", "S": "SILVER", "G": "GOLD",
    "g": "GOLD_DK", "R": "BURG", "r": "BURG_DK", "N": "GREEN", "n": "GREEN_MID",
}

# The gentleman thief: top hat, monocle with chain, smirk, collar, cape.
SPR_LUPIN = """
........KKKKKKKK........
........KKKKKKKK........
........KKKKKKKK........
........KKKKKKKK........
........KKKKKKKK........
........KKKKKKKK........
........RRRRRRRR........
........KKKKKKKK........
...KKKKKKKKKKKKKKKKKK...
.....KKKKKKKKKKKKKK.....
.......KKKKKKKKKK.......
.......KKSSKKKKKK.......
.......KSWISKIIKK.......
.......KSIISKKKKK.......
.......KKSSKKKKKK.......
.......KGKKKKKKKK.......
.......GKKKKKKKIK.......
......GKKKKIIIIKK.......
......G.KKKKKKKK........
......G..KKKKKK.........
.......GIIIKKIII........
....KKKKKIKKKKIKKKKK....
..KKKKKKKKIKKIKKKKKKKK..
.KKKKKKKKKKIIKKKKKKKKKK.
KRKKKKKKKKKKKKKKKKKKKKRK
KRRKKKKKKKKKKKKKKKKKKRRK
KRRKKKKKKKKKKKKKKKKKKRRK
KRRRKKKKKKKKKKKKKKKKRRRK
"""

SPR_HAT = """
..GGGGG..
..GGGGG..
..GGGGG..
..RRRRR..
..GGGGG..
GGGGGGGGG
.GGGGGGG.
"""

SPR_CHECK = """
............N
...........NN
..........NN.
.........NN..
N.......NN...
NN.....NN....
.NN...NN.....
..NN.NN......
...NNN.......
....N........
"""

# 5x7 font, ASCII 32..95. Lowercase is drawn as uppercase by the renderer.
FONT = {
    " ": "..... ..... ..... ..... ..... ..... .....",
    "!": "..#.. ..#.. ..#.. ..#.. ..#.. ..... ..#..",
    '"': ".#.#. .#.#. ..... ..... ..... ..... .....",
    "#": ".#.#. .#.#. ##### .#.#. ##### .#.#. .#.#.",
    "$": "..#.. .#### #.#.. .###. ..#.# ####. ..#..",
    "%": "##... ##..# ...#. ..#.. .#... #..## ...##",
    "&": ".##.. #..#. #.#.. .#... #.#.# #..#. .##.#",
    "'": "..#.. ..#.. ..... ..... ..... ..... .....",
    "(": "...#. ..#.. .#... .#... .#... ..#.. ...#.",
    ")": ".#... ..#.. ...#. ...#. ...#. ..#.. .#...",
    "*": "..... ..#.. #.#.# .###. #.#.# ..#.. .....",
    "+": "..... ..#.. ..#.. ##### ..#.. ..#.. .....",
    ",": "..... ..... ..... ..... .##.. ..#.. .#...",
    "-": "..... ..... ..... ##### ..... ..... .....",
    ".": "..... ..... ..... ..... ..... .##.. .##..",
    "/": "..... ....# ...#. ..#.. .#... #.... .....",
    "0": ".###. #...# #..## #.#.# ##..# #...# .###.",
    "1": "..#.. .##.. ..#.. ..#.. ..#.. ..#.. .###.",
    "2": ".###. #...# ....# ...#. ..#.. .#... #####",
    "3": "##### ...#. ..#.. ...#. ....# #...# .###.",
    "4": "...#. ..##. .#.#. #..#. ##### ...#. ...#.",
    "5": "##### #.... ####. ....# ....# #...# .###.",
    "6": "..##. .#... #.... ####. #...# #...# .###.",
    "7": "##### ....# ...#. ..#.. .#... .#... .#...",
    "8": ".###. #...# #...# .###. #...# #...# .###.",
    "9": ".###. #...# #...# .#### ....# ...#. .##..",
    ":": "..... .##.. .##.. ..... .##.. .##.. .....",
    ";": "..... .##.. .##.. ..... .##.. ..#.. .#...",
    "<": "...#. ..#.. .#... #.... .#... ..#.. ...#.",
    "=": "..... ..... ##### ..... ##### ..... .....",
    ">": ".#... ..#.. ...#. ....# ...#. ..#.. .#...",
    "?": ".###. #...# ....# ...#. ..#.. ..... ..#..",
    "@": ".###. #...# ....# .##.# #.#.# #.#.# .###.",
    "A": ".###. #...# #...# #...# ##### #...# #...#",
    "B": "####. #...# #...# ####. #...# #...# ####.",
    "C": ".###. #...# #.... #.... #.... #...# .###.",
    "D": "###.. #..#. #...# #...# #...# #..#. ###..",
    "E": "##### #.... #.... ####. #.... #.... #####",
    "F": "##### #.... #.... ####. #.... #.... #....",
    "G": ".###. #...# #.... #.### #...# #...# .####",
    "H": "#...# #...# #...# ##### #...# #...# #...#",
    "I": ".###. ..#.. ..#.. ..#.. ..#.. ..#.. .###.",
    "J": "..### ...#. ...#. ...#. ...#. #..#. .##..",
    "K": "#...# #..#. #.#.. ##... #.#.. #..#. #...#",
    "L": "#.... #.... #.... #.... #.... #.... #####",
    "M": "#...# ##.## #.#.# #.#.# #...# #...# #...#",
    "N": "#...# #...# ##..# #.#.# #..## #...# #...#",
    "O": ".###. #...# #...# #...# #...# #...# .###.",
    "P": "####. #...# #...# ####. #.... #.... #....",
    "Q": ".###. #...# #...# #...# #.#.# #..#. .##.#",
    "R": "####. #...# #...# ####. #.#.. #..#. #...#",
    "S": ".#### #.... #.... .###. ....# ....# ####.",
    "T": "##### ..#.. ..#.. ..#.. ..#.. ..#.. ..#..",
    "U": "#...# #...# #...# #...# #...# #...# .###.",
    "V": "#...# #...# #...# #...# #...# .#.#. ..#..",
    "W": "#...# #...# #...# #.#.# #.#.# #.#.# .#.#.",
    "X": "#...# #...# .#.#. ..#.. .#.#. #...# #...#",
    "Y": "#...# #...# .#.#. ..#.. ..#.. ..#.. ..#..",
    "Z": "##### ....# ...#. ..#.. .#... #.... #####",
    "[": ".###. .#... .#... .#... .#... .#... .###.",
    "\\": "..... #.... .#... ..#.. ...#. ....# .....",
    "]": ".###. ...#. ...#. ...#. ...#. ...#. .###.",
    "^": "..#.. .#.#. #...# ..... ..... ..... .....",
    "_": "..... ..... ..... ..... ..... ..... #####",
}


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def parse_sprite(name, art):
    rows = [r for r in art.strip("\n").split("\n")]
    w = len(rows[0])
    for i, r in enumerate(rows):
        if len(r) != w:
            raise SystemExit(f"{name}: row {i} has {len(r)} chars, expected {w}")
    order = list(SPRITE_CHARS)
    px = []
    for r in rows:
        for ch in r:
            if ch == ".":
                px.append(0)
            elif ch in SPRITE_CHARS:
                px.append(order.index(ch) + 1)
            else:
                raise SystemExit(f"{name}: unknown pixel char {ch!r}")
    return w, len(rows), px


def parse_font():
    glyphs = []
    for code in range(32, 96):
        ch = chr(code)
        if ch not in FONT:
            raise SystemExit(f"font: missing glyph {ch!r}")
        rows = FONT[ch].split()
        if len(rows) != 7 or any(len(r) != 5 for r in rows):
            raise SystemExit(f"font: glyph {ch!r} is not 5x7")
        glyphs.append([int(r.replace("#", "1").replace(".", "0"), 2) for r in rows])
    return glyphs


def main():
    colors = {k: rgb565(*v) for k, v in COLORS.items()}
    pal = [0] + [colors[SPRITE_CHARS[c]] for c in SPRITE_CHARS]
    sprites = [("SPR_LUPIN", *parse_sprite("SPR_LUPIN", SPR_LUPIN)),
               ("SPR_HAT", *parse_sprite("SPR_HAT", SPR_HAT)),
               ("SPR_CHECK", *parse_sprite("SPR_CHECK", SPR_CHECK))]
    font = parse_font()

    head = "Generated by tools/gen_assets.py. Do not edit by hand."
    c = [f"/* {head} */", "#pragma once", "#include <stdint.h>", ""]
    js = [f"/* {head} */", ""]
    for k, v in colors.items():
        c.append(f"#define C_{k} 0x{v:04X}")
        js.append(f"var C_{k} = 0x{v:04X};")
    c.append("")
    js.append("")
    c.append("static const uint16_t SPR_PAL[] = {" + ", ".join(f"0x{v:04X}" for v in pal) + "};")
    js.append("var SPR_PAL = [" + ", ".join(f"0x{v:04X}" for v in pal) + "];")
    c.append("")
    js.append("")
    c.append("static const uint8_t FONT5X7[64][7] = {")
    js.append("var FONT5X7 = [")
    for g in font:
        c.append("    {" + ", ".join(f"0x{b:02X}" for b in g) + "},")
        js.append("    [" + ", ".join(f"0x{b:02X}" for b in g) + "],")
    c.append("};")
    js.append("];")
    for name, w, h, px in sprites:
        c += ["", f"#define {name}_W {w}", f"#define {name}_H {h}",
              f"static const uint8_t {name}[{w * h}] = {{"]
        js += ["", f"var {name}_W = {w};", f"var {name}_H = {h};", f"var {name} = new Uint8Array(["]
        for y in range(h):
            row = ", ".join(str(v) for v in px[y * w:(y + 1) * w])
            c.append(f"    {row},")
            js.append(f"    {row},")
        c.append("};")
        js.append("]);")

    (ROOT / "main" / "assets.h").write_text("\n".join(c) + "\n", encoding="utf-8", newline="\n")
    (ROOT / "emulator" / "assets.js").write_text("\n".join(js) + "\n", encoding="utf-8", newline="\n")
    print(f"assets: {len(colors)} colors, {len(font)} glyphs, "
          + ", ".join(f"{n} {w}x{h}" for n, w, h, _ in sprites))


if __name__ == "__main__":
    main()

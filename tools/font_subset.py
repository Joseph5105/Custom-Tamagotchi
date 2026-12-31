#!/usr/bin/env python3
"""Make src/font_zh.cpp: efont's Traditional Chinese bitmap fonts cut down to the glyphs the Stick draws.

    python3 tools/font_subset.py            # rewrite src/font_zh.cpp from include/strings.def
    python3 tools/font_subset.py --check    # fail if src/font_zh.cpp is not what the table makes
    python3 tools/font_subset.py --widths   # also print each Chinese string's width in pixels

The glyphs are every printable ASCII character plus every character in include/strings.def. They come
from M5GFX's copy of efont (lgfx_efont_tw.c, u8g2 format, licence in assets/fonts/efont-COPYRIGHT.txt),
which `pio run` fetches into .pio/libdeps. Each glyph's bytes are copied as they are, so the subset
draws exactly as fonts::efontTW_12 and _16 do. The output depends only on the table and efont.

The table is checked first: an English string must be ASCII (Font0 draws it), both columns must have
the same printf conversions, efont must have every character, so a row never draws a box, and the
firmware (src/, include/) must name every row as Str::<Id>, so no unused row adds glyphs.
"""
import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TABLE = ROOT / "include" / "strings.def"
OUT = ROOT / "src" / "font_zh.cpp"
EFONT = ROOT / ".pio/libdeps/m5stick-c/M5GFX/src/lgfx/Fonts/efont/lgfx_efont_tw.c"
SIZES = {12: "lgfx_efont_tw_12", 16: "lgfx_efont_tw_16"}  # px -> efont's array
SCREEN_W = 135
LUT_BLOCK = 16  # glyphs per unicode lookup block: M5GFX scans at most this many after the table

ROW = re.compile(r'^S\(\s*(\w+)\s*,\s*"((?:[^"\\]|\\.)*)"\s*,\s*"((?:[^"\\]|\\.)*)"\s*\)')
CONVERSION = re.compile(r"%[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z|j|t)?[diouxXeEfgGcsp%]")


def fail(msg):
    sys.exit(f"font_subset: {msg}")


def c_unescape(s, where):
    if re.search(r'\\[^"\\]', s):
        fail(f"{where}: only \\\" and \\\\ escapes are allowed")
    return s.replace('\\"', '"').replace("\\\\", "\\")


def read_table():
    rows, seen = [], set()
    for n, line in enumerate(TABLE.read_text(encoding="utf-8").splitlines(), 1):
        if not line.startswith("S("):
            continue
        m = ROW.match(line)
        if not m:
            fail(f"strings.def:{n}: not S(Id, \"en\", \"zh\")")
        key, en, zh = m.group(1), c_unescape(m.group(2), f"strings.def:{n}"), c_unescape(m.group(3), f"strings.def:{n}")
        if key in seen:
            fail(f"strings.def:{n}: {key} twice")
        seen.add(key)
        if not en.isascii():
            fail(f"strings.def:{n}: {key}'s English must be ASCII")
        if CONVERSION.findall(en) != CONVERSION.findall(zh):
            fail(f"strings.def:{n}: {key}'s columns have different printf conversions")
        rows.append((key, en, zh))
    if not rows:
        fail("no rows in strings.def")
    return rows


def check_used(rows):
    code = "\n".join(p.read_text(encoding="utf-8") for d in ("src", "include") for p in (ROOT / d).rglob("*")
                     if p.suffix in (".cpp", ".h") and p != OUT)
    used = set(re.findall(r"\bStr::(\w+)", code))
    unused = [key for key, _, _ in rows if key not in used]
    if unused:
        fail(f"strings.def rows nothing in src/ or include/ names as Str::<Id>: {', '.join(unused)}")


def read_c_array(src, name):
    """The bytes of `name`'s string literal in efont's C file, with the literal's closing NUL."""
    m = re.search(r"\b%s\[(\d+)\]\s*=\s*(.*?);\n" % re.escape(name), src, re.S)
    if not m:
        fail(f"{name} not found in {EFONT}")
    out = bytearray()
    for lit in re.findall(r'"((?:[^"\\]|\\.)*)"', m.group(2)):
        i = 0
        while i < len(lit):
            if lit[i] != "\\":
                out.append(ord(lit[i]))
                i += 1
            elif lit[i + 1] in "01234567":
                j = i + 1
                while j < len(lit) and j < i + 4 and lit[j] in "01234567":
                    j += 1
                out.append(int(lit[i + 1:j], 8))
                i = j
            else:
                out.append({"n": 10, "t": 9, "r": 13, "\\": 92, '"': 34, "'": 39, "?": 63}[lit[i + 1]])
                i += 2
    out.append(0)
    if len(out) != int(m.group(1)):
        fail(f"{name}: decoded {len(out)} bytes, the array says {m.group(1)}")
    return bytes(out)


class U8g2:
    """A u8g2 font's header and glyphs: {codepoint: the glyph's record, encoding and size included}."""

    def __init__(self, data):
        self.header = data[:23]
        self.glyphs = {}
        p = 23
        while data[p + 1]:  # the 8-bit section: encoding, size, bits. Size 0 ends it
            self.glyphs[data[p]] = data[p:p + data[p + 1]]
            p += data[p + 1]
        lut = 23 + (data[21] << 8 | data[22])
        p = lut + (data[lut] << 8 | data[lut + 1])  # the first block, just after the lookup table
        while (e := data[p] << 8 | data[p + 1]) != 0:  # the 16-bit section: encoding, size, bits
            self.glyphs[e] = data[p:p + data[p + 2]]
            p += data[p + 2]

    def advance(self, cp):
        """The glyph's x advance: the last of its five bit fields (M5GFX's updateFontMetric)."""
        h = self.header
        rec = self.glyphs[cp]
        bits = int.from_bytes(rec[2 if cp < 256 else 3:][:8], "little")
        skip = h[4] + h[5] + h[6] + h[7]
        return (bits >> skip & ((1 << h[8]) - 1)) - (1 << (h[8] - 1))


def subset(font, cps):
    """A u8g2 font with only `cps`, laid out as M5GFX's U8g2font::getGlyph() reads it."""
    low = sorted(cp for cp in cps if cp < 256)
    high = sorted(cp for cp in cps if cp >= 256)
    body = bytearray()
    upper_a = lower_a = None
    for cp in low:
        if upper_a is None and cp >= ord("A"):
            upper_a = len(body)
        if lower_a is None and cp >= ord("a"):
            lower_a = len(body)
        body += font.glyphs[cp]
    body += b"\0\0"  # the 8-bit section's end: a record of size 0
    upper_a = len(body) - 2 if upper_a is None else upper_a
    lower_a = len(body) - 2 if lower_a is None else lower_a
    unicode_at = len(body)
    blocks = [high[i:i + LUT_BLOCK] for i in range(0, len(high), LUT_BLOCK)] or [[]]
    sizes = [sum(len(font.glyphs[cp]) for cp in b) for b in blocks]
    lut = bytearray()
    for i, block in enumerate(blocks):
        offset = 4 * len(blocks) if i == 0 else sizes[i - 1]  # from the table, then block to block
        last = 0xFFFF if i == len(blocks) - 1 else block[-1]  # the last one catches every encoding
        lut += offset.to_bytes(2, "big") + last.to_bytes(2, "big")
    body += lut
    for cp in high:
        body += font.glyphs[cp]
    body += b"\0\0"  # the 16-bit section's end: encoding 0
    header = bytearray(font.header)
    header[17:19] = upper_a.to_bytes(2, "big")
    header[19:21] = lower_a.to_bytes(2, "big")
    header[21:23] = unicode_at.to_bytes(2, "big")
    return bytes(header + body)


def c_array(name, data):
    lines = [f"const uint8_t {name}[{len(data)}] = {{"]
    for i in range(0, len(data), 20):
        lines.append("  " + ",".join(f"0x{b:02x}" for b in data[i:i + 20]) + ",")
    lines.append("};")
    return "\n".join(lines)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--efont", type=Path, default=EFONT, help="M5GFX's lgfx_efont_tw.c")
    ap.add_argument("--check", action="store_true", help="fail if src/font_zh.cpp is stale")
    ap.add_argument("--widths", action="store_true", help="print each Chinese string's width")
    args = ap.parse_args()
    if not args.efont.exists():
        fail(f"{args.efont} is missing: run `pio run` once to fetch M5GFX, or pass --efont")

    rows = read_table()
    check_used(rows)
    cps = set(range(0x20, 0x7F))
    for _, en, zh in rows:
        cps |= {ord(c) for c in en + zh}
    src = args.efont.read_text(encoding="latin-1")
    fonts = {px: U8g2(read_c_array(src, name)) for px, name in SIZES.items()}
    for px, font in fonts.items():
        missing = sorted(cp for cp in cps if cp not in font.glyphs)
        if missing:
            keys = [k for k, en, zh in rows if any(ord(c) in missing for c in en + zh)]
            fail(f"efont {px} px has no {''.join(map(chr, missing))!r} (rows {', '.join(keys)})")

    if args.widths:
        for key, _, zh in rows:
            w = {px: sum(f.advance(ord(c)) for c in zh) for px, f in fonts.items()}
            flag = "  TOO WIDE at 12 px" if w[12] > SCREEN_W - 12 else ""
            print(f"{key:15} {w[12]:4} px @12 {w[16]:4} px @16  {zh}{flag}")

    cjk = "".join(chr(cp) for cp in sorted(cps) if cp >= 0x80)
    parts = [
        "// Made by tools/font_subset.py from include/strings.def. Do not edit: change the table, then rerun it.",
        "// efont's Traditional Chinese bitmaps (efontTW in M5GFX), only the glyphs the table uses:",
        "// (c) 2000-2003 /efont/ The Electronic Font Open Laboratory, licence in assets/fonts/efont-COPYRIGHT.txt",
        f"// Printable ASCII and these {len(cjk)}: {cjk}",
        '#include "font_zh.h"',
        "",
    ]
    for px, font in fonts.items():
        parts += [c_array(f"FONT_ZH_{px}_DATA", subset(font, cps)), ""]
    text = "\n".join(parts)

    if args.check:
        if not OUT.exists() or OUT.read_text(encoding="utf-8") != text:
            fail(f"{OUT.relative_to(ROOT)} is stale: run python3 tools/font_subset.py")
        print(f"{OUT.relative_to(ROOT)} matches the table")
        return
    OUT.write_text(text, encoding="utf-8")
    sizes = ", ".join(f"{px} px {len(subset(f, cps))} B" for px, f in fonts.items())
    print(f"wrote {OUT.relative_to(ROOT)}: {len(cps)} glyphs ({len(cjk)} beyond ASCII), {sizes}")


if __name__ == "__main__":
    main()

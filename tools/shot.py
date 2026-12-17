#!/usr/bin/env python3
"""Turn the test build's screenshot dump into a PNG, with only the Python standard library.

The test build (-DTAMA_TEST_HOOK) answers the serial char `s` with the canvas, 135 x 240 RGB565:

  [shot begin] w=135 h=240 scene=<name|none> t=<millis() when the frame was pushed>
                                            [ at=<ms into the scene> props=<prop>:<x>,<y>[/...]]
  <base64 lines of whole runs, at most 30 runs (120 chars) a line>
  [shot end] crc=<8 hex digits>

A run is 3 bytes: its length - 1 (1 to 256 pixels), then its RGB565 color, high byte first.
Runs go row by row and may cross the end of a row. 3 bytes are 4 base64 chars, so every line
decodes on its own. crc is the CRC-32 (zlib's) of the w*h pixels as big-endian RGB565, which
are the bytes the canvas holds. src/display.cpp is the encoder. A frame of an action scene adds
`at=`, the time into the scene that the frame was drawn for, and `props=`, the center of each
prop that sceneAt() placed (`props=-` when none).

Usage:
  shot.py [DUMP] -o OUT.png   DUMP is a drive.py log or raw serial text (default stdin).
                              Writes the last complete shot in it.
  shot.py --self-test         round-trips a known image through encode() and decode()
"""
import argparse, base64, binascii, re, struct, sys, zlib
from dataclasses import dataclass

LINE_RUNS = 30
MAX_RUN = 256
BEGIN = re.compile(r"\[shot begin\] w=(\d+) h=(\d+) scene=(\S+) t=(\d+)(?: at=(\d+) props=(\S+))?")
PROP = re.compile(r"([a-z]+):(-?\d+),(-?\d+)")
END = re.compile(r"\[shot end\] crc=([0-9a-f]{8})")
LOG_PREFIX = re.compile(r"^\s*\d+\.\d+ << ")


class ShotError(Exception):
    pass


@dataclass(frozen=True)
class Shot:
    w: int
    h: int
    scene: str
    t: int
    pixels: tuple  # w*h RGB565 colors, row by row
    scene_ms: int | None = None  # a scene frame: the time into the scene it shows
    props: tuple = ()  # a scene frame: (name, x, y) of each prop's center

    def at(self, x, y):
        return self.pixels[y * self.w + x]


def rgb565(r, g, b):
    return (r >> 3) << 11 | (g >> 2) << 5 | b >> 3


def rgb888(c):
    r, g, b = c >> 11, (c >> 5) & 0x3F, c & 0x1F
    return (r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2)


def crc(pixels):
    return zlib.crc32(struct.pack(f">{len(pixels)}H", *pixels))


def encode(shot):
    px, runs, i = shot.pixels, bytearray(), 0
    while i < len(px):
        n = 1
        while i + n < len(px) and n < MAX_RUN and px[i + n] == px[i]:
            n += 1
        runs += bytes((n - 1, px[i] >> 8, px[i] & 0xFF))
        i += n
    body = base64.b64encode(bytes(runs)).decode()
    step = LINE_RUNS * 4
    extra = ""
    if shot.scene_ms is not None:
        props = "/".join(f"{name}:{x},{y}" for name, x, y in shot.props) or "-"
        extra = f" at={shot.scene_ms} props={props}"
    return [f"[shot begin] w={shot.w} h={shot.h} scene={shot.scene} t={shot.t}{extra}",
            *(body[k:k + step] for k in range(0, len(body), step)),
            f"[shot end] crc={crc(shot.pixels):08x}"]


def decode(lines):
    """Every complete shot in the text, in order. A damaged shot raises ShotError."""
    shots, head, body = [], None, []
    for raw in lines:
        line = LOG_PREFIX.sub("", raw.rstrip("\r\n"))
        if m := BEGIN.search(line):
            head, body = m, []
        elif head and (m := END.search(line)):
            shots.append(build(head, body, int(m[1], 16)))
            head = None
        elif head:
            body.append(line)
    return shots


def build(head, body, want_crc):
    w, h, scene, t = int(head[1]), int(head[2]), head[3], int(head[4])
    pixels = []
    for n, line in enumerate(body, 1):
        if len(line) % 4:
            raise ShotError(f"line {n} is {len(line)} chars, not whole runs: {line[:40]!r}")
        try:
            data = base64.b64decode(line, validate=True)
        except binascii.Error as e:
            raise ShotError(f"line {n} is not base64 ({e}): {line[:40]!r}") from None
        for k in range(0, len(data), 3):
            pixels += [data[k + 1] << 8 | data[k + 2]] * (data[k] + 1)
    if len(pixels) != w * h:
        raise ShotError(f"{len(pixels)} pixels, want {w}x{h} = {w * h}")
    if crc(pixels) != want_crc:
        raise ShotError(f"crc {crc(pixels):08x}, the Stick sent {want_crc:08x}")
    scene_ms = int(head[5]) if head[5] else None
    props = tuple((m[1], int(m[2]), int(m[3])) for m in PROP.finditer(head[6] or ""))
    return Shot(w, h, scene, t, tuple(pixels), scene_ms, props)


def png(shot):
    raw = bytearray()
    for y in range(shot.h):
        raw.append(0)  # filter: none
        for c in shot.pixels[y * shot.w:(y + 1) * shot.w]:
            raw += bytes(rgb888(c))

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", shot.w, shot.h, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b""))


def save(shot, path):
    with open(path, "wb") as f:
        f.write(png(shot))


def self_test():
    w, h = 135, 240
    bg = rgb565(30, 35, 60)
    px = [bg] * (w * h)
    for x in range(w):
        px[10 * w + x] = x * 487
    for y in range(20, 40):
        for x in range(w):
            px[y * w + x] = 0xFFFF if (x + y) % 2 else 0x0000
    px[60 * w:60 * w + MAX_RUN] = [0x1882] * MAX_RUN
    px[70 * w:70 * w + MAX_RUN + 1] = [0xED0A] * (MAX_RUN + 1)
    known = Shot(w, h, "none", 1234, tuple(px))

    lines = encode(known)
    assert all(len(line) <= LINE_RUNS * 4 and len(line) % 4 == 0 for line in lines[1:-1]), "line length"
    log = ["   0.10 >> s", "   0.12 << [hook] s", *(f"   0.20 << {line}" for line in lines), "   1.00 -- done"]
    for text in (lines, log, ["noise", *lines, "Saved: change", *lines]):
        shots = decode(text)
        assert shots and all(s == known for s in shots), "the round trip changed the image"
    for scene in (Shot(w, h, "feed", 1234, known.pixels, 312, (("fish", 67, 52), ("heart", -3, 0))),
                  Shot(w, h, "feed", 1234, known.pixels, 0)):
        assert decode(encode(scene)) == [scene], "the round trip changed a scene frame's header"

    def flip_color_bit(line):
        return line[:3] + ("B" if line[3] == "A" else "A") + line[4:]

    damaged = [lines[0], flip_color_bit(lines[1]), *lines[2:]]
    for bad, why in ((damaged, "crc"), (lines[:2] + lines[3:], "pixels"),
                     (lines[:3] + ["Saved: x"] + lines[3:], "base64")):
        try:
            decode(bad)
        except ShotError as e:
            assert why in str(e), f"{why}: {e}"
        else:
            raise AssertionError(f"a damaged dump ({why}) decoded")

    data = png(known)
    assert data[:8] == b"\x89PNG\r\n\x1a\n" and struct.unpack(">II", data[16:24]) == (w, h)
    idat_len = struct.unpack(">I", data[33:37])[0]
    raw = zlib.decompress(data[41:41 + idat_len])
    row = 3 * w + 1
    assert all(raw[y * row] == 0 for y in range(h))
    assert all(tuple(raw[y * row + 1 + 3 * x:y * row + 4 + 3 * x]) == rgb888(known.at(x, y))
               for y in range(h) for x in range(w)), "PNG pixels"
    assert all(rgb565(*rgb888(c)) == c for c in range(0x10000)), "RGB565 to RGB888 and back"
    assert rgb888(0xFFFF) == (255, 255, 255) and rgb888(0) == (0, 0, 0)
    print(f"self-test passed: {len(lines) - 2} lines, {sum(map(len, lines[1:-1])) // 4} runs, "
          f"{len(data)} B PNG")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("dump", nargs="?", help="a drive.py log or raw serial text (default stdin)")
    ap.add_argument("-o", "--out", help="the PNG to write")
    ap.add_argument("--self-test", action="store_true")
    args = ap.parse_args()
    if args.self_test:
        self_test()
        return 0
    if not args.out:
        ap.error("-o OUT.png is required")
    with (open(args.dump) if args.dump else sys.stdin) as f:
        try:
            shots = decode(f)
        except ShotError as e:
            print(f"bad shot: {e}", file=sys.stderr)
            return 1
    if not shots:
        print("no complete shot found", file=sys.stderr)
        return 1
    shot = shots[-1]
    save(shot, args.out)
    print(f"{args.out}: {shot.w}x{shot.h} scene={shot.scene} t={shot.t} ({len(shots)} shot(s) in the input)")
    return 0


if __name__ == "__main__":
    sys.exit(main())

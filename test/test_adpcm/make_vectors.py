#!/usr/bin/env python3
"""Writes test/test_adpcm/vectors.h: a clip from tools/voice_encode.py, and what it decodes to.

  test/test_adpcm/make_vectors.py

The input is made here, the same on every run: 1,200 samples at 16 kHz, a quiet start that jumps
to a loud chirp, so the step index climbs. 1,200 samples are two whole blocks and one of 190, whose
odd count of nibbles leaves a padded half byte.
"""
import math
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent.parent / "tools"))
import voice_encode  # noqa: E402

RATE = 16000
SAMPLES = 1200


def signal():
    out = []
    for n in range(SAMPLES):
        t = n / RATE
        loud = 600 if n < 150 else 24000
        out.append(round(loud * math.sin(2 * math.pi * (200 * t + 20000 * t * t))))  # 200 Hz rising 40 kHz/s
    return out


def c_array(kind, name, values, per_row):
    rows = ",\n".join("  " + ", ".join(str(v) for v in values[i:i + per_row]) for i in range(0, len(values), per_row))
    return f"constexpr {kind} {name}[{len(values)}] = {{\n{rows},\n}};\n"


def main():
    pcm = signal()
    clip = voice_encode.encode(pcm, RATE)
    _, decoded = voice_encode.decode(clip)
    out = ["// Written by make_vectors.py. Do not edit.\n",
           "#pragma once\n#include <stdint.h>\n\n",
           "// The samples given to tools/voice_encode.py's encode(), at 16 kHz.\n",
           c_array("int16_t", "INPUT", pcm, 12),
           "\n// The clip encode() made of them.\n",
           c_array("uint8_t", "CLIP", list(clip), 16),
           "\n// What voice_encode.py's decode() gives for the clip.\n",
           c_array("int16_t", "DECODED", decoded, 12)]
    (HERE / "vectors.h").write_text("".join(out))
    print(f"wrote vectors.h: {SAMPLES} samples, a clip of {len(clip)} B")


if __name__ == "__main__":
    main()

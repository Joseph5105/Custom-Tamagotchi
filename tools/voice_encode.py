#!/usr/bin/env python3
"""Encodes a voice clip for the Stick: IMA ADPCM, mono, in the clip format of include/adpcm.h.

  tools/voice_encode.py <in.wav|in.aiff> <out.ima> --rate 12000 [--preview out.wav] [--check]

The input is 16-bit PCM, WAV or AIFF (macOS `say -o` writes AIFF), mono or stereo. The tool mixes
it to mono, resamples it to --rate with a windowed-sinc low-pass at 0.45 of the lower rate, scales
its peak to -1 dBFS (the Hat is small, and a phone's microphone level varies), and encodes it.
Each step is plain integer or float arithmetic in a fixed order, so one input always gives the
same clip on one computer.

The encoder picks each nibble as the IMA reference encoder does, and keeps its state with the
decoder's own arithmetic (decode_nibble), so what it predicts is exactly what the Stick plays.
Any encoder may choose nibbles its own way: only the decoding is fixed.

--preview writes the decoded clip as a 16-bit WAV, to hear on this computer what the Stick plays.
--check decodes the clip with ffmpeg's adpcm_ima_wav, an IMA decoder written by others, and
fails unless every sample matches decode(). It also prints the SNR against the resampled input.
"""
import argparse
import math
import operator
import pathlib
import struct
import subprocess
import sys
import tempfile
import wave

MAGIC = b"IMA1"
HEADER = 12
BLOCK_BYTES = 256
BLOCK_SAMPLES = 1 + (BLOCK_BYTES - 4) * 2  # 505
RATE_MIN, RATE_MAX = 8000, 16000
VOICE_BYTES = 64 * 1024  # the spiffs partition's half kept for voice (ARCHITECTURE.md section 17)
SLOT_HEADER = 32  # as a note slot's header, which 15b's voice slot is likely to copy
PEAK = 32767 * 10 ** (-1 / 20)  # -1 dBFS

STEPS = [
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88,
    97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
    724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660,
    4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818,
    18500, 20350, 22385, 24623, 27086, 29794, 32767,
]
INDEX_STEP = [-1, -1, -1, -1, 2, 4, 6, 8]


def clip_bytes(samples):
    last = samples % BLOCK_SAMPLES
    return HEADER + samples // BLOCK_SAMPLES * BLOCK_BYTES + (4 + last // 2 if last else 0)


def decode_nibble(predictor, index, nibble):
    """The decoder's step, as src/adpcm.cpp's nextSample(): adds and shifts, then clamps."""
    step = STEPS[index]
    diff = step >> 3
    if nibble & 4:
        diff += step
    if nibble & 2:
        diff += step >> 1
    if nibble & 1:
        diff += step >> 2
    predictor = predictor - diff if nibble & 8 else predictor + diff
    predictor = max(-32768, min(32767, predictor))
    index = max(0, min(88, index + INDEX_STEP[nibble & 7]))
    return predictor, index


def choose_nibble(predictor, index, sample):
    """The IMA reference encoder's choice: the sign, then step, step/2 and step/4 in turn."""
    step = STEPS[index]
    diff = sample - predictor
    nibble = 8 if diff < 0 else 0
    diff = abs(diff)
    for bit in (4, 2, 1):
        if diff >= step:
            nibble |= bit
            diff -= step
        step >>= 1
    return nibble


def encode(pcm, rate):
    if not RATE_MIN <= rate <= RATE_MAX:
        raise ValueError(f"rate {rate} is outside {RATE_MIN} to {RATE_MAX}")
    if not pcm:
        raise ValueError("no samples")
    out = bytearray(MAGIC + struct.pack("<II", rate, len(pcm)))
    index = 0
    for at in range(0, len(pcm), BLOCK_SAMPLES):
        block = pcm[at:at + BLOCK_SAMPLES]
        predictor = block[0]
        out += struct.pack("<hBB", predictor, index, 0)
        nibbles = []
        for sample in block[1:]:
            nibble = choose_nibble(predictor, index, sample)
            predictor, index = decode_nibble(predictor, index, nibble)
            nibbles.append(nibble)
        nibbles.append(0)  # pads an odd count. An even one drops it below
        out += bytes(nibbles[i] | nibbles[i + 1] << 4 for i in range(0, len(nibbles) - 1, 2))
    assert len(out) == clip_bytes(len(pcm))
    return bytes(out)


def decode(clip):
    """(rate, samples) of a clip, as src/adpcm.cpp's clipDecodeBlock() gives them."""
    if len(clip) < HEADER or clip[:4] != MAGIC:
        raise ValueError("not a clip")
    rate, samples = struct.unpack_from("<II", clip, 4)
    if not RATE_MIN <= rate <= RATE_MAX or samples == 0 or len(clip) != clip_bytes(samples):
        raise ValueError("not a clip")
    pcm = []
    for at in range(0, samples, BLOCK_SAMPLES):
        off = HEADER + at // BLOCK_SAMPLES * BLOCK_BYTES
        predictor, index, _ = struct.unpack_from("<hBB", clip, off)
        index = min(index, 88)
        pcm.append(predictor)
        for i in range(1, min(BLOCK_SAMPLES, samples - at)):
            byte = clip[off + 4 + (i - 1) // 2]
            predictor, index = decode_nibble(predictor, index, byte & 0x0F if i & 1 else byte >> 4)
            pcm.append(predictor)
    return rate, pcm


def read_aiff(data):
    """(rate, channels, frames as bytes, big-endian) of a 16-bit AIFF or AIFF-C ('NONE', 'twos', 'sowt')."""
    if data[:4] != b"FORM" or data[8:12] not in (b"AIFF", b"AIFC"):
        raise ValueError("not an AIFF file")
    comm = ssnd = None
    at = 12
    while at + 8 <= len(data):
        kind, size = data[at:at + 4], struct.unpack_from(">I", data, at + 4)[0]
        body = data[at + 8:at + 8 + size]
        if kind == b"COMM":
            comm = body
        elif kind == b"SSND":
            ssnd = body[8 + struct.unpack_from(">I", body)[0]:]
        at += 8 + size + (size & 1)
    if comm is None or ssnd is None:
        raise ValueError("AIFF without COMM or SSND")
    channels, frames, bits = struct.unpack_from(">hIh", comm)
    exponent, mantissa = struct.unpack_from(">HQ", comm, 8)  # an 80-bit float
    rate = round(mantissa * 2.0 ** ((exponent & 0x7FFF) - 16383 - 63))
    compression = comm[18:22] if data[8:12] == b"AIFC" else b"NONE"
    if bits != 16 or compression not in (b"NONE", b"twos", b"sowt"):
        raise ValueError(f"AIFF of {bits} bits, {compression!r}: only 16-bit PCM")
    pcm = ssnd[:frames * channels * 2]
    if compression == b"sowt":
        pcm = b"".join(pcm[i + 1:i + 2] + pcm[i:i + 1] for i in range(0, len(pcm), 2))
    return rate, channels, pcm, ">"


def read_audio(path):
    """(rate, mono samples) of a 16-bit WAV or AIFF file."""
    data = pathlib.Path(path).read_bytes()
    if data[:4] == b"RIFF":
        with wave.open(str(path)) as w:
            if w.getsampwidth() != 2:
                raise ValueError(f"WAV of {8 * w.getsampwidth()} bits: only 16-bit PCM")
            rate, channels, pcm, order = w.getframerate(), w.getnchannels(), w.readframes(w.getnframes()), "<"
    else:
        rate, channels, pcm, order = read_aiff(data)
    values = struct.unpack(f"{order}{len(pcm) // 2}h", pcm)
    if channels == 1:
        return rate, list(values)
    return rate, [sum(values[i:i + channels]) / channels for i in range(0, len(values), channels)]


def resample(x, rate_in, rate_out):
    """x at rate_out: a Blackman-windowed sinc, 8 zero crossings a side, cutoff 0.45 of the lower rate."""
    if rate_in == rate_out:
        return [float(v) for v in x]
    fc = 0.45 * min(rate_in, rate_out) / rate_in  # in cycles per input sample
    half = math.ceil(8 / (2 * fc))
    pad = [0.0] * (half + 1)
    xp = pad + [float(v) for v in x] + pad
    tables = {}  # the taps for each fraction of an input sample, of which there are few
    out = []
    for n in range(len(x) * rate_out // rate_in):
        whole, rem = divmod(n * rate_in, rate_out)
        taps = tables.get(rem)
        if taps is None:
            frac = rem / rate_out
            taps = []
            for k in range(-half + 1, half + 1):
                t = k - frac
                window = 0.42 + 0.5 * math.cos(math.pi * t / half) + 0.08 * math.cos(2 * math.pi * t / half)
                taps.append((2 * fc if t == 0 else math.sin(2 * math.pi * fc * t) / (math.pi * t)) * window)
            total = sum(taps)
            taps = tables[rem] = [v / total for v in taps]
        out.append(sum(map(operator.mul, taps, xp[whole + 2:whole + 2 + 2 * half])))
    return out


def to_pcm(x):
    """x scaled so its peak is PEAK, rounded to 16-bit samples."""
    peak = max((abs(v) for v in x), default=0.0)
    scale = PEAK / peak if peak else 1.0
    return [max(-32768, min(32767, math.floor(v * scale + 0.5))) for v in x]


def ima_wav(clip):
    """The clip's blocks as a WAV of format 0x11 (IMA ADPCM), the last block padded whole."""
    rate, samples = struct.unpack_from("<II", clip, 4)
    blocks = clip[HEADER:]
    blocks += bytes(-len(blocks) % BLOCK_BYTES)
    fmt = struct.pack("<HHIIHHHH", 0x11, 1, rate, rate * BLOCK_BYTES // BLOCK_SAMPLES, BLOCK_BYTES, 4, 2,
                      BLOCK_SAMPLES)
    body = (b"WAVE" + b"fmt " + struct.pack("<I", len(fmt)) + fmt + b"fact" + struct.pack("<II", 4, samples)
            + b"data" + struct.pack("<I", len(blocks)) + blocks)
    return b"RIFF" + struct.pack("<I", len(body)) + body


def check_ffmpeg(clip, pcm):
    """Fails unless ffmpeg's IMA decoder gives exactly decode(clip). Returns the SNR against pcm, in dB."""
    _, ours = decode(clip)
    with tempfile.TemporaryDirectory() as tmp:
        path = pathlib.Path(tmp) / "clip.wav"
        path.write_bytes(ima_wav(clip))
        raw = subprocess.run(["ffmpeg", "-v", "error", "-i", str(path), "-f", "s16le", "-acodec", "pcm_s16le", "-"],
                             capture_output=True, check=True).stdout
    theirs = list(struct.unpack(f"<{len(raw) // 2}h", raw))[:len(ours)]
    if theirs != ours:
        first = next((i for i, (a, b) in enumerate(zip(ours, theirs)) if a != b), min(len(ours), len(theirs)))
        sys.exit(f"FAIL: ffmpeg decodes {len(theirs)} samples, and differs from decode() at sample {first}")
    noise = sum((a - b) ** 2 for a, b in zip(ours, pcm))
    signal = sum(v * v for v in pcm)
    return 10 * math.log10(signal / noise) if noise else math.inf


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("input")
    ap.add_argument("output")
    ap.add_argument("--rate", type=int, default=12000, help=f"Hz, {RATE_MIN} to {RATE_MAX} (default 12000)")
    ap.add_argument("--preview", help="also write the decoded clip as a 16-bit WAV")
    ap.add_argument("--check", action="store_true", help="cross-check the decoding with ffmpeg")
    args = ap.parse_args()

    rate_in, x = read_audio(args.input)
    pcm = to_pcm(resample(x, rate_in, args.rate))
    clip = encode(pcm, args.rate)
    pathlib.Path(args.output).write_bytes(clip)
    per_second = args.rate * BLOCK_BYTES / BLOCK_SAMPLES
    fits = (VOICE_BYTES - SLOT_HEADER - HEADER) / per_second
    print(f"{args.output}: {args.rate} Hz from {rate_in} Hz, {len(pcm)} samples, {1000 * len(pcm) // args.rate} ms,"
          f" {len(clip)} B ({per_second:.0f} B/s), {fits:.1f} s fit in 64 KB")
    if args.preview:
        with wave.open(args.preview, "wb") as w:
            w.setnchannels(1)
            w.setsampwidth(2)
            w.setframerate(args.rate)
            w.writeframes(struct.pack(f"<{len(pcm)}h", *decode(clip)[1]))
    if args.check:
        print(f"  ffmpeg's adpcm_ima_wav matches decode() on all {len(pcm)} samples,"
              f" SNR {check_ffmpeg(clip, pcm):.1f} dB against the resampled input")


if __name__ == "__main__":
    main()

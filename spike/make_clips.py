"""M13a spike: speech clips for the buzzer, as mono unsigned 8-bit PCM.

Run: python3 spike/make_clips.py   (macOS: needs `say` and `afconvert`)
Writes spike/clips/*.raw, which env:m5stick-c-voicespike embeds.
"""
import array
import math
import pathlib
import subprocess
import tempfile
import wave

TEXT = "Hi love, I miss you. The kitty says hello!"
VOICE = "Samantha"
OUT = pathlib.Path(__file__).parent / "clips"


def speech(rate, tmp):
    aiff = tmp / "say.aiff"
    if not aiff.exists():
        subprocess.run(["say", "-v", VOICE, TEXT, "-o", str(aiff)], check=True)
    wav = tmp / f"s{rate}.wav"
    subprocess.run(["afconvert", "-f", "WAVE", "-d", f"LEI16@{rate}", "-c", "1", str(aiff), str(wav)], check=True)
    with wave.open(str(wav)) as w:
        pcm = array.array("h", w.readframes(w.getnframes()))
    return [s / 32768 for s in pcm]


def normalize(x, peak=0.98):
    m = max(abs(s) for s in x) or 1
    return [s * peak / m for s in x]


def loud(x, rate):
    """High-pass (the buzzer has no bass), compress 4:1 above -26 dBFS, soft-clip, normalize."""
    a = math.exp(-2 * math.pi * 250 / rate)
    hp, prev_in, prev_out = [], 0.0, 0.0
    for s in x:
        prev_out = a * (prev_out + s - prev_in)
        prev_in = s
        hp.append(prev_out)
    hp = normalize(hp, 1.0)
    att, rel = math.exp(-1 / (0.002 * rate)), math.exp(-1 / (0.080 * rate))
    thresh, ratio, env, out = 10 ** (-26 / 20), 4.0, 0.0, []
    for s in hp:
        lvl = abs(s)
        env = (att if lvl > env else rel) * env + (1 - (att if lvl > env else rel)) * lvl
        gain = (env / thresh) ** (1 / ratio - 1) if env > thresh else 1.0
        out.append(s * gain)
    out = normalize(out, 1.0)
    return normalize([math.tanh(2.0 * s) for s in out])


def u8(x):
    return bytes(max(0, min(255, round(s * 127 + 128))) for s in x)


def main():
    OUT.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory() as d:
        tmp = pathlib.Path(d)
        clips = {
            "v8k": u8(normalize(speech(8000, tmp))),
            "v11k": u8(normalize(speech(11025, tmp))),
            "v16k": u8(normalize(speech(16000, tmp))),
            "v8k_loud": u8(loud(speech(8000, tmp), 8000)),
            "v11k_loud": u8(loud(speech(11025, tmp), 11025)),
        }
    total = 0
    for name, data in clips.items():
        (OUT / f"{name}.raw").write_bytes(data)
        total += len(data)
        print(f"{name}.raw {len(data)} B")
    print(f"total {total} B")


main()

#!/usr/bin/env python3
"""Send a voice message to the real Stick as the page does (ARCHITECTURE.md section 17, milestone 15b).

Usage (outside the sandbox, from the repo root, with the venv from SKILL.md):
  .claude/mqtt-venv/bin/python .claude/skills/verify-tamagotchi/scripts/voice_check.py \
      [--env .claude/online.env] [--clip assets/voice/spike-12k.ima] [--port P] [--heard-wait S]

This Mac logs in as `phone` over secure WebSocket, as the page does, finds the Stick by its retained
online flag on tama/+/online, and publishes the clip as voice chunks on tama/<id>/msg, QoS 1: a
12-byte header (kind 2, count u8, index u16, id u32, crc32 u32 of the whole clip, little-endian),
then 1,024 B, and the rest in the last. It reads BROKER_HOST, PHONE_USER and PHONE_PASS from the env
file itself and never prints them, nor the Stick's id (online_check.py's Log).

--clip takes a clip (.ima, as tools/voice_encode.py writes it) or a 16-bit WAV or AIFF, which it
encodes at 12 kHz the same way. A clip over 65,504 B (10.7 s at 12 kHz) is refused here, as the
page refuses it.

  - delivered: the retained state on tama/<id>/state says "voice": <the clip's id> within
    --deliver-wait (default 120 s, enough for a sleeping Stick's next timer wake), and "heard": 0
  - heard: with --port, the test build's l plays it (Voice: play, Voice: listen <id>, heard=<id>,
    Voice: done) and the retained state says "heard": <id>. Without --port, --heard-wait S waits S
    seconds for her A instead; 0 (the default) skips it
  - redelivered: the same clip again, all chunks, as the broker may deliver it twice. The Stick
    keeps it as it was, heard or not, and erases nothing (with --port: every chunk is
    Msg: duplicate, 0 erased)

With --port it also checks the serial side: the clip's chunks log Msg: stored and one
Msg: complete, then Voice: new <id>, chime (or no chime with the screen off).

It changes nothing in NVS. The voice it leaves is in the spiffs partition's second 64 KB.

Transcript: .claude/verify-evidence/voice-check-<timestamp>.log. Exit 0 = every check passed.
"""
import argparse, json, os, pathlib, random, re, struct, subprocess, sys, time, uuid, zlib

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE.parents[3] / "tools"))
from online_check import Client, Fail, Log, check, read_env  # noqa: E402
import voice_encode  # noqa: E402

KIND_VOICE = 2
CHUNK = 1024
CLIP_MAX = 64 * 1024 - 32  # the voice region less its header (include/messages.h VOICE_CLIP_MAX)
RATE = 12000
FIND_S = 3
STICK_ID = re.compile(r"[a-km-np-z2-9]{8}")  # data/app.js's STICK_ID: test-... ids never match


def load_clip(path):
    """The clip's bytes, rate and samples. Exits with why if it can't be a voice message."""
    data = pathlib.Path(path).read_bytes()
    if data[:4] != voice_encode.MAGIC:
        try:
            rate_in, x = voice_encode.read_audio(path)
            data = voice_encode.encode(voice_encode.to_pcm(voice_encode.resample(x, rate_in, RATE)), RATE)
        except ValueError as e:
            sys.exit(f"{path}: {e}")
    rate, samples = struct.unpack_from("<II", data, 4)
    if len(data) != voice_encode.clip_bytes(samples):
        sys.exit(f"{path}: {len(data)} B is not a whole clip")
    if len(data) > CLIP_MAX:
        sys.exit(f"{path}: {len(data)} B is over the {CLIP_MAX} B a voice may be")
    return data, rate, samples


def chunks(data, msg_id):
    count = -(-len(data) // CHUNK)
    crc = zlib.crc32(data)
    return [struct.pack("<BBHII", KIND_VOICE, count, i, msg_id, crc) + data[i * CHUNK:(i + 1) * CHUNK]
            for i in range(count)]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--env", default=".claude/online.env")
    ap.add_argument("--clip", default="assets/voice/spike-12k.ima")
    ap.add_argument("--port", help="the Stick's serial port, running the test build: checks its lines and presses l")
    ap.add_argument("--deliver-wait", type=float, default=120)
    ap.add_argument("--heard-wait", type=float, default=0, help="without --port: seconds to wait for her A")
    args = ap.parse_args()
    env = read_env(args.env)
    os.makedirs(".claude/verify-evidence", exist_ok=True)
    path = time.strftime(".claude/verify-evidence/voice-check-%Y%m%d-%H%M%S.log")
    log = Log(path, env)
    git = subprocess.run(["git", "rev-parse", "--short", "HEAD"], capture_output=True, text=True).stdout.strip()
    data, rate, samples = load_clip(args.clip)
    msg_id = random.getrandbits(32) | 1
    parts = chunks(data, msg_id)
    log.note("--", f"git {git}, voice {msg_id:08x}: {args.clip}, {rate} Hz, {samples} samples,"
                   f" {1000 * samples // rate} ms, {len(data)} B, {len(parts)} chunks")

    s = None
    if args.port:
        from drive import Session, mask
        s = Session(args.port, log.f)
        s.note = lambda kind, text: log.note(kind, mask(text))
    results, p, fails = [], None, (Fail,)
    if s:
        from regress import Fail as RegressFail
        fails = (Fail, RegressFail)

    def run(name, fn):
        try:
            results.append((name, "PASS", fn() or ""))
        except fails as e:
            results.append((name, "FAIL", str(e)))

    try:
        if s:
            from regress import lines_until, state
            st = state(s)
            check("voice" in st, "[state] has no voice=: flash this branch's test build")
            check(st["wifi"] == "online", "the Stick isn't Online")
        p = Client(log, env, "phone", f"phone-voice-{uuid.uuid4().hex[:6]}", transport="websockets")
        check(p.up() == "Success", "phone login")
        p.sub("tama/+/online")
        p.sub("tama/+/state")
        time.sleep(FIND_S)
        # As the page does: any retained flag names a Stick, asleep (0) or up (1).
        flags = {m[0].split("/")[1]: m[1] for m in p.got
                 if m[0].endswith("/online") and STICK_ID.fullmatch(m[0].split("/")[1])}
        online = set(flags)
        if len(online) > 1:  # a stale flag from an old id stays retained: take the Stick that is up
            up = {dev for dev, flag in flags.items() if flag in ("1", b"1")}
            # All asleep: the Stick whose retained state has this firmware's voice field
            states = {m[0].split("/")[1]: m[1] for m in p.got if m[0].endswith("/state")}
            raw = lambda v: v.encode() if isinstance(v, str) else (v or b"")
            online = up or {dev for dev in flags if b'"voice"' in raw(states.get(dev))}
        check(len(online) == 1, f"want one Stick on the broker, found {len(online)}")
        dev = online.pop()
        log.secrets.append((dev, "<stick>"))
        msg, state_topic = f"tama/{dev}/msg", f"tama/{dev}/state"
        p.sub(state_topic)

        def latest():
            states = [m for m in p.got if m[0] == state_topic]
            return json.loads(states[-1][1]) if states else None

        def state_after(since, pred, timeout):
            m = p.wait_for(lambda m: m[0] == state_topic and m[3] >= since and pred(json.loads(m[1])), timeout)
            return json.loads(m[1]) if m else None

        def send():
            if s:
                s.pending.clear()
            sent = time.time()
            for i, part in enumerate(parts):
                info = p.c.publish(msg, part, qos=1)
                info.wait_for_publish(10)
                check(info.is_published(), f"chunk {i} got no PUBACK")
            log.note(">m", f"phone {len(parts)} voice chunks on <msg>, {sum(map(len, parts))} B,"
                           f" all acked in {time.time() - sent:.2f} s")
            return sent

        def delivered():
            sent = send()
            delivered.at = sent
            why = ""
            if s:  # the serial lines first, before the port's buffer fills
                lines = lines_until(s, f"Voice: new {msg_id:08x}", args.deliver_wait)
                got = [l for l in lines if l.startswith("Msg: ")]
                stored = sum("Msg: stored, voice chunk" in l for l in got)
                check(stored == len(parts) - 1, f"want {len(parts) - 1} stored: {got}")
                check(sum("Msg: complete, voice chunk" in l for l in got) == 1, f"want one complete: {got}")
                ms = [int(re.search(r", (\d+) ms,", l)[1]) for l in got if "voice chunk" in l]
                erased = sum(int(re.search(r", (\d+) erased", l)[1]) for l in got if "voice chunk" in l)
                after = state(s)
                check(after["voice"] == f"{msg_id:08x}", f"[state] voice={after['voice']}")
                why = (f"; {stored} stored + 1 complete, chunk flash ms max {max(ms)} sum {sum(ms)}, {erased} sectors"
                       f" erased; {lines[-1]}; loop_ms {after['loop_ms']} heap_min {after['heap_min']}"
                       f" heap_block {after['heap_block']}")
            js = state_after(sent, lambda js: js.get("voice") == msg_id, args.deliver_wait)
            check(js, f"no state with voice {msg_id:08x} within {args.deliver_wait:.0f} s")
            check(js["heard"] == 0, f"a new voice is heard already: {js['heard']:08x}")
            return f"state voice={js['voice']:08x} heard=0 {time.time() - sent:.1f} s after the first chunk" + why

        def heard():
            pressed = time.time()
            if s:
                s.pending.clear()
                s.send("l")
                lines = lines_until(s, "Voice: done", 3 + samples / rate + 5)
                text = "\n".join(lines)
                check(f"Voice: listen {msg_id:08x}, heard={msg_id:08x}" in text, f"no listen line: {lines}")
                check("Voice: play" in text and "stopped" not in lines[-1], f"the clip didn't play whole: {lines}")
            wait = 15 if s else args.heard_wait
            js = state_after(delivered.at, lambda js: js.get("heard") == msg_id, wait)
            check(js, f"no state with heard {msg_id:08x} within {wait:.0f} s")
            heard.ok = True
            return f"state heard={js['heard']:08x} {time.time() - pressed:.1f} s after " + (lines[-1] if s else "the wait began")
        heard.ok = False

        def redelivered():
            send()
            want = msg_id if heard.ok else 0
            why = f"state still voice=<same> heard={want:08x}"
            if s:
                lines = lines_until(s, f"Msg: duplicate, voice chunk {len(parts) - 1} ", 30)
                got = [l for l in lines if "voice chunk" in l]
                check(len(got) == len(parts) and all("duplicate" in l and ", 0 erased" in l for l in got),
                      f"want {len(parts)} duplicates, 0 erased: {got}")
                why += f"; {len(got)} x Msg: duplicate, 0 erased"
            time.sleep(5)
            js = latest()
            check(js and js.get("voice") == msg_id and js.get("heard") == want, f"state after the redelivery: {js}")
            return why

        run("delivered", delivered)
        if s or args.heard_wait > 0:
            run("heard", heard)
        run("redelivered", redelivered)
    except fails as e:
        results.append(("voice", "NOT DONE", str(e)))
    finally:
        if p:
            p.down()
        if s:
            s.ser.close()
    for name, verdict, why in results:
        log.note("==", f"{verdict} {name} {why}")
    print(f"evidence: {path}")
    return 0 if results and all(v == "PASS" for _, v, _ in results) else 1


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Send notes to the real Stick as the page will (ARCHITECTURE.md section 17, milestone 13b).

Usage (outside the sandbox, from the repo root, with the venv from SKILL.md):
  .claude/mqtt-venv/bin/python .claude/skills/verify-tamagotchi/scripts/msg_check.py [--port P] [--env F]

The Stick runs the test build, Online, joined to the home Wi-Fi with the broker saved. This Mac
logs in as `phone` over secure WebSocket, as the page does, and publishes each note as 13 chunks
on tama/<id>/msg, QoS 1: a 12-byte header (kind u8, count u8, index u16, id u32, crc32 u32,
little-endian), then 1,024 B, and 416 B in the last. It reads BROKER_HOST, PHONE_USER and PHONE_PASS
from .claude/online.env and never prints them, nor the Stick's id (online_check.py's Log).

  - note-arrives: a note comes in, Msg: complete, [state] notes= goes up by 1, and the retained state
    on tama/<id>/state carries the same notes
  - note-cost: every chunk's flash time, and loop_ms, heap_min and heap_block in [state] after it.
    loop_ms <= 400, heap_min >= 61,440, and heap_block no lower than before the note. heap_block is
    42,996 B with MQTT up on main's build too (13b's notes), so it isn't held to 61,440
  - survives-reset: after a reset, Notes: loaded keeps it and [state] shows the same notes
  - refused: a truncated chunk, a chunk of kind 3 (no such kind: 2 is a voice, voice_check.py), a
    wrong count, a wrong size, id 0, and a note whose CRC is wrong are each dropped, and notes= doesn't change
  - cut-off: a reset while a note's chunks are still coming in. After the boot the note is not kept,
    the notes kept before are, the pet loads, and each chunk the broker delivers again is an orphan
  - read: the hook's r marks the newest note read. [state] read= is its id, notes= goes down, the
    retained state says so, and both survive a reset
  - idle: a note that stops after chunk 3 is dropped NOTE_IDLE_MS (120 s) later: chunk 4 is an orphan
  - ring: after a reset (a full start limit), 4 notes: the 3 kept are the newest, and the read note
    went only as a note completed
  - orphans: with every place full, chunks 5 to 12 of a note never started are orphans, and all 3
    notes are still kept after a reset
  - flood: after a reset, chunk 0s with fresh ids as fast as the broker takes them, for 60 s. The
    first START_BURST (4) start, each erasing 1 sector, and every later one is throttled with
    0 erased. The kept notes, notes= and read= are the same after a reset, loop_ms <= 400 and
    heap_min >= 61,440
  - checkin: on battery (u, f) the Stick sleeps, a note goes out, and the timer wake takes it in
    before it sleeps again, within 20 s of Wake: timer

It changes nothing in NVS. The notes it leaves are in the spiffs partition: copy 0x3D0000 (64 KB)
first and write it back after (features/messages.md).

Transcript: .claude/verify-evidence/msg-check-<timestamp>.log. Exit 0 = every check passed.
"""
import argparse, json, os, random, re, struct, subprocess, sys, threading, time, uuid, zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from online_check import Client, Fail, Log, check, read_env  # noqa: E402

NOTE_W, NOTE_H = 127, 96
NOTE_BYTES = 256 * 2 + NOTE_W * NOTE_H  # 12,704
CHUNK = 1024
COUNT = -(-NOTE_BYTES // CHUNK)  # 13
LOOP_MAX_MS = 400
HEAP_FLOOR = 61440
CHECKIN_NOTE_S = 20
WAKE_S = 75
NOTE_IDLE_S = 120
KEPT = 3
START_BURST = 4
FLOOD_S = 60


def note_bytes(seed):
    """A note as the page makes it: 256 RGB565 colors, then a byte per pixel."""
    rnd = random.Random(seed)
    palette = b"".join(struct.pack("<H", rnd.randrange(65536)) for _ in range(256))
    pixels = bytes((x * 2 + y + seed) & 0xFF for y in range(NOTE_H) for x in range(NOTE_W))
    return palette + pixels


def chunks(data, msg_id, kind=1, count=None, crc=None):
    count = COUNT if count is None else count
    crc = zlib.crc32(data) if crc is None else crc
    return [struct.pack("<BBHII", kind, count, i, msg_id, crc) + data[i * CHUNK:(i + 1) * CHUNK]
            for i in range(-(-len(data) // CHUNK))]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--env", default=".claude/online.env")
    ap.add_argument("--port")
    ap.add_argument("--only", help="comma-separated sub-features to run, e.g. survives-reset,cut-off")
    args = ap.parse_args()
    env = read_env(args.env)
    os.makedirs(".claude/verify-evidence", exist_ok=True)
    path = time.strftime(".claude/verify-evidence/msg-check-%Y%m%d-%H%M%S.log")
    log = Log(path, env)
    git = subprocess.run(["git", "rev-parse", "--short", "HEAD"], capture_output=True, text=True).stdout.strip()
    log.note("--", f"git {git}, notes to the Stick as the page sends them")

    from drive import Session, find_port, mask
    from regress import Fail as RegressFail, boot, first_boot, lines_until, press, state
    port = args.port or find_port()
    check(port, "no Stick found")
    s = Session(port, log.f)
    s.note = lambda kind, text: log.note(kind, mask(text))
    results, p = [], None

    def run(name, fn):
        if args.only and name not in args.only.split(","):
            return
        try:
            results.append((name, "PASS", fn() or ""))
        except (Fail, RegressFail) as e:
            results.append((name, "FAIL", str(e)))

    def msg_lines(lines):
        return [l for l in lines if l.startswith("Msg: ")]

    try:
        first_boot(s)
        start = state(s)
        check(start["wifi"] == "online", "the Stick isn't Online: set up the home Wi-Fi and broker, then Net to Online")
        boot(s, new_pet=False)
        up = lines_until(s, "MQTT: up as tama-", 40)[-1]
        dev = re.search(r"MQTT: up as tama-([a-z0-9]{8})", up)[1]
        log.secrets.append((dev, "<stick>"))
        msg, state_topic = f"tama/{dev}/msg", f"tama/{dev}/state"
        p = Client(log, env, "phone", f"phone-msg-{uuid.uuid4().hex[:6]}", transport="websockets")
        check(p.up() == "Success", "phone login")
        p.sub(state_topic)
        ids = []

        def send(parts, until=None, timeout=15):
            s.pending.clear()
            for part in parts:
                p.c.publish(msg, part, qos=1)
            log.note(">m", f"phone {len(parts)} chunk(s) on <msg>, {sum(map(len, parts))} B")
            return lines_until(s, until, timeout) if until else None

        def send_note(seed, timeout=15):
            msg_id = random.getrandbits(32)
            lines = send(chunks(note_bytes(seed), msg_id), "Msg: complete", timeout)
            ids.append(msg_id)
            return msg_id, lines

        def retained_notes(since):
            m = p.wait_for(lambda m: m[0] == state_topic and m[3] >= since and "notes" in json.loads(m[1]), 10)
            check(m, "no state with notes after the note")
            return json.loads(m[1])

        def note_arrives():
            before = state(s)  # also starts loop_ms over
            sent = time.time()
            msg_id, lines = send_note(1)
            took = time.time() - sent
            got = msg_lines(lines)
            check(sum("stored" in l for l in got) == COUNT - 1, f"want {COUNT - 1} stored: {got}")
            after = state(s)
            check(int(after["notes"]) == int(before["notes"]) + 1, f"notes {before['notes']} -> {after['notes']}")
            js = retained_notes(sent)
            check(js["notes"] == int(after["notes"]), f"state notes {js['notes']} vs [state] {after['notes']}")
            ms = [int(re.search(r", (\d+) ms,", l)[1]) for l in got]
            note_arrives.cost = (ms, before, after)
            return f"{COUNT} chunks to Msg: complete in {took:.2f} s; notes {before['notes']} -> {after['notes']}; state notes={js['notes']} read={js['read']}"

        def note_cost():
            ms, before, after = note_arrives.cost
            check(int(after["loop_ms"]) <= LOOP_MAX_MS, f"loop_ms {after['loop_ms']}")
            check(int(after["heap_min"]) >= HEAP_FLOOR, f"heap_min {after['heap_min']}")
            check(int(after["heap_block"]) >= int(before["heap_block"]),
                  f"heap_block {before['heap_block']} -> {after['heap_block']}")
            return (f"chunk flash ms min {min(ms)} max {max(ms)} sum {sum(ms)}; loop_ms {after['loop_ms']} (bar {LOOP_MAX_MS});"
                    f" heap {after['heap']} heap_min {after['heap_min']} (bar {HEAP_FLOOR})"
                    f" heap_block {before['heap_block']} -> {after['heap_block']}")

        def survives_reset():
            before = state(s)
            lines = boot(s, new_pet=False)
            loaded = next((l for l in lines if l.startswith("Notes: ")), "")
            survives_reset.kept = loaded.split(" kept")[0]
            check("Pet: loaded" in "\n".join(lines), "the pet didn't load")
            after = state(s)
            check(after["notes"] == before["notes"], f"notes {before['notes']} -> {after['notes']}")
            lines_until(s, "MQTT: up as", 40)
            return f"{loaded}; notes={after['notes']}"

        def refused():
            before = state(s)
            good = chunks(note_bytes(2), random.getrandbits(32))
            cases = [("too short", [good[0][:5]]),
                     ("bad kind", [chunks(note_bytes(2), 7, kind=3)[0]]),
                     ("bad count", [chunks(note_bytes(2), 8, count=14)[0]]),
                     ("bad size", [good[3][:-1]]),
                     ("bad id", [chunks(note_bytes(2), 0)[0]])]
            seen = []
            for want, parts in cases:
                lines = send(parts, "Msg: ", 8)
                check(want in lines[-1], f"want {want!r}: {lines[-1]}")
                seen.append(want)
            bad_crc = chunks(note_bytes(3), random.getrandbits(32), crc=zlib.crc32(note_bytes(3)) ^ 1)
            lines = send(bad_crc, "Msg: bad crc", 15)
            check(not any("complete" in l for l in msg_lines(lines)), "a bad CRC completed")
            seen.append("bad crc")
            after = state(s)
            check(after["notes"] == before["notes"], f"notes {before['notes']} -> {after['notes']}")
            return f"{', '.join(seen)}; notes stays {after['notes']}"

        def cut_off():
            before = state(s)
            data = note_bytes(4)
            parts = chunks(data, random.getrandbits(32))
            s.pending.clear()
            for part in parts:
                p.c.publish(msg, part, qos=1)
            lines_until(s, "Msg: stored, chunk 5 ", 15)
            s.pending.clear()
            s.reset()
            for line in s.read_lines(time.time() + 40):
                if "MQTT: up as" in line:
                    break
            s.wait(6)  # the broker delivers again what the Stick never acknowledged
            lines = list(s.pending)  # every line since the reset
            text = "\n".join(lines)
            check("Pet: loaded" in text, "the pet didn't load after the cut")
            # A chunk the Stick printed just before the reset can still arrive after the pulse.
            booted = next((i for i, l in enumerate(lines) if l.startswith("Notes: ")), len(lines))
            again = msg_lines(lines[booted:])
            check(again and all(l.startswith("Msg: orphan") for l in again), f"want only orphans: {again}")
            after = state(s)
            check(after["notes"] == before["notes"], f"notes {before['notes']} -> {after['notes']}")
            loaded = next((l for l in lines if l.startswith("Notes: ")), "")
            check(loaded.split(" kept")[0] == survives_reset.kept, f"{loaded} vs {survives_reset.kept} kept before")
            return f"reset after chunk 5; {loaded}; {len(again)} chunk(s) delivered again, each an orphan; notes={after['notes']}"

        def read():
            before = state(s)
            sent = time.time()
            press(s, "r", "Notes: read")
            after = state(s)
            check(int(after["notes"]) == int(before["notes"]) - 1, f"notes {before['notes']} -> {after['notes']}")
            check(int(after["read"], 16) == ids[0], f"read={after['read']}, the newest note is {ids[0]:08x}")
            m = p.wait_for(lambda m: m[0] == state_topic and m[3] >= sent and json.loads(m[1]).get("read") == ids[0], 70)
            check(m, "no state with the read id")
            boot(s, new_pet=False)
            again = state(s)
            check((again["notes"], again["read"]) == (after["notes"], after["read"]), f"after a reset {again}")
            lines_until(s, "MQTT: up as", 40)
            return f"read={after['read']} notes {before['notes']} -> {after['notes']}; the state's read matches; kept after a reset"

        def idle():
            parts = chunks(note_bytes(5), random.getrandbits(32))
            lines = send(parts[:4], "Msg: stored, chunk 3 ", 15)
            check(len(msg_lines(lines)) == 4, f"want 4 stored: {msg_lines(lines)}")
            time.sleep(NOTE_IDLE_S + 2)
            lines = send(parts[4:5], "Msg: ", 10)
            check(lines[-1].startswith("Msg: orphan, chunk 4 "), f"chunk 4 after {NOTE_IDLE_S + 2} s: {lines[-1]}")
            return f"chunks 0 to 3 stored; {NOTE_IDLE_S + 2} s later chunk 4: {lines[-1]}"

        def orphans():
            parts = chunks(note_bytes(6), random.getrandbits(32))[5:]
            lines = send(parts, "Msg: orphan, chunk 12 ", 15)
            got = msg_lines(lines)
            check(len(got) == len(parts) and all(l.startswith("Msg: orphan") for l in got), f"want orphans: {got}")
            lines = boot(s, new_pet=False)
            loaded = next((l for l in lines if l.startswith("Notes: ")), "")
            check(loaded.startswith(f"Notes: {KEPT} kept"), loaded)
            lines_until(s, "MQTT: up as", 40)
            return f"{len(got)} orphans; after a reset {loaded}"

        def ring():
            boot(s, new_pet=False)  # a full start limit for the 4 notes
            lines_until(s, "MQTT: up as", 40)
            for seed in range(10, 14):
                send_note(seed)
            lines = boot(s, new_pet=False)
            loaded = next((l for l in lines if l.startswith("Notes: ")), "")
            check(loaded.startswith(f"Notes: {KEPT} kept"), loaded)
            st = state(s)
            check(st["read"] == "00000000", f"the read note was the oldest and went, read={st['read']}")
            lines_until(s, "MQTT: up as", 40)
            return f"{loaded}; read={st['read']} notes={st['notes']}"

        def flood():
            loaded = next((l for l in boot(s, new_pet=False) if l.startswith("Notes: ")), "")
            lines_until(s, "MQTT: up as", 40)
            before = state(s)  # also starts loop_ms over
            head = chunks(note_bytes(30), 1)[0]
            sent = [0]

            def publish():
                end, window = time.time() + FLOOD_S, []
                while time.time() < end:
                    part = head[:4] + struct.pack("<I", random.getrandbits(31) + 1) + head[8:]
                    window.append(p.c.publish(msg, part, qos=1))
                    sent[0] += 1
                    if len(window) >= 16:
                        window.pop(0).wait_for_publish(5)

            s.pending.clear()
            s.mute_received = True
            t0 = time.time()
            sender = threading.Thread(target=publish)
            sender.start()
            got, quiet = [], time.time() + FLOOD_S + 10
            while time.time() < quiet:
                for line in s.read_lines(min(quiet, time.time() + 1)):
                    if line.startswith("Msg: "):
                        got.append(line)
                        if not sender.is_alive():
                            quiet = time.time() + 5
            sender.join()
            s.mute_received = False
            took = [l.split(",")[0][5:] for l in got]
            erased = [int(re.search(r", (\d+) erased,", l)[1]) for l in got]
            first = next((i for i, t in enumerate(took) if t == "throttled"), len(took))
            log.note("--", f"flood: {sent[0]} sent in {FLOOD_S} s, {len(got)} Msg: lines in {time.time() - t0:.0f} s")
            check(took[:first] == ["stored"] * START_BURST, f"want {START_BURST} stored first: {got[:first + 1]}")
            check(all(t == "throttled" for t in took[first:]), f"a start after the burst: {sorted(set(took[first:]))}")
            check(all(e == 1 for e in erased[:first]), f"erases of the starts: {erased[:first]}")
            check(sum(erased[first:]) == 0, f"{sum(erased[first:])} sectors erased while throttled")
            after = state(s)
            check(int(after["loop_ms"]) <= LOOP_MAX_MS, f"loop_ms {after['loop_ms']}")
            check(int(after["heap_min"]) >= HEAP_FLOOR, f"heap_min {after['heap_min']}")
            again = next((l for l in boot(s, new_pet=False) if l.startswith("Notes: ")), "")
            lines_until(s, "MQTT: up as", 40)
            st = state(s)
            check(again.split(" loaded")[0] == loaded.split(" loaded")[0], f"{loaded} -> {again}")
            check((st["notes"], st["read"]) == (before["notes"], before["read"]), f"{before} -> {st}")
            ms = [int(re.search(r", (\d+) ms,", l)[1]) for l in got[first:]] or [0]
            return (f"{sent[0]} chunk 0s in {FLOOD_S} s, {len(got)} taken ({len(got) / FLOOD_S:.1f}/s): {first} stored with"
                    f" {sum(erased[:first])} erased, then {len(got) - first} throttled with {sum(erased[first:])} erased,"
                    f" max {max(ms)} ms; loop_ms {after['loop_ms']} heap_min {after['heap_min']}; after a reset"
                    f" {again.split(' loaded')[0]}, notes={st['notes']} read={st['read']}")

        def checkin():
            before = state(s)
            press(s, "u", "[hook] u")
            press(s, "f", "[hook] f")
            lines_until(s, "Power: sleep, wake on A or in 60 s", 14)
            time.sleep(3)
            msg_id = random.getrandbits(32)
            send(chunks(note_bytes(20), msg_id))
            lines_until(s, "Wake: timer", WAKE_S)
            woke = time.time()
            lines = lines_until(s, "Power: sleep, wake on A or in 60 s", CHECKIN_NOTE_S + 5)
            awake = time.time() - woke
            ended = next((l for l in lines if "Check-in: ended" in l), "")
            check(any("Msg: complete" in l for l in lines), f"the note never completed: {msg_lines(lines)}")
            check(awake <= CHECKIN_NOTE_S, f"awake {awake:.1f} s")
            boot(s, new_pet=False)
            after = state(s)
            check(int(after["notes"]) == min(int(before["notes"]) + 1, KEPT), f"notes {before['notes']} -> {after['notes']}")
            return f"awake {awake:.1f} s (bar {CHECKIN_NOTE_S}); {ended.split('Check-in: ')[-1]}; notes={after['notes']}"

        run("note-arrives", note_arrives)
        run("note-cost", note_cost)
        run("survives-reset", survives_reset)
        run("refused", refused)
        run("cut-off", cut_off)
        run("read", read)
        run("idle", idle)
        run("ring", ring)
        run("orphans", orphans)
        run("flood", flood)
        run("checkin", checkin)
    except (Fail, RegressFail) as e:
        results.append(("stick", "NOT DONE", str(e)))
    finally:
        if p:
            p.down()
        s.ser.close()
    for name, verdict, why in results:
        log.note("==", f"{verdict} {name} {why}")
    print(f"evidence: {path}")
    return 0 if results and all(v == "PASS" for _, v, _ in results) else 1


if __name__ == "__main__":
    sys.exit(main())

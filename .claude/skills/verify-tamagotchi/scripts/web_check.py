#!/usr/bin/env python3
"""Check the Wi-Fi web app over real HTTP (ARCHITECTURE.md section 12, Part C row 8).

Usage (outside the sandbox, test build flashed, the Stick on USB):
  ~/.platformio/penv/bin/python .claude/skills/verify-tamagotchi/scripts/web_check.py [--join] [--port P]

Over serial, the Stick turns its Wi-Fi on through Settings and gets a known pet (a Baby an hour
after hatching, fullness 65). Then curl, against http://192.168.4.1, checks that:
  - GET / and GET /app.js serve the page
  - GET /api/pet returns the same pet as the [state] line
  - POST {"action":"feed"} is queued (202) and changes both, through "Action: Feed" and a save
  - bad requests get 400, 404, 405 or 413, queue nothing, and never restart the Stick
  - free heap stays above 60 KB with Wi-Fi on, through a burst of requests
  - with a client polling /api/pet and web actions playing their jingles, the bob keeps its
    500 ms and no loop stalls
  - a joined phone keeps the Stick out of deep sleep, even on battery (the hook's u)
  - POST /api/setup (10a) refuses a missing field, a body over 256 bytes, a Wi-Fi name over 32
    bytes and a short password, and saves a good form for a home Wi-Fi that doesn't exist. No
    password from the form ever shows on serial
Then, with this Mac back on its own network, the Stick goes Online with that saved home Wi-Fi:
it fails, retries with a longer wait, keeps its heap, and Off and Local still work after it.
At the end the Stick's settings, Wi-Fi setting and pet go back as they were (an esptool copy of
the NVS, as regress.py does).

curl only reaches the Stick from its own network. Without --join, join it yourself first: the
name and password show in Settings while Wi-Fi is on. With --join, the script joins it, runs the
checks, then puts the Mac back: it turns the Stick's Wi-Fi off and forgets the Stick's network,
and macOS returns to the network it knows. If it hasn't within 20 s, the script turns the Mac's
Wi-Fi off and on once. Each network change runs once, never in a loop. If the Mac isn't back
online after that, the script says so loudly.

Transcript: .claude/verify-evidence/web-check-<timestamp>.log, with the password masked.
Exit 0 = every check passed and the Mac (with --join) is back online.
"""
import argparse, json, os, re, subprocess, sys, tempfile, threading, time, urllib.parse, urllib.request

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from drive import RAW_LINES, Session, find_port, mask  # noqa: E402
from regress import (AP_IP, BOB_MS, HATCH, HEAP_FLOOR, LOOP_MS, NVS, SCENE_S, TEST_SSID, Fail,  # noqa: E402
                     access_point, boot, check, esptool, first_boot, git_version, hatch, is_state,
                     online_fails, open_wifi_item, press, restore_pet, set_wifi, state, wake)

URL = f"http://{AP_IP}"
FIELDS = ("stage", "form", "full", "happy", "hyg", "energy", "poops", "asleep", "sick", "age",
          "mistakes", "last")  # the pet fields /api/pet and [state] share
ONLINE_URL = "http://captive.apple.com/hotspot-detect.html"  # what macOS itself checks
BURST = 20
POLL_S = 0.5  # the page polls every 3 s. The timing check polls six times as often
FAKE_PASS = "fake-pass-for-10a"
SETUP = {"ssid": TEST_SSID, "pass": FAKE_PASS, "host": "", "user": "", "key": "",
         "tz": "PST8PDT,M3.2.0,M11.1.0"}


def curl(s, *args):
    """Run curl against the Stick and log the command and the answer. Returns (status, type, body)."""
    cmd = ["curl", "-s", "-m", "8", "-w", "\n%{http_code} %{content_type}", *args]
    s.note("$", " ".join(a if len(a) < 120 else a[:60] + f"...({len(a)} chars)" for a in cmd[6:]))
    out = subprocess.run(cmd, capture_output=True, text=True).stdout
    body, _, tail = out.rpartition("\n")
    status, _, ctype = tail.partition(" ")
    s.note("<-", f"{status} {ctype} {body[:300]}")
    return int(status or 0), ctype, body


def post(s, body, path="/api/action", ctype="application/json"):
    return curl(s, "-X", "POST", "-H", f"Content-Type: {ctype}", "--data-binary", body, URL + path)


def post_form_body_unlogged(s, body):
    with tempfile.NamedTemporaryFile("w", suffix=".form", delete=False) as f:
        f.write(body)
    try:
        return post(s, "@" + f.name, path="/api/setup", ctype="application/x-www-form-urlencoded")
    finally:
        os.unlink(f.name)


def status_of(*args):
    """curl's HTTP status alone, with nothing logged, for the timing check's poller thread."""
    cmd = ["curl", "-s", "-m", "8", "-o", "/dev/null", "-w", "%{http_code}", *args]
    return int(subprocess.run(cmd, capture_output=True, text=True).stdout or 0)


def serial_lines(s, secs=0.4):
    """What the Stick printed since the last read, after listening `secs` more."""
    s.wait(secs)
    lines = list(s.pending)
    s.pending.clear()
    return lines


def pet_matches_state(s):
    """GET /api/pet, then [state]: every shared field must agree. A minute can tick between the two
    reads, so a mismatch is read once more before it fails."""
    for _ in range(2):
        status, ctype, body = curl(s, URL + "/api/pet")
        check(status == 200 and ctype.startswith("application/json"), f"GET /api/pet: {status} {ctype}")
        pet = json.loads(body)
        st = state(s)
        got = {k: int(pet[k]) if isinstance(pet[k], bool) else pet[k] for k in FIELDS}
        want = {k: st[k] for k in FIELDS}
        if got == want:
            return pet, st
        s.note("--", f"differs, reading again: /api/pet {got} [state] {want}")
    raise Fail(f"/api/pet {got} differs from [state] {want}")


def checks(s, results):
    def run(name, fn):
        try:
            results.append((name, "PASS", fn() or ""))
        except Fail as e:
            results.append((name, "FAIL", str(e)))

    def page():
        status, ctype, body = curl(s, URL + "/")
        check(status == 200 and ctype.startswith("text/html") and '<script src="app.js">' in body,
              f"GET /: {status} {ctype}")
        status, ctype, body = curl(s, URL + "/app.js")
        check(status == 200 and "javascript" in ctype and "/api/pet" in body, f"GET /app.js: {status} {ctype}")

    def get_matches():
        pet, st = pet_matches_state(s)
        check(pet["full"] == 65 and pet["can"] == ["feed", "snack", "play", "clean", "sleep"], f"pet {pet}")
        return f"stage={st['stage']} full={st['full']} age={st['age']} last={st['last']}"

    def post_feed():
        status, _, body = post(s, '{"action":"feed"}')
        check(status == 202 and json.loads(body) == {"queued": "feed"}, f"POST feed: {status} {body}")
        lines = serial_lines(s)
        for text in ("Web: 202 feed", "Action: Feed", "Saved: change"):
            check(any(text in line for line in lines), f"the Stick never printed {text!r}: {lines}")
        pet, st = pet_matches_state(s)
        check(pet["full"] == st["full"] == 90, f"fullness after Feed: /api/pet {pet['full']}, [state] {st['full']}")
        return "full 65 -> 90 in /api/pet and [state]"

    def bad_requests():
        before = state(s)
        long_body = '{"action":"feed"' + " " * 48 + "}"
        with tempfile.NamedTemporaryFile("w", suffix=".json", delete=False) as f:
            f.write('{"action":"feed"' + " " * 100000 + "}")
            huge = f.name
        cases = [
            ("unknown action", lambda: post(s, '{"action":"dance"}'), 400),
            ("uppercase key", lambda: post(s, '{"action":"FEED"}'), 400),
            ("not JSON", lambda: post(s, "feed please"), 400),
            ("empty body", lambda: post(s, ""), 400),
            ("two actions", lambda: post(s, '{"action":"feed","action":"play"}'), 400),
            ("a form", lambda: post(s, "action=feed", ctype="application/x-www-form-urlencoded"), 400),
            ("multipart", lambda: curl(s, "-F", "action=feed", URL + "/api/action"), 400),
            ("65 bytes", lambda: post(s, long_body), 413),
            ("100 KB", lambda: post(s, "@" + huge), 413),
            ("GET /api/action", lambda: curl(s, URL + "/api/action"), 405),
            ("POST /api/pet", lambda: post(s, '{"action":"feed"}', path="/api/pet"), 405),
            ("DELETE /api/action", lambda: curl(s, "-X", "DELETE", URL + "/api/action"), 405),
            ("unknown path", lambda: curl(s, URL + "/nope"), 404),
        ]
        wrong = []
        for label, request, want in cases:
            status = request()[0]
            if status != want:
                wrong.append(f"{label}: {status}, want {want}")
        os.unlink(huge)
        lines = serial_lines(s)
        check(not wrong, "; ".join(wrong))
        check(not any(t in line for line in lines for t in ("Booted", "Wake:", "Action:")),
              f"a bad request restarted the Stick or acted: {lines}")
        after = state(s)
        same = {k: after[k] for k in FIELDS if k not in ("age", "last")}
        check(same == {k: before[k] for k in FIELDS if k not in ("age", "last")},
              f"the pet changed: {before} -> {after}")
        check(after["heap_min"] > HEAP_FLOOR, f"heap fell to {after['heap_min']}")
        return f"{len(cases)} bad requests, each refused, no restart, heap_min {after['heap_min']}"

    def burst():
        state(s)  # resets loop_ms, the longest loop gap, for the burst
        statuses = [curl(s, URL + "/api/pet")[0] for _ in range(BURST)]
        check(statuses == [200] * BURST, f"GET /api/pet x{BURST}: {statuses}")
        st = state(s)
        check(st["heap"] > HEAP_FLOOR and st["heap_min"] > HEAP_FLOOR, f"heap under 60 KB: {st}")
        check(st["sta"] >= 1, f"no station joined: {st}")
        return (f"{BURST} GETs, longest loop {st['loop_ms']} ms, heap {st['heap']} min {st['heap_min']},"
                f" stations {st['sta']}")

    def poll_timing():
        wake(s)  # the setup checks before this one can take the screen past 30 s idle
        press(s, "b", "Bar: show")  # two presses: the screen stays lit, and the pet bobs, for 30 s
        press(s, "p", "Bar: hide (pwr)")
        stop, statuses = threading.Event(), []

        def poller():
            while not stop.is_set():
                statuses.append(status_of(URL + "/api/pet"))
                time.sleep(POLL_S)

        thread = threading.Thread(target=poller)
        thread.start()
        try:
            state(s)  # the gaps below count from here
            s.wait(3)
            reads = [("polling", state(s))]
            for action in ("feed", "play"):
                s.pending.clear()
                posted = status_of("-X", "POST", "-H", "Content-Type: application/json",
                                   "--data-binary", f'{{"action":"{action}"}}', URL + "/api/action")
                s.wait(SCENE_S[action.title()] + 0.9)  # the scene ends, and the bob is back 500 ms later
                check(posted == 202, f"POST {action}: {posted}")
                check(any(f"Action: {action.title()}" in line for line in s.pending),
                      f"the Stick never did {action}: {s.pending}")
                reads.append((action, state(s)))
        finally:
            stop.set()
            thread.join()
        s.note("--", f"{len(statuses)} polls: " + ", ".join(
            f"{what} bob_ms={st['bob_ms']} loop_ms={st['loop_ms']} sound={st['sound']} sta={st['sta']}"
            for what, st in reads))
        check(statuses and all(code == 200 for code in statuses), f"polls answered {statuses}")
        for what, st in reads:
            check(BOB_MS[0] <= st["bob_ms"] < BOB_MS[1], f"the bob slowed ({what}): {st}")
            check(st["loop_ms"] < LOOP_MS, f"a loop stalled ({what}): {st}")
            check(st["sta"] >= 1, f"no station joined ({what}): {st}")
        return f"{len(statuses)} polls, " + ", ".join(f"{w} bob {st['bob_ms']} loop {st['loop_ms']}" for w, st in reads)

    def phone_keeps_awake():
        press(s, "u", "[hook] u")
        press(s, "f", "[hook] f")  # on battery, the Stick would sleep 10 s from now
        s.pending.clear()
        s.wait(13)
        check(not any(t in line for line in s.pending for t in ("Power: sleep", "Wi-Fi: off")),
              f"it slept with a phone joined: {s.pending}")
        st = is_state(s, power="off", usb=0, wifi="local")
        check(st["sta"] >= 1, f"no station joined: {st}")
        polled = status_of(URL + "/api/pet")
        check(polled == 200, f"GET /api/pet after 13 s idle on battery: {polled}")
        press(s, "b", "Power: awake")
        return f"13 s idle on battery with {st['sta']} station(s): power=off, no sleep, GET 200"

    def setup_form():
        status, _, body = curl(s, URL + "/")
        check('<form id="setup">' in body, "the page has no setup form")
        status, _, body = curl(s, URL + "/app.js")
        check("/api/setup" in body, "app.js never posts /api/setup")
        good = urllib.parse.urlencode(SETUP)
        cases = [
            ("no tz", urllib.parse.urlencode({k: v for k, v in SETUP.items() if k != "tz"}), 400, "tz missing"),
            ("a 33-byte Wi-Fi name", urllib.parse.urlencode({**SETUP, "ssid": "x" * 33}), 400, "ssid too long"),
            ("a 7-byte password", urllib.parse.urlencode({**SETUP, "pass": "seven77"}), 400, "pass too short"),
            ("not a time zone", urllib.parse.urlencode({**SETUP, "tz": "America/Los_Angeles"}), 400,
             "tz not a time zone"),
            ("257 bytes", good + "&" + "x" * (256 - len(good)), 413, "too long"),
        ]
        wrong = []
        for label, form, want, line in cases:
            got = post_form_body_unlogged(s, form)[0]
            lines = serial_lines(s)
            if got != want or not any(f"Setup: {want} {line}" in l for l in lines):
                wrong.append(f"{label}: {got}, want {want} and 'Setup: {want} {line}': {lines}")
            if any("Setup: saved" in l for l in lines):
                wrong.append(f"{label} was saved")
        status, _, body = curl(s, URL + "/api/setup")
        if status != 405:
            wrong.append(f"GET /api/setup: {status}")
        check(not wrong, "; ".join(wrong))
        status, _, body = post_form_body_unlogged(s, good)
        lines = serial_lines(s)
        check(status == 200 and json.loads(body) == {"saved": True}, f"POST a good setup: {status} {body}")
        check(any(f"Setup: saved {TEST_SSID}, tz {SETUP['tz']}" in l for l in lines), f"not saved: {lines}")
        return f"{len(cases)} bad forms refused and GET 405, then {TEST_SSID} saved"

    run("web-page", page)
    run("web-setup", setup_form)
    run("web-get-matches-state", get_matches)
    run("web-post-feed", post_feed)
    run("web-bad-requests", bad_requests)
    run("web-burst-heap", burst)
    run("web-poll-timing", poll_timing)
    run("web-phone-keeps-awake", phone_keeps_awake)


def sh(cmd, timeout=40):
    """The command's output. A timeout is an answer too, never an exception: its message would
    carry the command, and the join's command holds the password."""
    try:
        r = subprocess.run(cmd, capture_output=True, text=True, timeout=timeout)
    except subprocess.TimeoutExpired:
        return f"timed out after {timeout} s"
    return (r.stdout + r.stderr).strip()


def wifi_device():
    m = re.search(r"Hardware Port: Wi-Fi\nDevice: (\S+)", sh(["networksetup", "-listallhardwareports"]))
    if not m:
        raise Fail("no Wi-Fi device in networksetup -listallhardwareports")
    return m[1]


def gateway():
    m = re.search(r"gateway: (\S+)", sh(["route", "-n", "get", "default"]))
    return m[1] if m else None


def online():
    try:
        with urllib.request.urlopen(ONLINE_URL, timeout=4) as r:
            return b"Success" in r.read()
    except Exception:
        return False


def join(s, dev, name, password):
    """One join of the Stick's network, then wait for its DHCP address."""
    out = sh(["networksetup", "-setairportnetwork", dev, name, password]).replace(password, "********")
    s.note("--", f"networksetup -setairportnetwork {dev} {name} ******** -> {out or 'ok'}")
    for _ in range(30):  # waiting for the lease is not a network change
        addr = sh(["ipconfig", "getifaddr", dev])
        if addr.startswith("192.168.4."):
            s.note("--", f"joined {name}: this Mac is {addr}")
            return
        time.sleep(1)
    raise Fail(f"no 192.168.4.x address from {name} within 30 s: {out}")


def back_online(s, secs, before_gateway):
    """Wait up to `secs` for the internet through the gateway the Mac had before. Waiting changes
    no network. Returns (verdict, why), or None if it isn't back yet."""
    for second in range(secs):
        if online():
            gw = gateway()
            s.note("--", f"online again after {second} s, gateway {gw} (before: {before_gateway})")
            if gw != before_gateway:
                return "FAIL", f"online, but through gateway {gw}, not {before_gateway}: another network?"
            return "PASS", f"back on the same network (gateway {gw})"
        time.sleep(1)
    return None


def rejoin(s, dev, name, before_gateway):
    """Put the Mac back. The Stick's network is already gone. Forget it, and macOS returns to the
    network it knows. If it hasn't within 20 s, turn the Mac's Wi-Fi off and on, once."""
    out = sh(["networksetup", "-removepreferredwirelessnetwork", dev, name])
    s.note("--", f"networksetup -removepreferredwirelessnetwork {dev} {name} -> {out or 'ok'}")
    result = back_online(s, 20, before_gateway)
    if result:
        return result
    sh(["networksetup", "-setairportpower", dev, "off"])
    time.sleep(2)
    sh(["networksetup", "-setairportpower", dev, "on"])
    s.note("--", f"networksetup -setairportpower {dev} off, then on")
    result = back_online(s, 60, before_gateway)
    if result:
        return result
    s.note("!!", "THE MAC IS NOT BACK ONLINE. Rejoin your Wi-Fi network by hand.")
    return "FAIL", "the Mac is not back online after 80 s: rejoin its Wi-Fi network by hand"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port")
    ap.add_argument("--join", action="store_true", help="join the Stick's network for the checks, then rejoin")
    args = ap.parse_args()
    port = args.port or find_port()
    if not port:
        print("no Stick found", file=sys.stderr)
        return 2
    os.makedirs(".claude/verify-evidence", exist_ok=True)
    path = time.strftime(".claude/verify-evidence/web-check-%Y%m%d-%H%M%S.log")
    backup = path.replace(".log", "-nvs.bin")
    results = []
    with open(path, "a") as log:
        log.write(f"git {git_version()}\n")
        esptool(port, "read-flash", *NVS, backup)
        s = Session(port, log)
        s.note("--", f"nvs backup {backup}")
        start_lines = first_boot(s)
        start = state(s)
        s.note("--", f"start {start}")
        name, password = access_point(start_lines if start["wifi"] == "local" else set_wifi(s, "local"))
        press(s, "n", "Pet: new")
        hatch(s)
        press(s, "t", "[hook] t")
        st = is_state(s, full=65, age=HATCH + 60, wifi="local", ip=AP_IP)
        s.note("--", f"Wi-Fi on: {name}, heap {st['heap']} (min {st['heap_min']})")

        dev = before_gateway = None
        try:
            if args.join:
                dev, before_gateway = wifi_device(), gateway()
                s.note("--", f"Mac Wi-Fi {dev}, gateway {before_gateway} (macOS hides the network's name)")
                join(s, dev, name, password)
            elif curl(s, "-m", "3", URL + "/api/pet")[0] != 200:
                raise Fail(f"this Mac can't reach {URL}: join {name} (password in Settings), or use --join")
            checks(s, results)
        except Fail as e:
            results.append(("web", "NOT DONE", str(e)))
        finally:
            if dev:
                try:
                    press(s, "b")  # lights a dark screen, whose first press does nothing else
                    set_wifi(s, "off")  # the Stick's network goes away, so macOS can't stay on it
                except Fail as e:
                    s.note("!!", f"couldn't turn the Stick's Wi-Fi off: {e}")
                results.append(("mac-network", *rejoin(s, dev, name, before_gateway)))
        try:
            boot(s, new_pet=False)
            open_wifi_item(s)
            results.append(("online-fails-safely", "PASS", online_fails(s, TEST_SSID)))
            press(s, "p", "Close settings")
        except Fail as e:
            results.append(("online-fails-safely", "FAIL", str(e)))
        s.ser.close()
        try:
            results.append(("restore-pet", "PASS", restore_pet(port, log, backup, start_lines, start)))
        except Fail as e:
            results.append(("restore-pet", "FAIL", str(e)))
        log.flush()
        with open(path) as f:
            in_log = FAKE_PASS in f.read()
        on_serial = any(FAKE_PASS in line for line in RAW_LINES)  # unmasked: what the Stick printed
        results.append(("setup-password-not-on-serial", "FAIL" if in_log or on_serial else "PASS",
                        "the Stick printed the form's Wi-Fi password" if on_serial
                        else "the form's Wi-Fi password is in the transcript" if in_log
                        else f"not in {len(RAW_LINES)} raw serial lines or the transcript"))
        for name_, verdict, why in results:
            line = mask(f"== {verdict} {name_} {why}")
            print(line, flush=True)
            log.write(line + "\n")
    print(f"evidence: {path}")
    return 0 if all(v == "PASS" for _, v, _ in results) else 1


if __name__ == "__main__":
    sys.exit(main())

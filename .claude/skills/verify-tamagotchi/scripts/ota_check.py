#!/usr/bin/env python3
"""Check updates over the internet on the Stick (ARCHITECTURE.md section 16, Part C 12b).

  ~/.platformio/penv/bin/python .claude/skills/verify-tamagotchi/scripts/ota_check.py --final DIR
      [--port P] [--only timing,bad-sha256,...] [--timing-runs N]

The Stick downloads from an HTTPS server on this Mac instead of GitHub Pages. Every run makes a
throwaway CA, a server certificate for this Mac's address, and two throwaway signing keys in
.claude/ota-rig/ (git-ignored), and deletes them at the end. The test build is built with
-DTAMA_OTA_RIG, which points it at the rig with the rig's CA and key. The normal build can't be:
update_ota.cpp refuses TAMA_OTA_RIG without TAMA_TEST_HOOK.

  1. Copies the NVS (the pet, settings and the Wi-Fi setup) before anything is flashed.
  2. Builds the plain test build (pointed at Pages) and six rig images: 1.2.0 (the one flashed),
     1.3.0, 1.4.0 that crashes at boot, 1.5.0 that never brings MQTT up, 1.6.0 whose loop
     hangs, with the deadline shortened to 120 s in that image alone, and 1.7.0, another good one.
  3. With the plain build, times checks against Pages. With the rig's 1.2.0, runs the cases, with
     the Stick Online on the home Wi-Fi (the copy's own setup).
  4. Builds --final (a checkout of main) with `pio run -e m5stick-c` and writes it with esptool
     and no reset, then writes boot_app0.bin to otadata and compares it, writes the NVS copy back,
     reads it back, and compares sha1s, all before any boot. Then a reset must print
     "Update key: real", "Pet: loaded" and "MQTT: up". The copies and the keys are deleted.

Each case's evidence is in .claude/verify-evidence/ota-<timestamp>.log. Nothing here ever reaches
GitHub Pages, a release, or a tag. The Stick's id is masked in the log.
"""
import argparse, hashlib, http.server, ipaddress, os, pathlib, re, shutil, socket, ssl, subprocess, sys
import threading, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import drive  # noqa: E402
from drive import Session, find_port  # noqa: E402
from regress import NVS, Fail, esptool, git_version, parse_state, set_wifi, sha1, state, wake  # noqa: E402

_mask = drive.mask
STICK_ID = re.compile(r"(tama[-/])[0-9A-Za-z]{4,}")
drive.mask = lambda text: STICK_ID.sub(r"\1<id>", _mask(text))  # MQTT's client name holds the id

ROOT = pathlib.Path(__file__).resolve().parents[4]
RIG = ROOT / ".claude/ota-rig"
PIO = os.path.expanduser("~/.platformio/penv/bin/pio")
PORT = 8443
HEAP_FLOOR = 61440  # 60 KB: every heap_min must stay above it
BASE, GOOD, CRASH, NO_MQTT, HANG, ONLINE = "1.2.0", "1.3.0", "1.4.0", "1.5.0", "1.6.0", "1.7.0"
NUM = {BASE: 10200, GOOD: 10300, CRASH: 10400, NO_MQTT: 10500, HANG: 10600, ONLINE: 10700, "1.1.0": 10100}
DEADLINE_S = 600       # update_ota.cpp's, in every build but the hang image
HANG_DEADLINE_S = 120  # the hang image's, so the case takes 2 minutes and not 10
BOOT_S = 12        # a reset to Booted: kitty!, including the update's boot line
ONLINE_S = 40      # Booted to MQTT: up on the home Wi-Fi
DIM_S = 3          # the test hook's f dims the screen 3 s after the last press
INSTALL_S = 150    # U to the new image's restart: the restart, the join, and the download
STOLEN_AT = 400_000  # the power-cut case resets the Stick once this much has gone out
FAST_WAKE_S = 60   # the test hook's f makes a deep sleep's timer wake come after 60 s
JOIN_S = 25        # update_ota.cpp's JOIN_MS: the boot install's join, a retry included
WDT_S = 30         # the loop watchdog's timeout
SOAK_S = 600       # the normal run online that must see no reset
LOOKUP_S = 21      # the hook's L: the next DNS lookup takes this much more
HANDSHAKE_STALL_S = 2  # the rig's stall mode: it waits this long before the TLS handshake (5 s cap)
HEAD_STALL_S = 9   # and this long before the reply's head, under the 10 s STALL_MS
BOOT_APP0 = pathlib.Path(os.path.expanduser("~/.platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin"))
OTADATA = ("0xe000", "0x2000")


def run(cmd, **kw):
    r = subprocess.run(cmd, capture_output=True, text=True, **kw)
    if r.returncode:
        raise Fail(f"{cmd[0]} {' '.join(map(str, cmd[1:3]))} failed: {(r.stdout + r.stderr)[-600:]}")
    return r.stdout


def mac_address():
    """This Mac's address on the network the Stick joins: the source address toward the gateway."""
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.connect(("10.255.255.255", 1))
        return s.getsockname()[0]


def make_rig(ip):
    """A CA, a server certificate for `ip`, two signing keys, and ota_rig.h for the test build."""
    RIG.mkdir(parents=True, exist_ok=True)
    os.chmod(RIG, 0o700)
    k = lambda name: str(RIG / name)  # noqa: E731
    for key in ("ca.key", "server.key", "sign.key", "other.key"):
        run(["openssl", "ecparam", "-genkey", "-name", "prime256v1", "-noout", "-out", k(key)])
    run(["openssl", "req", "-x509", "-new", "-key", k("ca.key"), "-days", "2", "-subj", "/CN=tama ota rig CA",
         "-addext", "basicConstraints=critical,CA:TRUE", "-addext", "keyUsage=critical,keyCertSign",
         "-out", k("ca.pem")])
    run(["openssl", "req", "-new", "-key", k("server.key"), "-subj", f"/CN={ip}", "-out", k("server.csr")])
    (RIG / "ext.cnf").write_text(f"subjectAltName=IP:{ip}\nbasicConstraints=CA:FALSE\n"
                                 "extendedKeyUsage=serverAuth\n")
    run(["openssl", "x509", "-req", "-in", k("server.csr"), "-CA", k("ca.pem"), "-CAkey", k("ca.key"),
         "-CAcreateserial", "-days", "2", "-extfile", k("ext.cnf"), "-out", k("server.pem")])
    point = bytes.fromhex(run([sys.executable, ROOT / "tools/update-key-header.py", "point", k("sign.key")]).strip())
    ca = "".join(f'  "{line}\\n"\n' for line in (RIG / "ca.pem").read_text().splitlines())
    key = ", ".join(f"0x{b:02x}" for b in point)
    (RIG / "ota_rig.h").write_text(
        "#pragma once\n#include <stdint.h>\n// Made by ota_check.py for one run, then deleted.\n"
        f'#define RIG_HOST "{ip}"\n#define RIG_PORT {PORT}\n'
        f"static const char RIG_CA[] =\n{ca};\nstatic const uint8_t RIG_KEY[65] = {{{key}}};\n")


def build(version, *flags, rig=True):
    env = dict(os.environ, PLATFORMIO_SETTING_ENABLE_TELEMETRY="no", TAMA_FW_VERSION=version,
               PLATFORMIO_BUILD_FLAGS=" ".join((["-DTAMA_OTA_RIG", f"-I{RIG}"] if rig else []) + list(flags)))
    run([PIO, "run", "-e", "m5stick-c-test"], cwd=ROOT, env=env)
    return env


def upload(env, log):
    up = subprocess.run([PIO, "run", "-e", "m5stick-c-test", "-t", "upload", "-v"], cwd=ROOT, env=env,
                        capture_output=True, text=True)
    log.write("upload: " + " ".join(l for l in up.stdout.splitlines() if "write-flash" in l)[:600] + "\n")
    if up.returncode:
        raise Fail(f"upload failed: {up.stdout[-400:]}")


def image_of(version, *flags):
    build(version, *flags)
    out = RIG / f"tama-{NUM[version]}.bin"
    shutil.copy(ROOT / ".pio/build/m5stick-c-test/firmware.bin", out)
    return out.read_bytes()


def manifest(image, key, version):
    path = RIG / "image.bin"
    path.write_bytes(image)
    out = RIG / "manifest.json"
    run([sys.executable, ROOT / "tools/make-manifest.py", path, RIG / key, out, "--version", version], cwd=ROOT / "tools")
    return out.read_bytes()


class Rig:
    """What the HTTPS server serves now, and what it sent. Each case sets it before it starts."""

    def __init__(self):
        self.manifest = b""
        self.images = {}
        self.mode = "ok"   # ok, flip (one byte changed), truncate (closes halfway), slow (32 KB/s), stall
        self.sent = 0
        self.log = []
        self.stolen = threading.Event()


RIG_STATE = Rig()


class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.0"

    def log_message(self, *args):
        pass

    def do_GET(self):
        rig = RIG_STATE
        m = re.fullmatch(r"/fw/tama-(\d+)\.bin", self.path)
        body = rig.manifest if self.path == "/fw/manifest.json" else rig.images.get(int(m.group(1))) if m else None
        rig.log.append(f"GET {self.path} -> {'404' if body is None else len(body)} ({rig.mode})")
        if body is None:
            self.send_error(404)
            return
        if rig.mode == "stall":
            time.sleep(HEAD_STALL_S)
        if m and rig.mode == "flip":
            body = bytearray(body)
            body[len(body) // 2] ^= 0x01
            body = bytes(body)
        self.send_response(200)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        rig.sent = 0
        stop = len(body) // 2 if m and rig.mode == "truncate" else len(body)
        try:
            for at in range(0, stop, 4096):
                piece = body[at:min(at + 4096, stop)]
                self.wfile.write(piece)
                rig.sent += len(piece)
                if m and rig.mode == "slow":
                    time.sleep(4096 / 32768)
                    if rig.sent >= STOLEN_AT:
                        rig.stolen.set()
        except (BrokenPipeError, ConnectionResetError, ssl.SSLError) as e:
            rig.log.append(f"  closed by the Stick after {rig.sent} B: {type(e).__name__}")
            return
        rig.log.append(f"  sent {rig.sent} of {len(body)} B")


class Server(http.server.ThreadingHTTPServer):
    def get_request(self):
        """The accept runs the TLS handshake, so the stall mode holds the Stick's ClientHello here."""
        if RIG_STATE.mode == "stall":
            time.sleep(HANDSHAKE_STALL_S)
        return super().get_request()


def serve():
    httpd = Server(("0.0.0.0", PORT), Handler)
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain(RIG / "server.pem", RIG / "server.key")
    httpd.socket = ctx.wrap_socket(httpd.socket, server_side=True)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    return httpd


class Cases:
    def __init__(self, s, images, results):
        self.s, self.images, self.results = s, images, results
        self.pet = None
        self.where = (BASE, "app0")  # the firmware and slot a reset boots now

    def note(self, text):
        self.s.note("--", text)

    def lines_until(self, needle, timeout, fail_on=()):
        """The lines up to the first with `needle`, starting with any a send() already read."""
        got = []
        held, self.s.pending = self.s.pending, []

        def lines():
            yield from held
            yield from self.s.read_lines(time.time() + timeout)

        for line in lines():
            got.append(line)
            for bad in fail_on:
                if bad in line:
                    raise Fail(f"saw {line!r} while waiting for {needle!r}")
            if needle in line:
                self.s.pending.clear()
                return got
        raise Fail(f"never saw {needle!r} in {timeout} s")

    def boot(self, version, slot, reset=True):
        """A reset (or a reboot under way) up to MQTT: up, on `version` in `slot`, with the same pet."""
        if reset:
            self.s.pending.clear()
            self.s.reset()
        lines = self.lines_until("Booted: kitty!", BOOT_S + 20)
        text = "\n".join(lines)
        if f"Firmware: {version} ({NUM[version]})" not in text:
            raise Fail(f"expected firmware {version}: {[l for l in lines if 'Firmware' in l]}")
        if f"Update: slot {slot}" not in text:
            raise Fail(f"expected slot {slot}: {[l for l in lines if 'Update: slot' in l]}")
        if "Pet: loaded" not in text:
            raise Fail("the pet didn't load")
        lines += self.lines_until("MQTT: up", ONLINE_S)
        self.s.send("f")
        return lines

    def same_pet(self):
        """The user's pet, later: the same stage and form, and an age and mistakes that only grew
        (a neglected pet makes mistakes in real time while the cases run)."""
        st = state(self.s)
        pet = {k: int(st[k]) if k in ("age", "mistakes") else st[k] for k in ("stage", "form", "age", "mistakes")}
        was = self.pet
        if was and (pet["stage"], pet["form"]) != (was["stage"], was["form"]) or \
                was and (pet["age"] < was["age"] or pet["mistakes"] < was["mistakes"]):
            raise Fail(f"not the same pet: {was} -> {pet}")
        self.pet = pet
        return st

    def check(self, want, timeout=40):
        """The hook's K, then wait for the screen to dim, when the check runs."""
        self.s.pending.clear()
        self.s.send("K")
        return self.lines_until(want, timeout + DIM_S)

    def install(self, want, timeout=120, fail_on=(), hook="U"):
        self.s.send(hook)
        return self.lines_until(want, timeout, fail_on)

    def run(self, name, fn, fresh=True):
        """One case, from a fresh boot unless `fresh` is False. A check runs at most once a minute,
        and a reset starts that over."""
        RIG_STATE.log.clear()
        self.note(f"case {name}")
        try:
            if fresh:
                self.boot(*self.where)
            verdict = fn() or "ok"
            self.results.append((name, "PASS", verdict))
        except Exception as e:  # a bug in a case fails that case, and the run goes on to the restore
            verdict = f"{type(e).__name__}: {e}" if not isinstance(e, Fail) else str(e)
            self.results.append((name, "FAIL", verdict))
        for line in RIG_STATE.log:
            self.note(f"rig: {line}")
        self.note(f"{self.results[-1][1]} {name}: {verdict}")

    def serve(self, key, version, mode="ok", image=None):
        RIG_STATE.mode = mode
        # A version with no image of its own (1.1.0) is refused before any download
        RIG_STATE.manifest = manifest(image or self.images.get(version, self.images[GOOD]), key, version)

    # --- the cases -------------------------------------------------------------------------------

    @staticmethod
    def heap_of(line):
        m = re.search(r"heap_min (\d+) connecting(?:, (\d+) downloading)?, block (\d+)", line)
        if not m:
            raise Fail(f"no heap numbers in {line!r}")
        lows = [int(g) for g in m.groups()[:2] if g]
        if min(lows) <= HEAP_FLOOR:
            raise Fail(f"heap_min at or under the floor: {line}")
        return m

    def online_heap(self):
        st = self.same_pet()
        if st["heap_min"] <= HEAP_FLOOR:
            raise Fail(f"Online's heap_min {st['heap_min']} is at or under the floor")
        return f"fw={st['fw']} upd={st['upd']} heap={st['heap']} heap_min={st['heap_min']} block={st['heap_block']}"

    def pages_check(self):
        """The plain test build's K: the TLS handshake to Pages, then a 404 until 12c publishes."""
        lines = self.check("Update: checked", 40)
        self.heap_of(lines[-1])
        got = [l for l in lines if "Update: failed" in l or "Update: manifest" in l]
        self.lines_until("MQTT: up", ONLINE_S)
        return f"{lines[-1].split('Update: ')[1]}; {got[0].split('Update: ')[1] if got else ''}"

    def timing(self):
        """T restarts, then times the 1,371,328 B github.io download at boot, where an install runs."""
        self.s.pending.clear()
        self.s.send("T")
        lines = self.lines_until("Update: timing", 180)
        if not any("Firmware:" in l for l in lines):
            raise Fail("T didn't restart first")
        m = re.search(r"timing (\d+) of (\d+) B .* in (\d+) ms", lines[-1])
        if not m or m.group(1) != m.group(2):
            raise Fail(f"the download didn't finish: {lines[-1]}")
        self.heap_of(lines[-1])
        rest = self.lines_until("MQTT: up", ONLINE_S)
        if not any("Booted: kitty!" in l for l in rest):
            raise Fail("the timing didn't come before the canvas and Booted")
        self.s.send("f")
        return lines[-1].split("Update: ")[1]

    def refused_at_check(self, key, version, why):
        def case():
            self.serve(key, version)
            self.check(f"Update: failed, {why}", 40)
            st = self.same_pet()
            if st["upd"] != "fail":
                raise Fail(f"upd={st['upd']}")
            return f"refused: {why}; fw={st['fw']}"
        return case

    def refused_install(self, hook, why, version=GOOD, check=True):
        """An install refused before any restart: the hook's U or V, after a check that found `version`."""
        def case():
            if check:
                self.serve("sign.key", version)
                self.check(f"Update: available {NUM[version]}")
            self.s.send(hook)
            lines = self.lines_until(f"Update: failed, {why}", 10, fail_on=["after a restart", "Firmware:"])
            st = self.same_pet()
            sent = [l for l in lines if "MQTT: 202 install" in l]
            return f"{sent[0].split('MQTT: ')[1] if sent else ''} refused: {why}; upd={st['upd']}, no restart"
        return case

    def install_failing_at_boot(self, why, mode="ok", swap=None):
        """U restarts, and the install at boot fails: the old firmware boots on, from the old slot."""
        self.serve("sign.key", GOOD)
        self.check(f"Update: available {NUM[GOOD]}")
        if swap:
            self.serve(*swap)
        RIG_STATE.mode = mode
        lines = self.install(f"Update: failed, {why}", fail_on=["restarting"])
        if not any(f"installing {NUM[GOOD]} after a restart" in l for l in lines) or \
                not any("Firmware:" in l for l in lines):
            raise Fail("the install didn't restart first")
        rest = self.lines_until("MQTT: up", ONLINE_S)
        if not any("Booted: kitty!" in l for l in rest):
            raise Fail("the boot didn't go on after the failed install")
        dl = [l for l in lines if "downloaded" in l]
        if dl:
            self.heap_of(dl[0])
        return lines, dl

    def refused_at_install(self, why, mode="ok", swap=None):
        def case():
            _, dl = self.install_failing_at_boot(why, mode, swap)
            self.boot(*self.where)  # a reset after the refusal: the old firmware, from the old slot
            self.same_pet()
            return f"refused at boot: {why}{'; ' + dl[0].split('Update: ')[1] if dl else ''}; still {BASE} in app0"
        return case

    def bad_sha256_then_too_soon(self):
        """A flipped byte, then within the minute a second install of the version a new check found."""
        _, dl = self.install_failing_at_boot("sha256 mismatch", mode="flip")
        RIG_STATE.mode = "ok"
        self.s.send("f")
        self.check(f"Update: available {NUM[GOOD]}")
        self.s.send("U")
        self.lines_until("Update: failed, one install a minute", 10, fail_on=["after a restart", "Firmware:"])
        self.boot(*self.where)
        self.same_pet()
        return (f"refused at boot: sha256 mismatch; {dl[0].split('Update: ')[1] if dl else ''}; then a second U "
                f"inside the minute refused: one install a minute; still {BASE} in app0")

    def power_cut(self):
        self.serve("sign.key", GOOD, "ok")
        self.check(f"Update: available {NUM[GOOD]}")
        RIG_STATE.mode = "slow"
        RIG_STATE.stolen.clear()
        self.s.send("U")
        if not RIG_STATE.stolen.wait(90):
            raise Fail("the download never got far enough to cut")
        self.note(f"EN reset with {RIG_STATE.sent} B of {len(self.images[GOOD])} sent")
        self.s.pending.clear()
        self.s.reset()
        time.sleep(1)
        RIG_STATE.mode = "ok"
        lines = self.boot(BASE, "app0", reset=False)
        # Lines the Stick sent before the reset arrive first: judge the boot after the last reset
        last = max(i for i, l in enumerate(lines) if "rst:0x1 " in l)
        lines = lines[last:]
        if any("pending verify" in l for l in lines):
            raise Fail("the old firmware boots as pending verify")
        if any("Update: installing" in l for l in lines):
            raise Fail("the install ran again after the reset")
        self.same_pet()
        return f"cut at {RIG_STATE.sent} B; {BASE} in app0 booted, not pending, no second install"

    def install_ok(self, version):
        """U for `version`: the restart, the download at boot, and the restart into the new image."""
        self.serve("sign.key", version)
        self.check(f"Update: available {NUM[version]}")
        lines = self.install("restarting", INSTALL_S, fail_on=["Update: failed"])
        dl = next(l for l in lines if "downloaded" in l)
        self.heap_of(dl)
        return dl.split("Update: ")[1]

    def pending_boot(self, version, slot, deadline_s):
        lines = self.lines_until("Booted: kitty!", BOOT_S + 20)
        text = "\n".join(lines)
        if f"Firmware: {version} ({NUM[version]})" not in text or f"Update: slot {slot} pending verify" not in text:
            raise Fail(f"expected {version} pending in {slot}: {[l for l in lines if 'Firmware' in l or 'slot' in l]}")
        if f"back to the old firmware in {deadline_s} s unless MQTT comes up" not in text:
            raise Fail(f"no {deadline_s} s deadline line")
        return lines

    def good_install(self):
        dl = self.install_ok(GOOD)
        boot = self.pending_boot(GOOD, "app1", DEADLINE_S)
        before = self.lines_until("MQTT: up", ONLINE_S)
        if any("marked valid" in l for l in boot + before):
            raise Fail("marked valid before MQTT came up")
        t_up = time.time()
        after = self.lines_until(f"Update: {NUM[GOOD]} marked valid", 75)
        waited = time.time() - t_up
        if waited < 55:
            raise Fail(f"marked valid {waited:.0f} s after MQTT: up, not a minute")
        floor = self.lines_until(f"Update: floor {NUM[GOOD]}, not saved by a test build", 5)
        self.s.send("f")
        st = self.same_pet()
        if int(st["fw"]) != NUM[GOOD]:
            raise Fail(f"fw={st['fw']}")
        self.where = (GOOD, "app1, floor 10200")  # a test build never saves the floor
        self.boot(*self.where)  # valid: a reset stays on it
        return (f"{dl}; booted pending with a {DEADLINE_S} s deadline, marked valid {waited:.0f} s after MQTT: up, "
                f"floor {NUM[GOOD]} not saved, a reset stays on app1 with floor 10200")

    def rolled_back(self, version, to=(GOOD, "app1, floor 10200")):
        """The bootloader went back to `to` (1.3.0 in app1), which reports `version` didn't start."""
        lines = self.boot(*to, reset=False)
        back = [l for l in lines if "didn't start" in l]
        want = f"Update: {NUM[version]} didn't start, back on {NUM[to[0]]}"
        if not back or want not in back[0]:
            raise Fail(f"no rollback report: {back}")
        self.same_pet()
        return back[0].split("Update: ")[1]

    def rollback(self):
        dl = self.install_ok(CRASH)
        self.lines_until("Crash: test image", BOOT_S + 20)
        back = self.rolled_back(CRASH)
        return f"{dl}; 1.4.0 crashed before MQTT; the bootloader went back to 1.3.0 in app1: {back}"

    def retry(self):
        """After already-failed, the hook's R sends the install with "retry":true, as the page's Try
        again does: 1.4.0, which rolled back, installs again, crashes again, and rolls back again."""
        self.serve("sign.key", CRASH)
        self.check(f"Update: available {NUM[CRASH]}")
        lines = self.install("restarting", INSTALL_S, fail_on=["Update: failed"], hook="R")
        again = f"installing {NUM[CRASH]} after a restart, again after it didn't start"
        if not any(again in l for l in lines) or not any(f"MQTT: 202 install {NUM[CRASH]} retry" in l for l in lines):
            raise Fail(f"R didn't install the version that failed: {[l for l in lines if 'install' in l]}")
        self.lines_until("Crash: test image", BOOT_S + 20)
        back = self.rolled_back(CRASH)
        return f"R: {again}; it crashed and the bootloader went back again: {back}"

    def no_mqtt(self):
        """1.5.0 never brings MQTT up. It stays awake, a deep sleep's wake keeps it pending or not
        (the finding), and the 600 s deadline rolls it back."""
        dl = self.install_ok(NO_MQTT)
        self.pending_boot(NO_MQTT, "app0", DEADLINE_S)
        self.s.send("fu")
        quiet = list(self.s.read_lines(time.time() + 20))
        self.s.pending.clear()
        if not any("Power: off" in l for l in quiet) or any("Power: sleep" in l for l in quiet):
            raise Fail(f"pending, on battery and idle past the sleep time: {[l for l in quiet if 'Power' in l]}")
        if any("MQTT: up" in l for l in quiet):
            raise Fail("the no-MQTT image brought MQTT up")
        self.s.send("Z")
        self.lines_until("Power: sleep", 10)
        t_sleep = time.time()
        wake = self.lines_until("Booted: kitty!", FAST_WAKE_S + 40)
        t_wake = time.time()
        keep = [l for l in wake if "rst:" in l or "Firmware:" in l or "Update:" in l or "Wake:" in l]
        self.note("deep sleep wake: " + " | ".join(keep))
        text = "\n".join(wake)
        if "DEEPSLEEP_RESET" not in text:
            raise Fail("that wasn't a deep sleep's wake")
        still = f"Firmware: {NO_MQTT}" in text and "pending verify" in text
        if not still:
            return f"{dl}; a deep sleep's wake rolled it back: {keep}"
        lines = self.lines_until(f"Update: no MQTT in {DEADLINE_S} s", DEADLINE_S + 60, fail_on=["MQTT: up", "rst:"])
        took = time.time() - t_wake
        if not DEADLINE_S - 15 <= took <= DEADLINE_S + 15:
            raise Fail(f"the deadline came {took:.0f} s after the wake, not {DEADLINE_S}")
        back = self.rolled_back(NO_MQTT)
        return (f"{dl}; awake 20 s past the sleep time while pending, screen off, no sleep; the test hook's Z slept "
                f"it {t_wake - t_sleep:.0f} s, and the wake booted 1.5.0 still pending verify (rollback skipped); "
                f"no MQTT, so the deadline rolled it back {took:.0f} s after that wake: {back}")

    def hang(self):
        """1.6.0's loop hangs before MQTT, busy on its core. The loop watchdog resets it within 30 s,
        long before the deadline (120 s in this image), and the bootloader goes back."""
        dl = self.install_ok(HANG)
        self.pending_boot(HANG, "app0", HANG_DEADLINE_S)
        self.lines_until("Hang: test image", 5)
        t0 = time.time()
        lines = self.lines_until("rst:", WDT_S + 15, fail_on=["Firmware:", "no MQTT in"])
        took = time.time() - t0
        if not any("task_wdt" in l for l in lines):
            raise Fail(f"a reset, but not the task watchdog's: {lines[-6:]}")
        back = self.rolled_back(HANG)
        return f"{dl}; hung in loop; the loop watchdog reset it {took:.0f} s after the hang: {back}"


    def reset_by_watchdog(self, hang_line, timeout):
        """The hook's H hangs the loop. The loop watchdog's panic must restart it within `timeout`."""
        self.s.send("H")
        self.lines_until(hang_line, 5)
        t0 = time.time()
        lines = self.lines_until("rst:", timeout, fail_on=["Firmware:"])
        took = time.time() - t0
        why = [l for l in lines if "task_wdt" in l or "Guru" in l or "abort" in l.lower()]
        if not any("task_wdt" in l for l in lines):
            raise Fail(f"a reset, but not the task watchdog's: {lines[-6:]}")
        return took, why

    def join_retry_hang_online(self):
        """J: the boot install's first Wi-Fi join fails, the join retries inside its 25 s, and the
        install goes on. 1.7.0 then boots pending and brings MQTT up, and H hangs its loop inside the
        minute before it would mark itself valid: the watchdog resets it, and the bootloader goes back."""
        self.serve("sign.key", ONLINE)
        self.check(f"Update: available {NUM[ONLINE]}")
        lines = self.install("restarting", INSTALL_S, fail_on=["Update: failed"], hook="J")
        i0 = max(i for i, l in enumerate(lines) if f"Update: installing {NUM[ONLINE]}" in l and "after" not in l)
        boot = lines[i0:]
        refused = [l for l in boot if "can't join" in l]
        joined = [l for l in boot if "Wi-Fi: joined" in l]
        if not refused or not joined or not any("try 2" in l for l in boot):
            raise Fail(f"no failed join then a retry: {[l for l in boot if 'Wi-Fi' in l]}")
        dl = next(l for l in boot if "downloaded" in l)
        self.heap_of(dl)
        self.pending_boot(ONLINE, "app1", DEADLINE_S)
        self.lines_until("MQTT: up", ONLINE_S, fail_on=["marked valid"])
        took, why = self.reset_by_watchdog("Hang: test hook H", WDT_S + 15)
        back = self.rolled_back(ONLINE, to=(BASE, "app0"))
        return (f"first join refused ({refused[0].split('Wi-Fi: ')[1]}), then {joined[0].split('Wi-Fi: ')[1]}; "
                f"{dl.split('Update: ')[1]}; 1.7.0 pending, MQTT up, H before the mark: the watchdog reset it "
                f"{took:.0f} s after the hang ({' | '.join(why)[:160]}) -> {back}")

    def hang_valid(self):
        """H on a valid image: the watchdog restarts it, on the same firmware, with the pet loaded and
        caught up."""
        version, slot = self.where
        self.same_pet()
        took, why = self.reset_by_watchdog("Hang: test hook H", WDT_S + 15)
        lines = self.boot(version, slot, reset=False)
        caught = next(l for l in lines if "Pet: loaded" in l)
        if any("pending verify" in l for l in lines):
            raise Fail("a valid image came back pending")
        self.same_pet()
        return (f"on {version} {slot.split(',')[0]}: the watchdog reset it {took:.0f} s after H "
                f"({' | '.join(why)[:160]}); back on {version}, {caught}, MQTT up, same pet")

    def soak(self):
        """Ten minutes online with a check, the screen dimming and going off: no reset.
        Reports the longest loop gap and the lowest heap the [state] lines saw."""
        self.serve("sign.key", self.where[0] if self.where[0] in self.images else GOOD)
        t_end = time.time() + SOAK_S
        gaps, lows, checked = [], [], None
        self.s.pending.clear()
        self.s.send("K")
        next_q = time.time() + 30
        while time.time() < t_end:
            held, self.s.pending = self.s.pending, []  # the lines a send() read count too
            for line in held + list(self.s.read_lines(min(t_end, next_q))):
                if "rst:" in line or "Firmware:" in line or "task_wdt" in line or "Guru" in line:
                    raise Fail(f"a reset during the soak: {line!r}")
                if "Update: checked" in line:
                    checked = line.split("Update: ")[1]
                st = parse_state(line)
                if st:
                    gaps.append(int(st["loop_ms"]))
                    lows.append(int(st["heap_min"]))
            self.s.pending = []
            if time.time() >= next_q:
                self.s.send("?")
                next_q = time.time() + 30
        if not checked:
            raise Fail("the check never ran")
        if min(lows) <= HEAP_FLOOR:
            raise Fail(f"heap_min {min(lows)} at or under the floor")
        return (f"{SOAK_S} s online, no reset; check: {checked}; {len(gaps)} [state] lines, longest loop gap "
                f"{max(gaps)} ms, lowest heap_min {min(lows)}")

    def slow_check(self, version):
        """A check whose stages each wait near their timeout: L makes the lookup take 21 s more, and
        the rig waits 2 s before the handshake and 9 s before the reply's head. Their sum passes the
        watchdog's 30 s, but each is fed apart: no reset."""
        self.serve("sign.key", version)
        RIG_STATE.mode = "stall"
        start = len(drive.RAW_LINES)
        self.s.send("L")
        lines = self.check("Update: checked", LOOKUP_S + HANDSHAKE_STALL_S + HEAD_STALL_S + 20)
        RIG_STATE.mode = "ok"
        ms = int(re.search(r"checked in (\d+) ms", lines[-1]).group(1))
        if not any("Slow: test hook L" in l for l in lines):
            raise Fail("the hook's L didn't slow the lookup")
        if ms < WDT_S * 1000:
            raise Fail(f"the check took {ms} ms, under the watchdog's {WDT_S} s: it proves nothing")
        self.lines_until("MQTT: up", ONLINE_S)
        bad = [l for l in drive.RAW_LINES[start:] if "rst:" in l or "task_wdt" in l]
        if bad:
            raise Fail(f"a reset during the slow check: {bad[:3]}")
        got = [l.split("Update: ")[1] for l in lines if "Update: failed" in l or "Update: manifest" in l]
        return f"checked in {ms} ms, no reset; {got[0] if got else ''}"

    def slow_check_valid(self):
        return self.slow_check(GOOD)

    def slow_check_pending(self):
        """1.3.0 boots pending, MQTT comes up, and the slow check runs inside its minute. It must
        still mark itself valid, with no reset and no rollback."""
        dl = self.install_ok(GOOD)
        self.pending_boot(GOOD, "app1", DEADLINE_S)
        self.lines_until("MQTT: up", ONLINE_S, fail_on=["marked valid"])
        t_up = time.time()
        self.s.send("f")
        start = len(drive.RAW_LINES)
        verdict = self.slow_check(BASE)
        self.lines_until(f"Update: {NUM[GOOD]} marked valid", 90, fail_on=["rst:", "task_wdt"])
        waited = time.time() - t_up
        bad = [l for l in drive.RAW_LINES[start:] if "rst:" in l or "didn't start" in l]
        if bad:
            raise Fail(f"a reset or a rollback: {bad[:3]}")
        self.where = (GOOD, "app1, floor 10200")
        return f"{dl}; pending 1.3.0: {verdict}; marked valid {waited:.0f} s after MQTT: up"

    def blocking(self):
        """Settings' Wi-Fi to Local (the access point) and back to Online, then a reset, a deep sleep
        and its timer wake, all under the loop watchdog: no reset but those, and no watchdog line."""
        start = len(drive.RAW_LINES)
        wake(self.s)
        set_wifi(self.s, "local")
        self.s.wait(5)
        wake(self.s)
        set_wifi(self.s, "online")
        self.s.wait(5)
        state(self.s)
        seen = drive.RAW_LINES[start:]
        bad = [l for l in seen if "rst:" in l or "task_wdt" in l]
        if bad:
            raise Fail(f"a reset while Wi-Fi changed: {bad}")
        gaps = [parse_state(l)["loop_ms"] for l in seen if parse_state(l)]
        self.boot(*self.where)  # Online from boot: the rejoin after Local is not this case's
        self.s.send("f")
        self.s.send("Z")
        self.lines_until("Power: sleep", 10)
        woke = self.lines_until("Booted: kitty!", FAST_WAKE_S + 40)
        woke += self.lines_until("Check-in: ended", 15)
        resets = [l for l in woke if "rst:" in l]
        if len(resets) != 1 or "DEEPSLEEP_RESET" not in resets[0] or any("task_wdt" in l for l in woke):
            raise Fail(f"the wake: {resets} {[l for l in woke if 'task_wdt' in l]}")
        loaded = next(l for l in woke if "Pet: loaded" in l)
        checkin = next(l for l in woke if "Check-in: ended" in l)
        self.boot(*self.where)
        return (f"Local and back to Online in Settings: no reset, {len(gaps)} [state] lines, longest loop gap "
                f"{max(gaps)} ms; Z slept, the timer woke it ({resets[0][:40]}), {loaded}, {checkin}, no watchdog")


def read_back(port, region, path, tries=3):
    """A read without a reset. The stub sometimes misses the first sync, and a read changes nothing."""
    for i in range(tries):
        try:
            return esptool(port, "--before", "no-reset", "read-flash", *region, path)
        except Fail:
            if i == tries - 1:
                raise
            time.sleep(1)


def restore(port, final, backup, log, results):
    """main's normal build, otadata back to app0, then the NVS copy, all before any boot."""
    fenv = dict(os.environ, PLATFORMIO_SETTING_ENABLE_TELEMETRY="no")
    b = subprocess.run([PIO, "run", "-e", "m5stick-c"], cwd=final, env=fenv, capture_output=True, text=True)
    log.write(f"final build of {final}: exit {b.returncode}\n")
    out = pathlib.Path(final) / ".pio/build/m5stick-c"
    # The default baud throughout: the flasher stub stays at the baud it ran at, and every later step
    # connects to it without a reset.
    esptool(port, "--chip", "esp32", "--before", "default-reset", "write-flash", "-z",
            "--flash-mode", "dio", "--flash-freq", "80m", "--flash-size", "4MB", "0x1000", str(out / "bootloader.bin"),
            "0x8000", str(out / "partitions.bin"), OTADATA[0], str(BOOT_APP0), "0x10000", str(out / "firmware.bin"))
    otadata = backup.replace("-nvs.bin", "-otadata.bin")
    read_back(port, OTADATA, otadata)
    ota_same = pathlib.Path(otadata).read_bytes() == BOOT_APP0.read_bytes()
    os.remove(otadata)
    log.write(f"otadata equals boot_app0.bin: {ota_same}\n")
    readback = backup.replace("-nvs.bin", "-nvs-readback.bin")
    wrote = esptool(port, "--before", "no-reset", "write-flash", NVS[0], backup)
    read_back(port, NVS, readback)
    same = sha1(backup) == sha1(readback)
    log.write(f"nvs sha1: copy {sha1(backup)}, read back {sha1(readback)}, verified write "
              f"{'Hash of data verified' in wrote}\n")
    s = Session(port, log)
    s.reset()
    lines = []
    try:
        for line in s.read_lines(time.time() + BOOT_S + ONLINE_S):
            lines.append(line)
            if "MQTT: up" in line:
                break
    finally:
        s.ser.close()
    real = any("Update key: real" in l for l in lines)
    loaded = any("Pet: loaded" in l for l in lines)
    mqtt = any("MQTT: up" in l for l in lines)
    ok = same and ota_same and real and loaded and mqtt and b.returncode == 0
    results.append(("restore", "PASS" if ok else "FAIL",
                    f"main normal build, otadata = boot_app0 {ota_same}, nvs sha1 {'match' if same else 'MISMATCH'} "
                    f"{sha1(backup)[:12]}, Update key: real {real}, Pet: loaded {loaded}, MQTT: up {mqtt}"))
    if same:
        os.remove(backup)
        os.remove(readback)
        log.write("nvs copies deleted\n")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port")
    ap.add_argument("--final", required=True, help="a checkout of main, whose normal build goes back on at the end")
    ap.add_argument("--only", default="", help="comma-separated case names; the default runs every case")
    ap.add_argument("--timing-runs", type=int, default=5)
    args = ap.parse_args()
    only = set(filter(None, args.only.split(",")))
    port = args.port or find_port()
    if not port:
        print("no Stick found", file=sys.stderr)
        return 2
    if shutil.which("caffeinate"):
        subprocess.Popen(["caffeinate", "-i", "-s", "-w", str(os.getpid())])
    evidence = ROOT / ".claude/verify-evidence"
    evidence.mkdir(parents=True, exist_ok=True)
    stamp = time.strftime("%Y%m%d-%H%M%S")
    log_path = evidence / f"ota-{stamp}.log"
    backup = str(evidence / f"ota-{stamp}-nvs.bin")
    results = []
    with open(log_path, "a") as log:
        log.write(f"git {git_version()}\n")
        esptool(port, "read-flash", *NVS, backup)  # before anything is flashed, at the default baud
        log.write(f"nvs backup sha1 {sha1(backup)}\n")
        try:
            ip = mac_address()
            ipaddress.ip_address(ip)
            make_rig(ip)
            images = {GOOD: image_of(GOOD), CRASH: image_of(CRASH, "-DTAMA_OTA_CRASH"),
                      NO_MQTT: image_of(NO_MQTT, "-DTAMA_OTA_NO_MQTT"),
                      HANG: image_of(HANG, "-DTAMA_OTA_HANG", f"-DTAMA_OTA_DEADLINE_S={HANG_DEADLINE_S}"),
                      ONLINE: image_of(ONLINE)}
            RIG_STATE.images = {NUM[v]: b for v, b in images.items()}
            log.write("images: " + ", ".join(f"{v} {len(b)} B" for v, b in images.items()) + "\n")
            want = lambda name: not only or name in only  # noqa: E731

            if want("pages-check"):  # the plain test build, pointed at Pages
                upload(build(BASE, rig=False), log)
                s = Session(port, log)
                c = Cases(s, images, results)
                for i in range(1, 4):
                    c.run(f"pages-check-{i}", c.pages_check)
                s.ser.close()

            upload(build(BASE), log)
            httpd = serve()
            s = Session(port, log)
            c = Cases(s, images, results)
            plan = [("online-heap", c.online_heap)]
            plan += [(f"timing-{i}", c.timing) for i in range(1, args.timing_runs + 1)]
            plan += [
                ("bad-signature", c.refused_at_check("other.key", GOOD, "bad signature")),
                ("older", c.refused_at_check("sign.key", "1.1.0", "not newer")),
                ("not-checked", c.refused_install("V", "not the version checked", check=False)),
                ("not-the-checked-version", c.refused_install("V", "not the version checked")),
                ("bad-sha256-then-too-soon", c.bad_sha256_then_too_soon),
                ("truncated", c.refused_at_install("size mismatch", mode="truncate")),
                ("bad-signature-at-install", c.refused_at_install("bad signature", swap=("other.key", GOOD))),
                ("power-cut", c.power_cut),
                ("join-retry-hang-online", c.join_retry_hang_online),
                ("good-install", c.good_install),
                ("hang-valid", c.hang_valid),
                ("soak", c.soak),
                ("blocking", c.blocking),
                ("slow-check", c.slow_check_valid),
                ("slow-check-pending", c.slow_check_pending),
                ("same-version", c.refused_at_check("sign.key", GOOD, "not newer")),
                ("rollback", c.rollback),
                ("already-failed", c.refused_install("U", "already failed", version=CRASH)),
                ("retry", c.retry),
                ("no-mqtt", c.no_mqtt),
                ("hang", c.hang),
            ]
            c.boot(BASE, "app0")
            for name, fn in plan:
                if want(name):
                    c.run(name, fn, fresh=name != "online-heap")
            s.ser.close()
            httpd.shutdown()
        except Fail as e:
            results.append(("setup", "FAIL", str(e)))
            log.write(f"FAIL setup: {e}\n")
        finally:
            shutil.rmtree(RIG, ignore_errors=True)
            log.write(f"rig keys and certificates deleted: {not RIG.exists()}\n")
            restore(port, args.final, backup, log, results)
        for name, verdict, why in results:
            line = f"{verdict} {name}: {why}"
            print(line)
            log.write(line + "\n")
    print(f"log: {log_path}")
    return 0 if all(v == "PASS" for _, v, _ in results) else 1


if __name__ == "__main__":
    sys.exit(main())

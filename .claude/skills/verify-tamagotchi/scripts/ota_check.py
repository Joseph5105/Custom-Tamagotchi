#!/usr/bin/env python3
"""Check updates over the internet on the Stick (ARCHITECTURE.md section 16, Part C 12b).

  ~/.platformio/penv/bin/python .claude/skills/verify-tamagotchi/scripts/ota_check.py --final DIR
      [--port P] [--only timing,bad-sig,...]

The Stick downloads from an HTTPS server on this Mac instead of GitHub Pages. Every run makes a
throwaway CA, a server certificate for this Mac's address, and two throwaway signing keys in
.claude/ota-rig/ (git-ignored), and deletes them at the end. The test build is built with
-DTAMA_OTA_RIG, which points it at the rig with the rig's CA and key. The normal build can't be:
update_ota.cpp refuses TAMA_OTA_RIG without TAMA_TEST_HOOK.

  1. Copies the NVS (the pet, settings and the Wi-Fi setup) before anything is flashed.
  2. Builds three test images: 1.2.0 (the one flashed), 1.3.0, and 1.4.0 that crashes at boot.
  3. Runs the cases, with the Stick Online on the home Wi-Fi (the copy's own setup).
  4. Flashes the normal build of --final (a checkout, built with `pio run -e m5stick-c`), which also
     resets otadata to the first slot, writes the NVS copy back, reads it back, and compares sha1s
     before any boot. Then a reset must print "Pet: loaded" and "MQTT: up". The copies and the
     keys are deleted.

Each case's evidence is in .claude/verify-evidence/ota-<timestamp>.log. Nothing here ever reaches
GitHub Pages, a release, or a tag.
"""
import argparse, hashlib, http.server, ipaddress, os, pathlib, re, shutil, socket, ssl, subprocess, sys
import threading, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from drive import RAW_LINES, Session, find_port  # noqa: E402
from regress import NVS, Fail, esptool, git_version, parse_state, sha1, state  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[4]
RIG = ROOT / ".claude/ota-rig"
PIO = os.path.expanduser("~/.platformio/penv/bin/pio")
PORT = 8443
HEAP_FLOOR = 60 * 1024
BASE, GOOD, CRASH = "1.2.0", "1.3.0", "1.4.0"
NUM = {BASE: 10200, GOOD: 10300, CRASH: 10400, "1.1.0": 10100}
BOOT_S = 12        # a reset to Booted: kitty!, including the update's boot line
ONLINE_S = 40      # Booted to MQTT: up on the home Wi-Fi
DIM_S = 3          # the test hook's f dims the screen 3 s after the last press
STOLEN_AT = 400_000  # the power-cut case resets the Stick once this much has gone out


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


def build(version, *flags):
    env = dict(os.environ, PLATFORMIO_SETTING_ENABLE_TELEMETRY="no", TAMA_FW_VERSION=version,
               PLATFORMIO_BUILD_FLAGS=" ".join(["-DTAMA_OTA_RIG", f"-I{RIG}", *flags]))
    run([PIO, "run", "-e", "m5stick-c-test"], cwd=ROOT, env=env)
    return env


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
        self.mode = "ok"   # ok, flip (one byte changed), truncate (closes halfway), slow (32 KB/s)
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


def serve():
    httpd = http.server.ThreadingHTTPServer(("0.0.0.0", PORT), Handler)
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

    def install(self, want, timeout=120, fail_on=()):
        self.s.send("U")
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

    def online_heap(self):
        st = self.same_pet()
        if st["heap_min"] <= HEAP_FLOOR:
            raise Fail(f"Online's heap_min {st['heap_min']} is at or under the floor")
        return f"fw={st['fw']} upd={st['upd']} heap={st['heap']} heap_min={st['heap_min']} block={st['heap_block']}"

    def timing(self):
        self.s.pending.clear()
        self.s.send("T")
        lines = self.lines_until("Update: timing", 180)
        m = re.search(r"timing (\d+) of (\d+) B .* in (\d+) ms, heap_min (\d+) connecting, (\d+) downloading", lines[-1])
        if not m or m.group(1) != m.group(2):
            raise Fail(f"the download didn't finish: {lines[-1]}")
        if min(int(m.group(4)), int(m.group(5))) <= HEAP_FLOOR:
            raise Fail(f"heap_min is at or under the floor: {lines[-1]}")
        self.lines_until("MQTT: up", ONLINE_S)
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

    def refused_at_install(self, why, mode="ok", swap=None):
        def case():
            self.serve("sign.key", GOOD)
            self.check(f"Update: available {NUM[GOOD]}")
            if swap:
                self.serve(*swap)
            RIG_STATE.mode = mode
            lines = self.install(f"Update: failed, {why}", fail_on=["restarting"])
            self.lines_until("MQTT: up", ONLINE_S)
            self.boot(*self.where)  # a reset after the refusal: the old firmware, from the old slot
            self.same_pet()
            dl = [l for l in lines if "downloaded" in l]
            return f"refused: {why}{'; ' + dl[0].split('Update: ')[1] if dl else ''}; still {BASE} in app0"
        return case

    def power_cut(self):
        self.serve("sign.key", GOOD, "ok")
        self.check(f"Update: available {NUM[GOOD]}")
        RIG_STATE.mode = "slow"
        RIG_STATE.stolen.clear()
        self.s.send("U")
        if not RIG_STATE.stolen.wait(90):
            raise Fail("the download never got far enough to cut")
        self.note(f"EN reset with {RIG_STATE.sent} B of {len(self.images[GOOD])} sent")
        self.s.reset()
        time.sleep(1)
        RIG_STATE.mode = "ok"
        lines = self.boot(BASE, "app0", reset=False)
        if any("pending verify" in l for l in lines):
            raise Fail("the old firmware boots as pending verify")
        self.same_pet()
        return f"cut at {RIG_STATE.sent} B; {BASE} in app0 booted, not pending"

    def good_install(self):
        self.serve("sign.key", GOOD)
        self.check(f"Update: available {NUM[GOOD]}")
        lines = self.install("restarting", fail_on=["Update: failed"])
        dl = next(l for l in lines if "downloaded" in l).split("Update: ")[1]
        m = re.search(r"in (\d+) ms, heap_min (\d+) connecting, (\d+) downloading", dl)
        if min(int(m.group(2)), int(m.group(3))) <= HEAP_FLOOR:
            raise Fail(f"heap_min is at or under the floor: {dl}")
        boot = self.boot(GOOD, "app1 pending verify", reset=False)
        text = "\n".join(boot + self.lines_until(f"Update: floor {NUM[GOOD]}", 100))
        if f"Update: {NUM[GOOD]} marked valid" not in text:
            raise Fail("the new firmware never marked itself valid")
        st = self.same_pet()
        if int(st["fw"]) != NUM[GOOD]:
            raise Fail(f"fw={st['fw']}")
        self.where = (GOOD, "app1, floor 10300")
        self.boot(*self.where)  # valid: a reset stays on it
        return f"{dl}; booted pending, marked valid after MQTT: up, floor {NUM[GOOD]}, a reset stays on app1"

    def rollback(self):
        self.serve("sign.key", CRASH)
        self.check(f"Update: available {NUM[CRASH]}")
        self.install("restarting", fail_on=["Update: failed"])
        self.lines_until("Crash: test image", BOOT_S + 20)
        lines = self.boot(GOOD, "app1, floor 10300", reset=False)
        back = [l for l in lines if "didn't start" in l]
        if not back or f"Update: {NUM[CRASH]} didn't start, back on {NUM[GOOD]}" not in back[0]:
            raise Fail(f"no rollback report: {back}")
        self.same_pet()
        return f"1.4.0 crashed before it was healthy; the bootloader went back to 1.3.0 in app1: {back[0]}"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port")
    ap.add_argument("--final", required=True, help="a checkout whose normal build goes back on at the end")
    args = ap.parse_args()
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
    readback = backup.replace("-nvs.bin", "-nvs-readback.bin")
    results = []
    with open(log_path, "a") as log:
        log.write(f"git {git_version()}\n")
        esptool(port, "read-flash", *NVS, backup)  # before anything is flashed
        log.write(f"nvs backup {backup} sha1 {sha1(backup)}\n")
        try:
            ip = mac_address()
            ipaddress.ip_address(ip)
            make_rig(ip)
            images = {GOOD: image_of(GOOD), CRASH: image_of(CRASH, "-DTAMA_OTA_CRASH")}
            env = build(BASE)
            images[BASE] = (ROOT / ".pio/build/m5stick-c-test/firmware.bin").read_bytes()
            RIG_STATE.images = {NUM[v]: b for v, b in images.items()}
            log.write("images: " + ", ".join(f"{v} {len(b)} B" for v, b in images.items()) + "\n")
            up = subprocess.run([PIO, "run", "-e", "m5stick-c-test", "-t", "upload", "-v"], cwd=ROOT, env=env,
                                capture_output=True, text=True)
            log.write("upload: " + " ".join(l for l in up.stdout.splitlines() if "write-flash" in l or "write_flash" in l)[:600] + "\n")
            if up.returncode:
                raise Fail(f"upload failed: {up.stdout[-400:]}")
            httpd = serve()
            s = Session(port, log)
            c = Cases(s, images, results)
            c.boot(BASE, "app0")
            c.run("online-heap", c.online_heap, fresh=False)
            c.run("timing", c.timing)
            c.run("bad-signature", c.refused_at_check("other.key", GOOD, "bad signature"))
            c.run("older", c.refused_at_check("sign.key", "1.1.0", "not newer"))
            c.run("bad-sha256", c.refused_at_install("sha256 mismatch", mode="flip"))
            c.run("truncated", c.refused_at_install("size mismatch", mode="truncate"))
            c.run("bad-signature-at-install", c.refused_at_install("bad signature", swap=("other.key", GOOD)))
            c.run("power-cut", c.power_cut)
            c.run("good-install", c.good_install)
            c.run("same-version", c.refused_at_check("sign.key", GOOD, "not newer"))
            c.run("rollback", c.rollback)
            s.ser.close()
            httpd.shutdown()
        except Fail as e:
            results.append(("setup", "FAIL", str(e)))
            log.write(f"FAIL setup: {e}\n")
        finally:
            shutil.rmtree(RIG, ignore_errors=True)
            log.write(f"rig keys and certificates deleted: {not RIG.exists()}\n")
            # The normal build, which resets otadata to app0, then the NVS copy, before any boot
            fenv = dict(os.environ, PLATFORMIO_SETTING_ENABLE_TELEMETRY="no", ALLOW_TEST_KEY="1")
            fl = subprocess.run([PIO, "run", "-e", "m5stick-c", "-t", "upload", "--upload-port", port],
                                cwd=args.final, env=fenv, capture_output=True, text=True)
            log.write(f"final flash of {args.final}: exit {fl.returncode}\n")
            out = esptool(port, "--before", "default-reset", "write-flash", NVS[0], backup)
            esptool(port, "--before", "no-reset", "read-flash", *NVS, readback)
            same = sha1(backup) == sha1(readback)
            log.write(f"nvs sha1: copy {sha1(backup)}, read back {sha1(readback)}, verified write "
                      f"{'Hash of data verified' in out}\n")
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
            loaded = any("Pet: loaded" in l for l in lines)
            mqtt = any("MQTT: up" in l for l in lines)
            results.append(("restore", "PASS" if same and loaded and mqtt and fl.returncode == 0 else "FAIL",
                            f"nvs sha1 {'match' if same else 'MISMATCH'} {sha1(backup)[:12]}, Pet: loaded {loaded}, "
                            f"MQTT: up {mqtt}"))
            if same:
                os.remove(backup)
                os.remove(readback)
                log.write("nvs copies deleted\n")
        for name, verdict, why in results:
            line = f"{verdict} {name}: {why}"
            print(line)
            log.write(line + "\n")
    print(f"log: {log_path}")
    return 0 if all(v == "PASS" for _, v, _ in results) else 1


if __name__ == "__main__":
    sys.exit(main())

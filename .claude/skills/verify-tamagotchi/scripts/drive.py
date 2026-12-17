#!/usr/bin/env python3
"""Drive the Tamagotchi test firmware over serial and record a transcript.

Usage:
  ~/.platformio/penv/bin/python drive.py [--port P] [--reset [--hold S]] [--log FILE] [--timeout S] STEP...

Steps, run in order:
  send:<chars>   send each char as one button event (a, A, b, p, ?, t, n), 0.4 s apart
  expect:<text>  wait until a received line contains <text>; fail after --timeout
  wait:<secs>    just listen
  shot:<path>    send the hook's s, check the canvas dump, and save it as a PNG (tools/shot.py)

Exit codes: 0 every expect matched, 1 an expect timed out or a shot was bad, 2 no port or port busy.
"""
import argparse, glob, os, re, sys, time

import serial

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../../tools"))
import shot as shotlib  # noqa: E402

PORT_GLOBS = ["/dev/cu.usbserial-*", "/dev/cu.wchusbserial*", "/dev/cu.usbmodem*"]
SECRET = re.compile(r"(pass )[^\s'\"]+")
# Every line any Session in this process received, before mask(). Held in memory, never written, so
# a leak check can grep what the Stick really printed: the transcript's masking would hide a leak.
RAW_LINES = []


def mask(text):
    """The test build prints the Wi-Fi password as `pass <password>`. Keep it out of transcripts."""
    return SECRET.sub(r"\1********", text)


def find_port():
    for pattern in PORT_GLOBS:
        hits = sorted(glob.glob(pattern))
        if hits:
            return hits[0]
    return None


class Session:
    def __init__(self, port, log):
        self.log = log
        self.buf = b""
        self.pending = []  # lines received but not yet checked by an expect
        self.ser = serial.Serial()
        self.ser.port = port
        self.ser.baudrate = 115200
        self.ser.timeout = 0.05
        self.ser.dtr = False  # opening must not reset the ESP32
        self.ser.rts = False
        self.ser.open()
        self.t0 = time.time()
        self.mute_received = False

    def note(self, kind, text):
        line = f"{time.time() - self.t0:7.2f} {kind} {mask(text)}"
        if not (self.mute_received and kind == "<<"):
            print(line, flush=True)
        self.log.write(line + "\n")
        self.log.flush()

    def reset(self, hold=0.1):
        """Pull EN low for `hold` seconds, then let the Stick boot. The CPU stops and loses
        millis(), but the RTC keeps counting, like a Stick that was off."""
        self.note("--", "reset (EN pulse)" if hold <= 0.1 else f"reset (EN held low {hold:g} s)")
        self.ser.rts = True
        time.sleep(hold)
        self.ser.rts = False

    def read_lines(self, until):
        """Yield each received line until the `until` time."""
        while time.time() < until:
            self.buf += self.ser.read(256)
            while b"\n" in self.buf:
                raw, self.buf = self.buf.split(b"\n", 1)
                text = raw.decode("utf-8", "replace").rstrip("\r")
                RAW_LINES.append(text)
                self.note("<<", text)
                self.pending.append(text)
                yield text

    def wait(self, secs):
        for _ in self.read_lines(time.time() + secs):
            pass

    def expect(self, needle, timeout):
        self.note("--", f"expect {needle!r}")
        for i, text in enumerate(self.pending):
            if needle in text:
                del self.pending[: i + 1]
                return True
        self.pending.clear()
        for text in self.read_lines(time.time() + timeout):
            if needle in text:
                self.pending.clear()
                return True
        self.note("!!", f"timed out after {timeout}s waiting for {needle!r}")
        return False

    def shot(self, path, timeout=10):
        """Send the hook's s, read the canvas dump, and save it as a PNG. Returns the Shot and the
        seconds from the s to `[shot end]`, or None if no good dump came."""
        self.pending.clear()
        self.note(">>", "s")
        start = time.time()
        self.ser.write(b"s")
        lines, secs = [], None
        for text in self.read_lines(start + timeout):
            lines.append(text)
            self.mute_received = self.mute_received or "[shot begin]" in text
            if "[shot end]" in text:
                secs = time.time() - start
                break
        self.mute_received = False
        self.pending.clear()
        if secs is None:
            self.note("!!", f"timed out after {timeout}s waiting for '[shot end]'")
            return None
        try:
            shots = shotlib.decode(lines)
        except shotlib.ShotError as e:
            self.note("!!", f"bad shot: {e}")
            return None
        if not shots:
            self.note("!!", "no '[shot begin]' before '[shot end]'")
            return None
        got = shots[-1]
        shotlib.save(got, path)
        at = "" if got.scene_ms is None else f" at={got.scene_ms}"
        self.note("--", f"shot {path}: {got.w}x{got.h} scene={got.scene} t={got.t}{at}, crc ok,"
                        f" {len(lines)} lines in {secs:.2f} s")
        return got, secs

    def send(self, chars):
        for c in chars:
            self.note(">>", c)
            self.ser.write(c.encode())
            self.wait(0.4)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", help="serial port (default: first /dev/cu.usbserial-*)")
    ap.add_argument("--reset", action="store_true", help="reset the Stick first and wait for 'Booted: kitty!'")
    ap.add_argument("--hold", type=float, default=0.1, help="with --reset, seconds to hold it in reset (default 0.1)")
    ap.add_argument("--log", help="also write the transcript to this file")
    ap.add_argument("--timeout", type=float, default=3.0, help="seconds per expect (default 3)")
    ap.add_argument("steps", nargs="*")
    args = ap.parse_args()

    port = args.port or find_port()
    if not port:
        print("no Stick found: plug it in with a data cable and turn it on (ls /dev/cu.*)", file=sys.stderr)
        return 2

    log = open(args.log, "a") if args.log else open("/dev/null", "w")
    try:
        s = Session(port, log)
    except serial.SerialException as e:
        hint = ("a sandbox is blocking the serial device: run outside it" if "not permitted" in str(e)
                else "close 'pio device monitor' or any other serial monitor first")
        print(f"cannot open {port}: {e}\n{hint}", file=sys.stderr)
        return 2

    s.note("--", f"port {port}")
    if args.reset:
        s.reset(args.hold)
        if not s.expect("Booted: kitty!", 8):
            return 1
        s.wait(0.5)

    for step in args.steps:
        kind, _, arg = step.partition(":")
        if kind == "send":
            s.send(arg)
        elif kind == "expect":
            if not s.expect(arg, args.timeout):
                return 1
        elif kind == "wait":
            s.wait(float(arg))
        elif kind == "shot":
            if not s.shot(arg):
                return 1
        else:
            print(f"unknown step {step!r}", file=sys.stderr)
            return 2
    s.note("--", "all steps passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Check the MQTT side of Online (ARCHITECTURE.md section 14) against the real broker.

Usage (outside the sandbox, from the repo root, with the venv from SKILL.md):
  .claude/mqtt-venv/bin/python .claude/skills/verify-tamagotchi/scripts/online_check.py
  .claude/mqtt-venv/bin/python .claude/skills/verify-tamagotchi/scripts/online_check.py --stick [--port P]

It reads BROKER_HOST, STICK_USER, STICK_PASS, PHONE_USER and PHONE_PASS from .claude/online.env
(git-ignored). It never prints them: the transcript shows <host>, <id> and ******** in their place.

Without --stick, this Mac plays both sides on throwaway topics tama/test-<random>/..., then clears
them:
  - embedded-root: TLS on 8883 verifies with only the roots built into the firmware
    (include/broker_ca.h), the chain ends at DigiCert Global Root G2, and it fails with only
    ISRG Root X1, the second root, kept for a CA change
  - stick-login-tls: the stick login connects over MQTT on TLS, 8883, trusting only that root
  - phone-login-wss: the phone login connects over MQTT on secure WebSocket, 8084, path /mqtt
  - wrong-password-refused: a wrong password gets no session
  - retained-state: a new subscriber gets the last state at once, flagged retained
  - queued-action: a QoS 1 action sent while the stick's persistent session is away arrives when
    it connects again with the same client id
  - last-will: a stick that drops without a DISCONNECT gets its Will, "0" on online, retained
  - silent-will: a stick with the firmware's connect options that goes silent, its socket left
    open as a reset or a flat battery leaves it, gets its Will within 2 keepalives
  - rule-<login>-<pub|sub>-<topic> (11c): the broker's topic rules (ARCHITECTURE.md section 15), one
    line per row of RULES, read from MQTT 5's PUBACK and SUBACK reason codes on the same throwaway
    topics, so no message needs a reader and none reaches the real Stick. PASS when the broker
    allows or denies as the rules say. NOT SET when it allows what the rules deny: the operator
    hasn't set them in the EMQX console yet. That doesn't fail the run, but it exits 3, not 0, and
    the last line counts them. FAIL when it denies what a login needs. INCONCLUSIVE (exit 1) when
    the broker neither answers in 5 s nor drops the link, so silence never counts as a denial.
    Real Stick ids that `tama/+/online` brings in are logged as <stick>. With HER_USER and HER_PASS in the env file, the
    `her` login (M14) gets phone's probes too

With --stick, the Stick runs the test build, Online, joined to the home Wi-Fi with the broker saved.
The script copies the NVS, starts a new pet, and checks the firmware itself on tama/<id>/...:
  - stick-state: the retained state carries the same pet as [state], plus "at"
  - stick-online: online reads 1
  - stick-action: a published {"action":"feed"} prints MQTT: 202 feed and Action: Feed, and a new
    state follows with the fuller pet
  - stick-malformed: {"action":"dance"} prints MQTT: 400 and changes nothing
  - stick-heap-and-stall: heap_min above 60 KB while connected; the connect's loop stall at most 3 s
  - stick-checkin: on battery (u, f) the Stick sleeps, an action goes out, and the timer wake
    applies it and sleeps again within 8 s of Wake: timer
  - stick-last-will: with the Stick held in reset, online reads 0 within WILL_S
Then it writes the NVS copy back, checks its sha1, and deletes the copies (regress.py's restore).

Transcript: .claude/verify-evidence/online-check-<timestamp>.log. Exit 0 = every check passed.
"""
import argparse, json, os, re, ssl, subprocess, sys, tempfile, threading, time, uuid

import paho.mqtt.client as mqtt

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

ENV = ".claude/online.env"
CA_HEADER = "include/broker_ca.h"
TLS_PORT, WSS_PORT, WSS_PATH = 8883, 8084, "/mqtt"
HEAP_FLOOR = 60 * 1024
STALL_MS = 3000
CHECKIN_S = 8
# EMQX checks a client's keepalive every half keepalive and drops it at the first check after 1.5
# keepalives of silence. So a silent client's Will comes 1.5 to 2 keepalives after its last packet:
# 90 to 120 s at the firmware's 60 s, measured. The slack covers the packets still in flight.
WILL_SLACK_S = 3
FIRMWARE_KEEPALIVE_S = int(re.search(r"KEEPALIVE_S = (\d+);", open("src/net.cpp").read())[1])


def will_bar(keepalive):
    return 2 * keepalive + WILL_SLACK_S


WILL_S = will_bar(FIRMWARE_KEEPALIVE_S)
PET_FIELDS = ("stage", "form", "full", "happy", "hyg", "energy", "poops", "asleep", "sick", "age",
              "mistakes", "last")


class Fail(Exception):
    pass


def check(ok, why):
    if not ok:
        raise Fail(why)


# A real Stick id in a topic, such as one `tama/+/online` brings in. Throwaway ids (test-...) stay.
STICK_TOPIC = re.compile(r"(tama[-/])(?!test-)[a-z0-9]{8}\b")


class Log:
    """Prints and logs each line with every secret replaced."""

    def __init__(self, path, env):
        self.f = open(path, "a")
        host = env["BROKER_HOST"]
        self.secrets = [(host, "<host>"), (host.split(".")[0], "<id>")]
        self.secrets += [(env[k], "********") for k in ("STICK_PASS", "PHONE_PASS", "HER_PASS") if env.get(k)]
        self.t0 = time.time()

    def hide(self, text):
        for secret, shown in self.secrets:
            text = text.replace(secret, shown)
        return STICK_TOPIC.sub(r"\1<stick>", text)

    def note(self, kind, text):
        line = self.hide(f"{time.time() - self.t0:7.2f} {kind} {text}")
        print(line, flush=True)
        self.f.write(line + "\n")
        self.f.flush()


def read_env(path):
    env = {}
    with open(path) as f:
        for line in f:
            key, eq, value = line.strip().partition("=")
            if eq and not key.startswith("#"):
                env[key.strip()] = value.strip().strip('"').strip("'")
    missing = [k for k in ("BROKER_HOST", "STICK_USER", "STICK_PASS", "PHONE_USER", "PHONE_PASS") if not env.get(k)]
    if missing:
        sys.exit(f"{path} lacks {', '.join(missing)}")
    return env


def firmware_root(tmp):
    """The PEM the firmware embeds, cut out of include/broker_ca.h, as a file."""
    with open(CA_HEADER) as f:
        lines = re.findall(r'^\s*"([^"]*)\\n"', f.read(), re.M)
    pem = "\n".join(lines) + "\n"
    check(pem.startswith("-----BEGIN CERTIFICATE-----"), f"no PEM in {CA_HEADER}")
    path = os.path.join(tmp, "firmware-root.pem")
    with open(path, "w") as f:
        f.write(pem)
    return path


def macos_root(tmp, name):
    pem = subprocess.run(["security", "find-certificate", "-c", name, "-p",
                          "/System/Library/Keychains/SystemRootCertificates.keychain"],
                         capture_output=True, text=True).stdout
    check(pem.startswith("-----BEGIN CERTIFICATE-----"), f"{name} is not in this Mac's system roots")
    path = os.path.join(tmp, name.replace(" ", "-") + ".pem")
    with open(path, "w") as f:
        f.write(pem)
    return path


def handshake(host, cafile):
    """A TLS handshake to the broker trusting only `cafile`. Returns the chain's common names, leaf
    first."""
    import socket
    ctx = ssl.create_default_context(cafile=cafile)
    with socket.create_connection((host, TLS_PORT), timeout=10) as sock:
        with ctx.wrap_socket(sock, server_hostname=host) as tls:
            return [common_name(c if isinstance(c, bytes) else c.public_bytes(ssl.Encoding.DER))
                    for c in tls.get_verified_chain()]


def common_name(der):
    out = subprocess.run(["openssl", "x509", "-inform", "DER", "-noout", "-subject", "-nameopt", "multiline"],
                         input=der, capture_output=True).stdout.decode()
    m = re.search(r"commonName\s*=\s*(.+)", out)
    return m[1].strip() if m else out.strip()


class Client:
    """A paho client that records what it receives and waits on it."""

    def __init__(self, log, env, who, cid, transport="tcp", clean=True, cafile=None, keepalive=30, will=None,
                 v5=False):
        self.log, self.env, self.cid = log, env, cid
        if v5:
            self.c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=cid, transport=transport,
                                 protocol=mqtt.MQTTv5)
        else:
            self.c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=cid, transport=transport,
                                 protocol=mqtt.MQTTv311, clean_session=clean)
        logins = {w: (env[f"{w.upper()}_USER"], env[f"{w.upper()}_PASS"]) for w in ("stick", "phone", "her")
                  if env.get(f"{w.upper()}_USER")}
        user, password = logins.get(who, (env["STICK_USER"], who))
        self.c.username_pw_set(user, password)
        self.c.tls_set(ca_certs=cafile, cert_reqs=ssl.CERT_REQUIRED)
        if transport == "websockets":
            self.c.ws_set_options(path=WSS_PATH)
        if will:
            self.c.will_set(will, "0", qos=1, retain=True)
        self.port = WSS_PORT if transport == "websockets" else TLS_PORT
        self.keepalive = keepalive
        self.rc = None
        self.got = []
        self.acks = {}  # mid -> MQTT 5 reason code of the PUBACK or the SUBACK's first topic
        self.lock = threading.Condition()
        self.c.on_connect = self._on_connect
        self.c.on_message = self._on_message
        self.c.on_publish = self._on_ack
        self.c.on_subscribe = lambda c, u, mid, codes, props: self._on_ack(c, u, mid, codes[0], props)
        self.c.on_disconnect = self._on_disconnect

    def _on_connect(self, c, userdata, flags, rc, props=None):
        with self.lock:
            self.rc = str(rc)
            self.lock.notify_all()

    def _on_ack(self, c, userdata, mid, code, props=None):
        with self.lock:
            self.acks[mid] = code
            self.lock.notify_all()

    def _on_disconnect(self, c, userdata, flags, rc, props=None):
        with self.lock:
            self.rc = f"dropped {rc}"
            self.lock.notify_all()

    def ack(self, mid, timeout=5):
        """The reason code that answered `mid`, or None if the broker never did (or dropped us)."""
        with self.lock:
            self.lock.wait_for(lambda: mid in self.acks or self.rc != "Success", timeout)
            return self.acks.get(mid)

    def _on_message(self, c, userdata, msg):
        with self.lock:
            self.got.append((msg.topic, msg.payload.decode("utf-8", "replace"), msg.retain, time.time(), msg.qos))
            self.lock.notify_all()
        self.log.note("<m", f"{self.cid} {msg.topic} retain={int(msg.retain)} {msg.payload[:200]!r}")

    def up(self, timeout=10):
        try:
            self.c.connect(self.env["BROKER_HOST"], self.port, self.keepalive)
        except Exception as e:
            self.rc = f"error {type(e).__name__}"
            return self.rc
        self.c.loop_start()
        with self.lock:
            self.lock.wait_for(lambda: self.rc is not None, timeout)
        self.log.note("--", f"{self.cid} connect on {self.port}: {self.rc}")
        return self.rc

    def wait_for(self, pred, timeout):
        with self.lock:
            self.lock.wait_for(lambda: any(pred(m) for m in self.got), timeout)
            return next((m for m in self.got if pred(m)), None)

    def pub(self, topic, payload, qos=1, retain=False):
        self.log.note(">m", f"{self.cid} {topic} qos={qos} retain={int(retain)} {payload!r}")
        self.c.publish(topic, payload, qos=qos, retain=retain).wait_for_publish(5)

    def sub(self, topic, qos=1):
        self.c.subscribe(topic, qos=qos)
        time.sleep(0.8)

    def down(self):
        try:
            self.c.disconnect()
        finally:
            self.c.loop_stop()

    def silence(self):
        """Send and read nothing more, the socket left open, as a Stick held in reset does."""
        self.c.loop_stop()

    def drop(self):
        """Close the socket with no DISCONNECT, as a Stick that loses power does."""
        self.c.loop_stop()
        self.c.socket().close()


# The broker's topic rules (ARCHITECTURE.md section 15), as probes: (login, pub or sub, topic under
# tama/<id>/, or a full topic when it holds a "/" or is "#", and whether the login may). EMQX itself
# refuses a bare "#" subscription, so that row passes before the operator's rules exist and proves the
# probe reads a denial.
RULES = [
    ("phone", "sub", "#", False),
    ("stick", "pub", "state", True), ("stick", "pub", "online", True),
    ("stick", "sub", "action", True), ("stick", "sub", "msg", True),
    ("stick", "pub", "action", False), ("stick", "pub", "msg", False),
    ("stick", "sub", "state", False), ("stick", "pub", "other/topic", False),
    ("phone", "pub", "action", True), ("phone", "pub", "msg", True),
    ("phone", "sub", "state", True), ("phone", "sub", "tama/+/online", True),
    ("phone", "pub", "state", False), ("phone", "pub", "online", False),
    ("phone", "sub", "action", False), ("phone", "sub", "msg", False),
    ("phone", "pub", "other/topic", False),
]
NOT_AUTHORIZED = 0x87


def rule_checks(log, env, results, base, root):
    """One result per probe. A login's probes share one MQTT 5 session, opened again if the broker
    drops it for a denied publish (EMQX's deny_action can be disconnect)."""
    logins = ["stick", "phone"] + (["her"] if env.get("HER_USER") and env.get("HER_PASS") else [])
    not_set = 0
    for who in logins:
        c = None
        for login, verb, topic, may in RULES:
            if login != ("phone" if who == "her" else who):
                continue
            name = f"rule-{who}-{verb}-{topic.split('/')[-1] if '/' in topic else topic}"
            full = topic if "/" in topic or topic == "#" else f"{base}/{topic}"
            if c is None or c.rc != "Success":
                c = Client(log, env, who, f"{who}-{base.split('-')[-1]}-rules", v5=True,
                           **({"cafile": root} if who == "stick" else {"transport": "websockets"}))
                if c.up() != "Success":
                    results.append((name, "FAIL", f"{who} can't log in: {c.rc}"))
                    c.down()
                    c = None
                    continue
            if verb == "pub":
                log.note(">m", f"{c.cid} {full} qos=1 probe")
                mid = c.c.publish(full, b"rule-probe", qos=1).mid
            else:
                mid = c.c.subscribe(full, qos=1)[1]
            code = c.ack(mid)
            allowed = code is not None and not code.is_failure
            shown = "dropped" if code is None else f"{code} (0x{code.value:02x})"
            log.note("--", f"{who} {verb} {full}: {shown}")
            if code is None and c.rc == "Success":
                results.append((name, "INCONCLUSIVE", "no answer in 5 s and the link is still up"))
            elif allowed == may:
                results.append((name, "PASS", f"{'allowed' if may else 'denied'}: {shown}"))
            elif may:
                results.append((name, "FAIL", f"denied, but {who} needs it: {shown}"))
            else:
                not_set += 1
                results.append((name, "NOT SET", f"allowed: the broker rules aren't set yet ({shown})"))
        if c:
            c.down()
    if not_set:
        log.note("--", f"rules: not set yet, {not_set} denials missing. Set them in the EMQX console, "
                       "ARCHITECTURE.md section 15")
    return not_set


def broker_checks(log, env, results):
    host = env["BROKER_HOST"]
    tag = uuid.uuid4().hex[:8]
    base = f"tama/test-{tag}"

    def run(name, fn):
        try:
            results.append((name, "PASS", fn() or ""))
        except Fail as e:
            results.append((name, "FAIL", str(e)))
        except Exception as e:  # a library error is a failed check, with its type and message
            results.append((name, "FAIL", f"{type(e).__name__}: {e}"))

    with tempfile.TemporaryDirectory() as tmp:
        root = firmware_root(tmp)

        def embedded_root():
            names = handshake(host, root)
            log.note("--", f"chain: {' <- '.join(names)}")
            check("DigiCert Global Root G2" in names[-1], f"the chain ends at {names[-1]}")
            try:
                handshake(host, macos_root(tmp, "ISRG Root X1"))
                raise Fail("the broker also verified with only ISRG Root X1")
            except ssl.SSLCertVerificationError as e:
                log.note("--", f"with only ISRG Root X1: {e.verify_message}")
            return " <- ".join(names) + "; ISRG Root X1 alone fails"

        def stick_login():
            c = Client(log, env, "stick", f"stick-{tag}-login", cafile=root)
            rc = c.up()
            c.down()
            check(rc == "Success", f"stick on {TLS_PORT}: {rc}")
            return f"MQTT over TLS on {TLS_PORT}, only the firmware's root trusted"

        def phone_login():
            c = Client(log, env, "phone", f"phone-{tag}-login", transport="websockets")
            rc = c.up()
            c.down()
            check(rc == "Success", f"phone on {WSS_PORT}: {rc}")
            return f"MQTT over WSS on {WSS_PORT}{WSS_PATH}"

        def wrong_password():
            c = Client(log, env, "wrong-" + uuid.uuid4().hex[:6], f"bad-{tag}", cafile=root)
            rc = c.up(timeout=8)
            c.down()
            check(rc != "Success", "a wrong password connected")
            return f"refused: {rc}"

        def retained_state():
            s = Client(log, env, "stick", f"stick-{tag}-r", cafile=root)
            check(s.up() == "Success", "stick login")
            s.pub(f"{base}/state", '{"full":42,"at":1}', qos=1, retain=True)
            s.down()
            p = Client(log, env, "phone", f"phone-{tag}-r", transport="websockets")
            check(p.up() == "Success", "phone login")
            p.sub(f"{base}/state")
            m = p.wait_for(lambda m: m[0] == f"{base}/state", 5)
            p.down()
            check(m and m[2] and json.loads(m[1])["full"] == 42, f"no retained state: {p.got}")
            return "a new subscriber got the last state, retained"

        def queued_action():
            cid = f"stick-{tag}-q"
            s = Client(log, env, "stick", cid, clean=False, cafile=root)
            check(s.up() == "Success", "stick login")
            s.sub(f"{base}/action")
            s.down()  # the Stick sleeps
            p = Client(log, env, "phone", f"phone-{tag}-q", transport="websockets")
            check(p.up() == "Success", "phone login")
            p.pub(f"{base}/action", '{"action":"feed"}', qos=1)
            p.down()
            time.sleep(1)
            s2 = Client(log, env, "stick", cid, clean=False, cafile=root)
            check(s2.up() == "Success", "stick login again")
            m = s2.wait_for(lambda m: m[0] == f"{base}/action", 6)
            s2.down()
            gone = Client(log, env, "stick", cid, clean=True, cafile=root)  # ends the persistent session
            gone.up()
            gone.down()
            check(m and m[1] == '{"action":"feed"}', f"the queued action never arrived: {s2.got}")
            return "QoS 1 action sent while the session was away arrived on reconnect"

        def last_will():
            p = Client(log, env, "phone", f"phone-{tag}-w", transport="websockets")
            check(p.up() == "Success", "phone login")
            p.sub(f"{base}/online")
            s = Client(log, env, "stick", f"stick-{tag}-w", cafile=root, keepalive=5, will=f"{base}/online")
            check(s.up() == "Success", "stick login")
            s.pub(f"{base}/online", "1", qos=1, retain=True)
            check(p.wait_for(lambda m: m[0] == f"{base}/online" and m[1] == "1", 5), "online never read 1")
            dropped = time.time()
            s.drop()
            m = p.wait_for(lambda m: m[0] == f"{base}/online" and m[1] == "0", 20)
            p.down()
            check(m, f"no Last Will within 20 s of the drop: {p.got}")
            return f"online read 0 {m[3] - dropped:.1f} s after a drop, keepalive 5 s"

        def silent_will():
            keepalive = 10
            p = Client(log, env, "phone", f"phone-{tag}-sw", transport="websockets")
            check(p.up() == "Success", "phone login")
            p.sub(f"{base}/online")
            s = Client(log, env, "stick", f"stick-{tag}-sw", clean=False, cafile=root, keepalive=keepalive,
                       will=f"{base}/online")
            check(s.up() == "Success", "stick login")
            s.pub(f"{base}/online", "1", qos=1, retain=True)
            check(p.wait_for(lambda m: m[0] == f"{base}/online" and m[1] == "1", 5), "online never read 1")
            silent = time.time()
            s.silence()
            bar = will_bar(keepalive)
            m = p.wait_for(lambda m: m[0] == f"{base}/online" and m[1] == "0" and m[3] > silent, 3 * keepalive)
            s.drop()
            p.down()
            end = Client(log, env, "stick", f"stick-{tag}-sw", cafile=root)  # a clean session ends the kept one
            if end.up() == "Success":
                end.down()
            check(m, f"no Last Will within {3 * keepalive} s of going silent: {p.got}")
            took = m[3] - silent
            check(took <= bar, f"online read 0 {took:.1f} s after going silent, keepalive {keepalive} s (bar {bar:.0f})")
            return f"online read 0 {took:.1f} s after going silent, keepalive {keepalive} s (bar {bar:.0f})"

        run("embedded-root", embedded_root)
        run("stick-login-tls", stick_login)
        run("phone-login-wss", phone_login)
        run("wrong-password-refused", wrong_password)
        run("retained-state", retained_state)
        run("queued-action", queued_action)
        run("last-will", last_will)
        run("silent-will", silent_will)
        rule_checks(log, env, results, base, root)

        c = Client(log, env, "stick", f"stick-{tag}-clean", cafile=root)  # leave no retained message
        if c.up() == "Success":
            for t in ("state", "online"):
                c.pub(f"{base}/{t}", b"", qos=1, retain=True)
            c.down()


def stick_checks(log, env, results, port):
    from drive import Session, find_port, mask
    from regress import (NVS, Fail as RegressFail, boot, esptool, first_boot, hatch, lines_until,
                         need, parse_state, press, restore_pet, state)
    port = port or find_port()
    check(port, "no Stick found")
    backup = log.f.name.replace(".log", "-nvs.bin")
    esptool(port, "read-flash", *NVS, backup)
    s = Session(port, log.f)
    s.note = lambda kind, text: log.note(kind, mask(text))
    start_lines = first_boot(s)
    start = state(s)
    log.note("--", f"nvs backup {backup}; start wifi={start['wifi']} mqtt={start.get('mqtt')}")
    p = None

    def run(name, fn):
        try:
            results.append((name, "PASS", fn() or ""))
        except (Fail, RegressFail) as e:
            results.append((name, "FAIL", str(e)))

    try:
        check(start["wifi"] == "online", "the Stick isn't Online: run setup with the home Wi-Fi and the broker, then set Net to Online")
        boot(s, new_pet=False)
        up = lines_until(s, "MQTT: up as tama-", 40)[-1]
        m = re.search(r"MQTT: up as tama-([a-z0-9]{8}) in (\d+) ms, heap (\d+)", up)
        check(m, f"no id in {up!r}")
        dev, connect_ms = m[1], int(m[2])
        topics = {t: f"tama/{dev}/{t}" for t in ("state", "action", "online")}
        after_connect = state(s)
        press(s, "n", "Pet: new")
        hatch(s)
        p = Client(log, env, "phone", f"phone-check-{uuid.uuid4().hex[:6]}", transport="websockets")
        check(p.up() == "Success", "phone login")
        for t in ("state", "online"):
            p.sub(topics[t])

        def latest(topic, since=0.0):
            return next((m for m in reversed(p.got) if m[0] == topic and m[3] >= since), None)

        def stick_state():
            st = state(s)
            m = p.wait_for(lambda m: m[0] == topics["state"] and json.loads(m[1]).get("age") == st["age"], 70)
            check(m, f"no state with age {st['age']}: {p.got[-3:]}")
            js = json.loads(m[1])
            got = {k: int(js[k]) if isinstance(js[k], bool) else js[k] for k in PET_FIELDS}
            check(got == {k: st[k] for k in PET_FIELDS}, f"state {got} differs from [state] {st}")
            check(abs(js["at"] - st["epoch"]) <= 120, f"at {js['at']} vs epoch {st['epoch']}")
            return f"stage={js['stage']} full={js['full']} age={js['age']} at={js['at']}"

        def stick_online():
            m = latest(topics["online"])
            check(m and m[1] == "1", f"online reads {m}")
            return "1"

        def stick_action():
            before = state(s)
            s.pending.clear()
            sent = time.time()
            p.pub(topics["action"], '{"action":"feed"}', qos=1)
            lines = lines_until(s, "Action: Feed", 5)
            took = time.time() - sent
            check(any("MQTT: 202 feed" in l for l in lines), f"no MQTT: 202 feed: {lines}")
            m = p.wait_for(lambda m: m[0] == topics["state"] and m[3] > sent and json.loads(m[1])["full"] > before["full"], 5)
            check(m, f"no new state after the feed: {p.got[-3:]}")
            return f"publish to Action: Feed in {took:.2f} s; full {before['full']} -> {json.loads(m[1])['full']}"

        def stick_malformed():
            before = state(s)
            s.pending.clear()
            p.pub(topics["action"], '{"action":"dance"}', qos=1)
            lines = lines_until(s, "MQTT: 400 -", 5)
            check(not any("Action:" in l for l in lines), f"it acted: {lines}")
            after = state(s)
            check(all(after[k] == before[k] for k in PET_FIELDS if k not in ("age", "last")), f"{before} -> {after}")
            return "MQTT: 400 -, the pet unchanged"

        def heap_and_stall():
            st = state(s)
            check(st["mqtt"] == "up", f"mqtt={st['mqtt']}")
            check(st["heap_min"] > HEAP_FLOOR, f"heap_min {st['heap_min']}")
            check(after_connect["loop_ms"] <= STALL_MS, f"the connect held a loop {after_connect['loop_ms']} ms")
            return (f"connect {connect_ms} ms, longest loop around it {after_connect['loop_ms']} ms (bar {STALL_MS}),"
                    f" heap {st['heap']} min {st['heap_min']} (bar {HEAP_FLOOR})")

        def checkin():
            press(s, "u", "[hook] u")
            press(s, "f", "[hook] f")
            need(s, "Power: sleep, wake on A or in 60 s", 14)
            time.sleep(3)
            p.pub(topics["action"], '{"action":"feed"}', qos=1)
            lines_until(s, "Wake: timer", 75)
            woke = time.time()
            lines = lines_until(s, "Power: sleep, wake on A or in 60 s", 12)
            awake = time.time() - woke
            ended = next((l for l in lines if "Check-in: ended" in l), "")
            check(any("MQTT: 202 feed" in l for l in lines), f"the queued feed never came: {lines}")
            check(any("Action: Feed" in l for l in lines), f"not applied: {lines}")
            check("mqtt=up" in ended, f"check-in: {ended!r}")
            check(awake <= CHECKIN_S, f"awake {awake:.1f} s from Wake: timer to Power: sleep")
            boot(s, new_pet=False)
            return f"awake {awake:.1f} s (bar {CHECKIN_S}); {ended.split('Check-in: ')[1]}"

        def last_will():
            lines_until(s, "MQTT: up as", 40)
            check(p.wait_for(lambda m: m[0] == topics["online"] and m[1] == "1", 10), "online never read 1")
            held = time.time()
            s.reset(hold=WILL_S + 5)
            m = p.wait_for(lambda m: m[0] == topics["online"] and m[1] == "0" and m[3] > held, 1)
            check(m, f"online never read 0 in {WILL_S} s with the Stick held in reset")
            took = m[3] - held
            check(took <= WILL_S, f"online read 0 after {took:.0f} s")
            lines_until(s, "Booted: kitty!", 10)
            return f"online read 0 {took:.0f} s after the reset began (bar {WILL_S})"

        run("stick-state", stick_state)
        run("stick-online", stick_online)
        run("stick-action", stick_action)
        run("stick-malformed", stick_malformed)
        run("stick-heap-and-stall", heap_and_stall)
        run("stick-checkin", checkin)
        run("stick-last-will", last_will)
    except (Fail, RegressFail) as e:
        results.append(("stick", "NOT DONE", str(e)))
    finally:
        if p:
            p.down()
        s.ser.close()
        try:
            results.append(("restore-pet", "PASS", restore_pet(port, log.f, backup, start_lines, start)))
        except (Fail, RegressFail) as e:
            results.append(("restore-pet", "FAIL", str(e)))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--env", default=ENV)
    ap.add_argument("--stick", action="store_true", help="check the Stick itself, Online and joined")
    ap.add_argument("--port")
    args = ap.parse_args()
    env = read_env(args.env)
    os.makedirs(".claude/verify-evidence", exist_ok=True)
    path = time.strftime(".claude/verify-evidence/online-check-%Y%m%d-%H%M%S.log")
    log = Log(path, env)
    git = subprocess.run(["git", "rev-parse", "--short", "HEAD"], capture_output=True, text=True).stdout.strip()
    log.note("--", f"git {git}, {'the Stick' if args.stick else 'broker only'}, paho-mqtt {mqtt.__version__ if hasattr(mqtt, '__version__') else ''}")
    results = []
    if args.stick:
        stick_checks(log, env, results, args.port)
    else:
        broker_checks(log, env, results)
    for name, verdict, why in results:
        log.note("==", f"{verdict} {name} {why}")
    print(f"evidence: {path}")
    not_set = sum(v == "NOT SET" for _, v, _ in results)
    if not_set:
        print(f"broker rules: NOT SET YET ({not_set} denials missing). This is not a failure: set them in "
              "the EMQX console (ARCHITECTURE.md section 15) and run this again")
    if not results or any(v not in ("PASS", "NOT SET") for _, v, _ in results):
        return 1
    return 3 if not_set else 0


if __name__ == "__main__":
    sys.exit(main())

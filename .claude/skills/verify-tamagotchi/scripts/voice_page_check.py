#!/usr/bin/env python3
"""Check the page's voice messages (ARCHITECTURE.md section 17, milestone 15b) in headless Chrome.
No broker, no Stick and no secrets.

Usage (outside the sandbox, where Chrome can start), with a Python that has Playwright:
  <python> .claude/skills/verify-tamagotchi/scripts/voice_page_check.py [checkout]

Playwright serves data/index.html and data/app.js from the checkout (default: this one) at the Pages
URL, so the page runs on its real origin under its own CSP. Chrome's fake microphone plays
assets/voice/spike-12k.ima, decoded by tools/voice_encode.py. Most of the page's broker is a stub
mqtt.min.js, as in fw_row_check: this script delivers the Stick's state and records each publish.
  - parity: the page's encode() gives voice_encode.encode()'s bytes for random 16-bit samples of
    1, 504, 505, 506, 1,010, 1,011 and the most that fit, for a quiet random walk, and for the spike
    clip's samples. decode() gives voice_encode.decode()'s samples, crc32() gives zlib's, and
    voiceChunks() gives the chunks the transport defines. The most samples come from clip_bytes()
  - float pipeline: to_pcm(resample(x, rate, 12000)) for 48,000 and 44,100 Hz, against Python's.
    It prints whether they are identical, else the largest difference and how many samples differ,
    and holds them to 1 LSB: V8's sin and cos may differ from libm's in the last bit
  - speed: how long the page takes to resample and encode the longest clip, cold and warm
  - record: Record asks for the microphone only when tapped, counts down, and Stop gives a clip.
    Preview plays exactly the decoded clip / 32768 at 12,000 Hz. Send is off while the broker link
    is down, a failed publish says so, and Send publishes the chunks on tama/<id>/msg at QoS 1, not
    retained, in order, with one id and zlib's CRC. The clip parses at 12,000 Hz, lasts no longer
    than the recording, and peaks near -1 dBFS
  - receipts: Sent, then Delivered (state voice = id), then Heard with her time (state heard = id),
    which holds through a later voice and a reload. A second voice that another replaces before
    she hears it says so
  - limits: the countdown stops the recording at 10.77 s by itself, and 12 s of samples keep only
    the most that fit. A denied microphone, a browser without MediaRecorder, a recording too short,
    and a silent one each say so. A recorder that fails to start says so and lets the microphone go
  - real mqtt.min.js: with a fake WebSocket that answers as a broker, the library sends each chunk's
    bytes exactly as the page handed them over, at QoS 1
  - local: from http://192.168.4.1 the voice section is one line, with no button, no new request
    and no console error
  - clean: no console error or CSP refusal on the Pages origin in any of it
Exit 0 = every check passed.
"""
import datetime, json, math, operator, pathlib, random, re, struct, sys, tempfile, time, wave, zlib
from playwright.sync_api import sync_playwright

ROOT = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parents[4])
sys.path.insert(0, str(ROOT / "tools"))
import voice_encode as ve  # noqa: E402

PAGES = "https://joseph5105.github.io/Custom-Tamagotchi/"
LOCAL = "http://192.168.4.1/"
ID = "abcdefgh"
STATE, ONLINE, MSG = f"tama/{ID}/state", f"tama/{ID}/online", f"tama/{ID}/msg"
RATE = 12000
CLIP_MAX = 64 * 1024 - 32
OLD, OTHER, THIRD = 0x1111, 0x2222, 0x3333  # voices some other phone sent
HEARD_AT = 1767028920  # the Stick's clock, local time as Unix seconds: a Monday, 5:22 PM

LOGIN = f"""localStorage.setItem("tama-login", JSON.stringify({{host: "broker.invalid", user: "phone", pass: "x", stick: "{ID}"}}));"""

STUB = """
window.__fake = {published: [], client: null, failNext: false};
window.mqtt = {connect() {
  const handlers = {};
  const c = {
    on(ev, fn) { (handlers[ev] ||= []).push(fn); return c; },
    removeListener(ev, fn) { handlers[ev] = (handlers[ev] || []).filter((f) => f !== fn); },
    subscribe() {}, unsubscribe() {}, end() {},
    publish(topic, payload, opts, cb) {
      const err = window.__fake.failNext ? new Error("offline") : null;
      window.__fake.failNext = false;
      if (!err) window.__fake.published.push([topic, typeof payload === "string" ? payload : Array.from(payload), opts]);
      cb && cb(err);
    },
    emit(ev, ...args) { (handlers[ev] || []).forEach((f) => f(...args)); },
  };
  window.__fake.client = c;
  setTimeout(() => c.emit("connect"), 10);
  return c;
}};
"""

# Runs before the page's own script on every page: the clock can be sped up, Web Audio's plays and
# the microphone requests are counted, every text the composer's line shows is kept, and so are CSP
# refusals.
WATCH = """
window.__lines = [];
document.addEventListener("DOMContentLoaded", () => new MutationObserver((records) => {
  for (const r of records) for (const n of r.addedNodes) window.__lines.push(n.textContent);
}).observe(document.getElementById("voiceLine"), {childList: true}));
window.__skew = 0;
const realNow = Date.now;
Date.now = () => realNow() + window.__skew;
window.__played = [];
const realStart = AudioBufferSourceNode.prototype.start;
AudioBufferSourceNode.prototype.start = function (...args) {
  window.__played.push({rate: this.buffer.sampleRate, data: Array.from(this.buffer.getChannelData(0))});
  return realStart.apply(this, args);
};
window.__mic = 0;
if (navigator.mediaDevices) {
  const realGet = navigator.mediaDevices.getUserMedia.bind(navigator.mediaDevices);
  navigator.mediaDevices.getUserMedia = (c) => { window.__mic++; return realGet(c); };
}
window.__csp = [];
document.addEventListener("securitypolicyviolation", (e) => window.__csp.push(`${e.violatedDirective} ${e.blockedURI}`));
"""

DENIED = """navigator.mediaDevices.getUserMedia = () => Promise.reject(new DOMException("Permission denied", "NotAllowedError"));"""
NO_RECORDER = "delete window.MediaRecorder;"
# The microphone opens, then the recorder can't start, as on a browser with no format it can record.
RECORDER_FAILS = """window.__streams = [];
const grant = navigator.mediaDevices.getUserMedia;
navigator.mediaDevices.getUserMedia = async (c) => { const s = await grant(c); window.__streams.push(s); return s; };
window.MediaRecorder = class { constructor() { throw new DOMException("no supported format", "NotSupportedError"); } };"""
SILENT = """navigator.mediaDevices.getUserMedia = async () => {
  const c = new AudioContext(), d = c.createMediaStreamDestination(), o = c.createOscillator(), g = c.createGain();
  g.gain.value = 0;
  o.connect(g).connect(d);
  o.start();
  await c.resume();
  return d.stream;
};"""

# A broker in the page: answers CONNECT, SUBSCRIBE, UNSUBSCRIBE, PINGREQ and QoS 1 PUBLISH as MQTT
# 3.1.1 says, and keeps each PUBLISH as it came over the socket. Around mqtt.connect, it keeps
# each payload as the page handed it to the library.
FAKE_SOCKET = """
window.__wire = [];
window.__handed = [];
class FakeSocket extends EventTarget {
  constructor(url, protocols) {
    super();
    Object.assign(this, {url, protocol: "mqtt", extensions: "", readyState: 0, binaryType: "blob", bufferedAmount: 0,
                         pending: new Uint8Array(0)});
    setTimeout(() => { this.readyState = 1; this.fire("open", new Event("open")); }, 0);
  }
  fire(type, event) { this.dispatchEvent(event); this["on" + type]?.(event); }
  reply(bytes) {
    setTimeout(() => this.fire("message", new MessageEvent("message", {data: new Uint8Array(bytes).buffer})), 0);
  }
  send(data) {
    const bytes = data instanceof ArrayBuffer ? new Uint8Array(data) : new Uint8Array(data.buffer, data.byteOffset, data.byteLength);
    const all = new Uint8Array(this.pending.length + bytes.length);
    all.set(this.pending);
    all.set(bytes, this.pending.length);
    let at = 0;
    for (;;) {
      let len = 0, mult = 1, i = at + 1, b = 128;
      while (b & 128 && i < all.length) { b = all[i++]; len += (b & 127) * mult; mult *= 128; }
      if (b & 128 || i + len > all.length) break;
      this.packet(all[at], all.subarray(i, i + len));
      at = i + len;
    }
    this.pending = all.slice(at);
  }
  packet(first, body) {
    const type = first >> 4;
    if (type === 1) this.reply([0x20, 2, 0, 0]);
    if (type === 8) {
      let n = 0;
      for (let i = 2; i < body.length; i += 2 + (body[i] << 8 | body[i + 1]) + 1) n++;
      this.reply([0x90, 2 + n, body[0], body[1], ...Array(n).fill(1)]);
    }
    if (type === 10) this.reply([0xB0, 2, body[0], body[1]]);
    if (type === 12) this.reply([0xD0, 0]);
    if (type === 3) {
      const qos = (first >> 1) & 3, length = body[0] << 8 | body[1];
      let at = 2 + length;
      if (qos) { this.reply([0x40, 2, body[at], body[at + 1]]); at += 2; }
      window.__wire.push({topic: new TextDecoder().decode(body.subarray(2, 2 + length)), qos, retain: first & 1,
                          payload: Array.from(body.subarray(at))});
    }
  }
  close() { this.readyState = 3; this.fire("close", new CloseEvent("close", {code: 1000})); }
}
for (const [i, name] of ["CONNECTING", "OPEN", "CLOSING", "CLOSED"].entries()) FakeSocket[name] = FakeSocket.prototype[name] = i;
window.WebSocket = FakeSocket;
let realMqtt;
Object.defineProperty(window, "mqtt", {configurable: true, get: () => realMqtt, set(lib) {
  realMqtt = {connect(...args) {
    const client = lib.connect(...args), publish = client.publish.bind(client);
    client.publish = (topic, payload, opts, cb) => {
      window.__handed.push({topic, payload: typeof payload === "string" ? payload : Array.from(payload), opts});
      return publish(topic, payload, opts, cb);
    };
    return client;
  }};
}});
"""

passed = failed = 0


def check(ok, name, detail=""):
    global passed, failed
    passed, failed = passed + bool(ok), failed + (not ok)
    print(f"{'PASS' if ok else 'FAIL'} {name}{'' if ok else '  -- ' + str(detail)[:600]}")
    return ok


def pet(**more):
    p = {"stage": "Baby", "form": "Baby", "full": 80, "happy": 70, "hyg": 90, "energy": 60, "poops": 0,
         "asleep": False, "sick": False, "age": 100, "mistakes": 0, "last": 1765000000,
         "can": ["feed", "play"], "at": int(time.time()), "notes": 0, "read": 0}
    p.update(more)
    return json.dumps(p)


def chunks_of(clip, msg_id):
    """The transport's chunks of a clip, from its definition (ARCHITECTURE.md section 17)."""
    count = -(-len(clip) // 1024)
    crc = zlib.crc32(clip)
    return [struct.pack("<BBHII", 2, count, i, msg_id, crc) + clip[i * 1024:(i + 1) * 1024] for i in range(count)]


def read_chunks(payloads):
    """(clip, id, problem) from a voice's chunk payloads, in the order sent."""
    if not payloads:
        return None, 0, "no chunk"
    heads = [struct.unpack_from("<BBHII", bytes(p)) for p in payloads]
    count, msg_id, crc = heads[0][1], heads[0][3], heads[0][4]
    clip = b"".join(bytes(p[12:]) for p in payloads)
    sizes = [len(p) - 12 for p in payloads]
    problems = [
        any(h[0] != 2 for h in heads) and f"kinds {sorted({h[0] for h in heads})}",
        not 1 <= count <= 64 and f"count {count}",
        any(h[1] != count for h in heads) and "counts differ",
        len(payloads) != count and f"{len(payloads)} chunks for count {count}",
        [h[2] for h in heads] != list(range(count)) and f"indexes {[h[2] for h in heads]}",
        (msg_id == 0 or any(h[3] != msg_id for h in heads)) and f"ids {sorted({h[3] for h in heads})}",
        any(h[4] != crc for h in heads) and "crcs differ",
        crc != zlib.crc32(clip) and f"crc {crc:#x}, zlib {zlib.crc32(clip):#x}",
        (any(s != 1024 for s in sizes[:-1]) or not 1 <= sizes[-1] <= 1024) and f"sizes {sizes}",
    ]
    problem = "; ".join(p for p in problems if p)
    return clip, msg_id, problem


def spike_wav(path):
    """The spike clip, decoded, as a 48 kHz WAV for Chrome's fake microphone: each sample 4 times."""
    rate, pcm = ve.decode((ROOT / "assets/voice/spike-12k.ima").read_bytes())
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate * 4)
        w.writeframes(struct.pack(f"<{len(pcm) * 4}h", *(v for v in pcm for _ in range(4))))


def her_time(at):
    return datetime.datetime.fromtimestamp(at, datetime.timezone.utc).strftime("%a %-I:%M %p")


with tempfile.TemporaryDirectory() as tmp, sync_playwright() as pw:
    wav = pathlib.Path(tmp) / "spike-48k.wav"
    spike_wav(wav)
    args = ["--use-fake-ui-for-media-stream", "--use-fake-device-for-media-stream",
            f"--use-file-for-fake-audio-capture={wav}", "--autoplay-policy=no-user-gesture-required"]
    try:
        browser = pw.chromium.launch(channel="chrome", headless=True, args=args)
    except Exception:
        browser = pw.chromium.launch(headless=True, args=args)
    problems = {}  # every Pages page's console errors and CSP refusals, by name
    names = {}

    def open_page(name, *scripts, mqtt_js=STUB.encode()):
        ctx = browser.new_context(permissions=["microphone"], locale="en-US", timezone_id="America/Los_Angeles")
        ctx.set_default_timeout(8000)
        files = {"": ("text/html", (ROOT / "data/index.html").read_bytes()),
                 "index.html": ("text/html", (ROOT / "data/index.html").read_bytes()),
                 "app.js": ("text/javascript", (ROOT / "data/app.js").read_bytes()),
                 "mqtt.min.js": ("text/javascript", mqtt_js)}

        def serve(route):
            name_ = route.request.url.split("?")[0][len(PAGES):]
            if name_ == "fw/manifest.json":
                return route.fulfill(status=200, content_type="application/json", body='{"version": 0}')
            if name_ not in files:
                return route.fulfill(status=404, body="not found")
            route.fulfill(status=200, content_type=files[name_][0], body=files[name_][1])

        ctx.route(PAGES + "**", serve)
        page = ctx.new_page()
        seen = problems.setdefault(name, [])
        page.on("console", lambda m: m.type == "error" and seen.append(m.text))
        page.on("pageerror", lambda e: seen.append(str(e)))
        for script in (LOGIN, WATCH, *scripts):
            page.add_init_script(script)
        names[page] = name
        page.goto(PAGES)
        page.wait_for_function("() => document.getElementById('status').textContent.startsWith('Waiting for the Stick')")
        return page

    def refusals(page):
        """Keeps the page's CSP refusals with its console errors."""
        problems[names[page]].extend(page.evaluate("() => window.__csp"))

    def close(page):
        refusals(page)
        page.context.close()

    def deliver(page, topic, payload):
        page.evaluate("([t, p]) => window.__fake.client.emit('message', t, p)", [topic, payload])
        time.sleep(0.05)

    def ui(page):
        return page.evaluate("""() => ({line: document.getElementById("voiceLine").textContent,
            sent: document.getElementById("voiceSent").textContent.replace(/\\u202f/g, " "),
            buttons: [...document.querySelectorAll("#voice button")].filter((b) => !b.hidden)
                       .map((b) => b.textContent + (b.disabled ? " (off)" : ""))})""")

    def wait_line(page, pattern, timeout=8000):
        try:
            page.wait_for_function("(p) => new RegExp(p).test(document.getElementById('voiceLine').textContent)",
                                   arg=pattern, timeout=timeout)
        except Exception:
            pass
        return ui(page)

    def record(page, seconds):
        """Record, wait `seconds` after the recording starts, Stop. Returns the seconds recorded."""
        page.click("#record")
        page.wait_for_selector("#stop", state="visible")
        start = time.time()
        time.sleep(max(0.0, seconds - 0.05))
        page.click("#stop")
        took = time.time() - start
        wait_line(page, r"recorded\.|Too short|silent|Couldn't")
        return took

    # ---- speed: the longest recording at 48 kHz (what the page decodes to) and 44.1 kHz ----
    # Each rate in a fresh page, so the first run is as cold as the page's first recording.
    for rate_in in (48000, 44100):
        page = open_page(f"speed {rate_in}")
        runs = page.evaluate("""(r) => {
          const x = new Float64Array(Math.ceil(VOICE_MAX_MS / 1000 * r)).map(() => Math.random() * 2 - 1), runs = [];
          for (let k = 0; k < 7; k++) {
            const t0 = performance.now(), y = resample(x, r, VOICE_RATE), t1 = performance.now();
            encode(to_pcm(y.subarray(0, VOICE_SAMPLES_MAX)), VOICE_RATE);
            runs.push([t1 - t0, performance.now() - t1]);
          }
          return [x.length, runs];
        }""", rate_in)
        size, runs = runs
        warm = sorted(r[0] + r[1] for r in runs[1:])
        print(f"INFO speed {rate_in} -> 12000, {size} samples in: cold run resample {runs[0][0]:.0f} ms"
              f" + to_pcm and encode {runs[0][1]:.0f} ms; 6 warm runs {warm[0]:.0f} to {warm[-1]:.0f} ms, median {warm[3]:.0f} ms"
              f" (resample {sorted(r[0] for r in runs[1:])[3]:.0f} ms)")
        close(page)

    # ---- parity: the page's codec against tools/voice_encode.py ----
    page = open_page("parity")
    n = 2 * CLIP_MAX
    while ve.clip_bytes(n) > CLIP_MAX:
        n -= 1
    MAX = n
    page_max = page.evaluate("() => VOICE_SAMPLES_MAX")
    check(page_max == MAX and ve.clip_bytes(MAX) == CLIP_MAX, f"most samples: {MAX} ({MAX / RATE:.3f} s), clip {ve.clip_bytes(MAX)} B",
          f"page {page_max}")
    sizes = list(range(0, 2100)) + [MAX - 1, MAX, MAX + 1, 10 ** 6]
    got = page.evaluate("(ns) => ns.map(clip_bytes)", sizes)
    check(got == [ve.clip_bytes(s) for s in sizes], "clip_bytes() equals voice_encode.clip_bytes() for 0 to 2,099 and more")
    check(page.evaluate("() => PEAK") == ve.PEAK, "PEAK is voice_encode.PEAK exactly")

    rng = random.Random(15)
    cases = [(f"random {k}", [rng.randint(-32768, 32767) for _ in range(k)]) for k in (1, 504, 505, 506, 1010, 1011, MAX)]
    walk, v = [], 0
    for _ in range(5000):
        v = max(-32768, min(32767, v + rng.randint(-40, 40)))
        walk.append(v)
    cases.append(("quiet random walk 5000", walk))
    spike = (ROOT / "assets/voice/spike-12k.ima").read_bytes()
    cases.append(("spike-12k's samples", ve.decode(spike)[1]))
    for name, pcm in cases:
        want = ve.encode(pcm, RATE)
        got = bytes(page.evaluate("(p) => Array.from(encode(Int16Array.from(p), 12000))", pcm))
        first = next((i for i, (a, b) in enumerate(zip(got, want)) if a != b), None)
        check(got == want, f"encode() byte-identical: {name} ({len(want)} B)", f"{len(got)} B, first difference at byte {first}")
    for name, clip in [("spike-12k.ima", spike), ("random 1011's clip", ve.encode(cases[5][1], RATE)),
                       ("random max's clip", ve.encode(cases[6][1], RATE))]:
        rate, pcm = page.evaluate("(c) => { const [r, p] = decode(Uint8Array.from(c)); return [r, Array.from(p)]; }", list(clip))
        check((rate, pcm) == ve.decode(clip), f"decode() identical: {name} ({len(pcm)} samples)")

    blobs = [b"", b"\x00", b"123456789", spike, bytes(rng.getrandbits(8) for _ in range(CLIP_MAX))]
    got = page.evaluate("(bs) => bs.map((b) => crc32(Uint8Array.from(b)))", [list(b) for b in blobs])
    check(got == [zlib.crc32(b) for b in blobs], "crc32() equals zlib.crc32 (empty, 1 B, '123456789', spike, 65,504 B)",
          f"{got} vs {[zlib.crc32(b) for b in blobs]}")
    for name, clip in [("spike-12k.ima, 30 chunks", spike), ("2,048 B, last chunk whole", bytes(range(256)) * 8),
                       ("65,504 B, 64 chunks", blobs[-1])]:
        got = page.evaluate("(c) => voiceChunks(Uint8Array.from(c), 0xDEADBEEF).map((x) => Array.from(x))", list(clip))
        check([bytes(g) for g in got] == chunks_of(clip, 0xDEADBEEF), f"voiceChunks() as the transport defines: {name}")

    # Python's sum() of floats (Neumaier's since 3.12), which resample() uses for taps and products.
    srng = random.Random(3)
    sums = [[1e16, 1.0, -1e16], [0.1] * 10, [1.0, 1e100, 1.0, -1e100]]
    sums += [[srng.uniform(-1, 1) * 10 ** srng.randint(-12, 12) for _ in range(srng.randint(1, 200))] for _ in range(200)]
    got = page.evaluate("(xs) => xs.map((x) => pysum(x))", sums)
    check(got == [sum(x) for x in sums], f"pysum() equals Python {sys.version.split()[0]}'s sum() on {len(sums)} lists",
          next(((x[:4], a, sum(x)) for x, a in zip(sums, got) if a != sum(x)), None))
    a = sums[5]
    b = [0.5, -0.25, 2.0] + [srng.uniform(-1, 1) for _ in a]
    check(page.evaluate("([a, b]) => pysum(a, b, 3)", [a, b]) == sum(map(operator.mul, a, b[3:3 + len(a)])),
          "pysum(a, b, at) equals sum(map(operator.mul, a, b[at:]))")

    def trig(rate_in):
        """Every argument resample() passes sin and cos, with libm's value, as voice_encode computes them."""
        fc = 0.45 * min(rate_in, RATE) / rate_in
        half = math.ceil(8 / (2 * fc))
        sins, coss = {}, {}
        for rem in {n * rate_in % RATE for n in range(RATE)}:
            for k in range(-half + 1, half + 1):
                t = k - rem / RATE
                for arg in (math.pi * t / half, 2 * math.pi * t / half):
                    coss[arg] = math.cos(arg)
                if t != 0:
                    sins[2 * math.pi * fc * t] = math.sin(2 * math.pi * fc * t)
        return list(sins.items()), list(coss.items())

    # The float pipeline: identical arithmetic but for sin and cos, which come from V8, not libm.
    # Run once with V8's, and once with libm's values put in their place, which must match exactly.
    LIBM = """([x, r, sins, coss]) => {
      const S = new Map(sins), C = new Map(coss), sin = Math.sin, cos = Math.cos;
      let misses = 0;
      Math.sin = (a) => S.has(a) ? S.get(a) : (misses++, sin(a));
      Math.cos = (a) => C.has(a) ? C.get(a) : (misses++, cos(a));
      try {
        const y = resample(x, r, 12000);
        return [Array.from(y), Array.from(to_pcm(y)), misses];
      } finally {
        Object.assign(Math, {sin, cos});
      }
    }"""
    for rate_in in (48000, 44100):
        frng = random.Random(rate_in)
        x = [0.5 * math.sin(2 * math.pi * 440 * i / rate_in) + 0.3 * math.sin(2 * math.pi * 3100 * i / rate_in + 1)
             + 0.2 * (frng.random() * 2 - 1) for i in range(3 * rate_in)]
        t0 = time.time()
        y = ve.resample(x, rate_in, RATE)
        want = ve.to_pcm(y)
        py_s = time.time() - t0
        got_y, got = page.evaluate("([x, r]) => { const y = resample(x, r, 12000); return [Array.from(y), Array.from(to_pcm(y))]; }",
                                   [x, rate_in])
        rel = max((abs(a - b) / max(abs(b), 1e-300) for a, b in zip(got_y, y) if a != b), default=0.0)
        diffs = [abs(a - b) for a, b in zip(got, want)]
        same_y = sum(a == b for a, b in zip(got_y, y))
        print(f"INFO pipeline {rate_in} -> 12000: {len(want)} samples, resample() floats identical in {same_y} of {len(y)}"
              f" (largest relative difference {rel:.2e}); to_pcm() samples "
              + ("identical" if got == want else f"differ in {sum(d > 0 for d in diffs)}, by at most {max(diffs)}")
              + f". Python took {py_s:.2f} s")
        check(len(got) == len(want) and max(diffs) <= 1, f"to_pcm(resample(x, {rate_in}, 12000)) within 1 LSB of Python's",
              f"{len(got)} vs {len(want)} samples, largest difference {max(diffs, default=None)}")
        lib_y, lib_pcm, misses = page.evaluate(LIBM, [x, rate_in, *trig(rate_in)])
        check(lib_y == y and lib_pcm == want and misses == 0,
              f"with libm's sin and cos, resample() and to_pcm() are identical to Python's at {rate_in} Hz",
              f"floats identical in {sum(p == q for p, q in zip(lib_y, y))} of {len(y)}, {misses} arguments not looked up")

    close(page)

    # ---- the whole trip with the fake microphone and the stub broker ----
    page = open_page("record and send")
    deliver(page, ONLINE, "0")
    deliver(page, STATE, pet(voice=OLD, heard=0))
    s = ui(page)
    check(s["buttons"] == ["Record"] and s["line"] == "Record a voice message. She hears it when she presses Listen on the Stick."
          and s["sent"] == "", "idle: Record and a line saying what it does", s)
    check(page.evaluate("() => window.__mic") == 0, "the page asks for no microphone before Record")
    page.click("#record")
    page.wait_for_selector("#stop", state="visible")
    start = time.time()
    s = ui(page)
    check(s["buttons"] == ["Stop"] and s["line"] == "Recording… 11 s left.", "recording: Stop and the countdown", s)
    time.sleep(2.45)
    page.click("#stop")
    took = time.time() - start
    s = wait_line(page, r"recorded\.")
    print(f"INFO Stop to Preview: {time.time() - start - took:.2f} s for {took:.2f} s of recording, decodeAudioData included")
    check(re.fullmatch(r"\d+\.\d s recorded\. Preview it, then Send\.", s["line"]) and s["buttons"] == ["Re-record", "Preview", "Send"],
          f"stopped after {took:.2f} s: Re-record, Preview, Send", s)
    check(page.evaluate("() => window.__mic") == 1, "one microphone request, at Record")

    page.click("#preview")
    page.wait_for_function("() => window.__played.length === 1")
    played = page.evaluate("() => window.__played[0]")

    page.evaluate("() => window.__fake.client.emit('offline')")
    time.sleep(0.05)
    s = ui(page)
    check("Send (off)" in s["buttons"] and s["line"].endswith("Send works once the page reaches the broker."),
          "broker link down: Send off, and the line says why", s)
    page.evaluate("() => window.__fake.client.emit('connect')")
    time.sleep(0.05)
    check("Send" in ui(page)["buttons"], "link back up: Send on", ui(page))

    page.evaluate("() => { window.__fake.failNext = true; }")
    page.click("#send")
    s = ui(page)
    check(s["line"] == "Not sent: offline. Send again." and "Send" in s["buttons"] and s["sent"] == "",
          "a refused publish: says so, Send on again, nothing marked sent", s)
    page.evaluate("() => { window.__fake.published = []; }")

    page.click("#send")
    page.wait_for_function("() => document.getElementById('voiceSent').textContent.startsWith('Sent')")
    pubs = page.evaluate("() => window.__fake.published")
    msgs = [p for p in pubs if p[0] == MSG]
    check(msgs and len(msgs) == len(pubs), f"Send publishes on {MSG.replace(ID, '<id>')} only", [p[0] for p in pubs])
    check(all(p[2] == {"qos": 1, "retain": False} for p in msgs), "every chunk at QoS 1, not retained", {json.dumps(p[2]) for p in msgs})
    clip, msg_id, problem = read_chunks([p[1] for p in msgs])
    check(not problem, f"{len(msgs)} chunks: kind 2, count, indexes 0 to {len(msgs) - 1}, one id, zlib's CRC, 1,024 B but the last",
          problem)
    try:
        rate, pcm = ve.decode(clip)
    except ValueError as err:
        rate, pcm = 0, []
        check(False, "the clip parses", err)
    secs = len(pcm) / RATE
    check(rate == RATE and took - 1.0 <= secs <= took + 0.3, f"the clip: {rate} Hz, {secs:.2f} s of a {took:.2f} s recording", (rate, secs))
    peak = max(map(abs, pcm), default=0)
    peak_db = 20 * math.log10(peak / 32767) if peak else -999
    check(-2 <= peak_db <= 0, f"peak {peak} ({peak_db:.2f} dBFS), near -1 dBFS", peak)
    check(played["rate"] == RATE and len(played["data"]) == len(pcm) and all(a * 32768 == b for a, b in zip(played["data"], pcm)),
          f"Preview played the decoded clip / 32768 at {played['rate']} Hz, {len(played['data'])} samples",
          next((i for i, (a, b) in enumerate(zip(played["data"], pcm)) if a * 32768 != b), "lengths differ"))

    s = ui(page)
    check(re.fullmatch(r"Sent \w{3} \d{1,2}:\d\d [AP]M\. It waits for the Stick's next check-in\.", s["sent"])
          and s["buttons"] == ["Record"], "sent, Stick asleep: waits for its check-in", s)
    deliver(page, ONLINE, "1")
    check(ui(page)["sent"].endswith("On its way to the Stick."), "Stick online: on its way", ui(page))
    deliver(page, STATE, pet(voice=OLD, heard=OLD))
    check(ui(page)["sent"].endswith("On its way to the Stick."), "the old voice heard: ours still on its way", ui(page))
    deliver(page, STATE, pet(voice=msg_id, heard=0))
    check(ui(page)["sent"].endswith("Delivered. She hears it when she presses Listen."), "state voice = id: Delivered", ui(page))
    deliver(page, STATE, pet(voice=msg_id, heard=msg_id, at=HEARD_AT))
    heard = f"Heard ✓ by {her_time(HEARD_AT)}, her time."
    check(ui(page)["sent"].endswith(heard), f"state heard = id: {heard!r}", ui(page))
    deliver(page, STATE, pet(voice=OTHER, heard=0))
    check(ui(page)["sent"].endswith(heard), "another voice after hers: still Heard", ui(page))
    sent_line = ui(page)["sent"]
    refusals(page)
    page.reload()
    page.wait_for_function("() => document.getElementById('status').textContent.startsWith('Waiting for the Stick')")
    check(ui(page)["sent"] == sent_line, "after a reload the status is the same", (ui(page)["sent"], sent_line))
    deliver(page, ONLINE, "1")

    # A second voice, which another replaces before she hears it.
    deliver(page, STATE, pet(voice=OTHER, heard=0))
    page.evaluate("() => { window.__fake.published = []; }")
    record(page, 1.2)
    page.click("#send")
    page.wait_for_function(f"() => !document.getElementById('voiceSent').textContent.includes('Heard')")
    _, second_id, problem = read_chunks([p[1] for p in page.evaluate("() => window.__fake.published")])
    check(not problem and second_id not in (0, msg_id), "a second voice gets a new id", (problem, second_id, msg_id))
    deliver(page, STATE, pet(voice=OTHER, heard=OTHER))
    check(ui(page)["sent"].endswith("On its way to the Stick."), "the voice kept before ours, even heard: ours still on its way",
          ui(page))
    deliver(page, STATE, pet(voice=THIRD, heard=0))
    check(ui(page)["sent"].endswith("Replaced by another voice before she heard it."),
          "a newer voice on the Stick, ours never heard: replaced", ui(page))
    close(page)

    # ---- limits ----
    page = open_page("countdown")
    page.click("#record")
    page.wait_for_selector("#stop", state="visible")
    time.sleep(1.0)
    page.evaluate("() => { window.__skew += 5000; }")
    time.sleep(0.3)
    s = ui(page)
    check(s["line"] == "Recording… 5 s left." and s["buttons"] == ["Stop"], "6.3 s in: 5 s left", s)
    page.evaluate("() => { window.__skew += 6000; }")
    s = wait_line(page, r"recorded\.", 3000)
    check(s["buttons"] == ["Re-record", "Preview", "Send"], "at 10.77 s the recording stops by itself", s)
    got = page.evaluate("""() => [12, 10].map((s) => {
      const clip = voiceClip(new Float64Array(s * 48000).map(() => Math.random() * 2 - 1), 48000);
      return [clip.length, new DataView(clip.buffer).getUint32(8, true)];
    })""")
    check(got == [[CLIP_MAX, MAX], [ve.clip_bytes(120000), 120000]],
          f"12 s keep {MAX} samples in {CLIP_MAX} B; 10 s keep all 120,000", got)
    close(page)

    page = open_page("too short")
    page.click("#record")
    page.wait_for_selector("#stop", state="visible")
    page.click("#stop")
    s = wait_line(page, "Too short")
    check(s["line"] == "Too short. Record at least half a second." and s["buttons"] == ["Record"], "a tap-tap recording: too short", s)
    close(page)

    for name, script, want in [
        ("denied", DENIED, "The microphone is blocked. Allow it for this page in the browser's settings, then Record again."),
        ("no MediaRecorder", NO_RECORDER, "This browser can't record. Try a recent Safari or Chrome."),
        ("silent", SILENT, "That was silent. Check the microphone, then Record again."),
        ("recorder fails", RECORDER_FAILS, "Can't record: no supported format."),
    ]:
        page = open_page(name, script)
        if name == "silent":
            record(page, 1.2)
        else:
            page.click("#record")
        s = wait_line(page, re.escape(want), 4000)
        check(s["line"] == want and s["buttons"] == ["Record"], f"{name}: says so, Record again", s)
        if name == "recorder fails":
            tracks = page.evaluate("() => window.__streams.flatMap((s) => s.getTracks().map((t) => t.readyState))")
            check(tracks and all(t == "ended" for t in tracks), "recorder fails: the microphone is let go", tracks)
        close(page)

    # ---- the real mqtt.min.js frames the chunks as handed ----
    # The longest clip: the countdown stops the recording, in real time this once.
    page = open_page("real mqtt.min.js", FAKE_SOCKET, mqtt_js=(ROOT / "web/mqtt.min.js").read_bytes())
    page.click("#record")
    s = wait_line(page, r"recorded\.", 15000)
    check(s["buttons"] == ["Re-record", "Preview", "Send"], "in real time, the countdown stops the recording", s)
    page.evaluate("() => { window.__lines = []; }")
    page.click("#send")
    page.wait_for_function("() => document.getElementById('voiceSent').textContent.startsWith('Sent')")
    lines = page.evaluate("() => window.__lines")
    shown = [int(m.group(1)) for m in map(re.compile(r"Sending… (\d+) of 64$").match, lines) if m]
    check(shown == list(range(64)), "progress: Sending… 0 of 64 up to 63 of 64, one step a PUBACK", lines[:3] + lines[-3:])
    handed = [h for h in page.evaluate("() => window.__handed") if h["topic"] == MSG]
    wire = [w for w in page.evaluate("() => window.__wire") if w["topic"] == MSG]
    check(handed and [w["payload"] for w in wire] == [h["payload"] for h in handed],
          f"the library sent the {len(handed)} chunks byte for byte as handed", (len(wire), len(handed)))
    check(wire and all(w["qos"] == 1 and w["retain"] == 0 for w in wire), "on the wire: QoS 1, retain 0",
          {(w["qos"], w["retain"]) for w in wire})
    clip, _, problem = read_chunks([w["payload"] for w in wire])
    check(not problem and len(wire) == 64 and len(clip) == CLIP_MAX and ve.decode(clip)[0] == RATE
          and len(ve.decode(clip)[1]) == MAX, f"the wire's 64 chunks make the longest clip: {CLIP_MAX} B, {MAX} samples at 12,000 Hz",
          (problem, len(wire), len(clip)))
    close(page)

    # ---- on the Stick's own Wi-Fi ----
    local = browser.new_context()
    loaded, local_errors = [], []

    def stick_http(route):
        path = route.request.url[len(LOCAL) - 1:].split("?")[0]
        loaded.append(path)
        if path == "/api/pet":
            return route.fulfill(status=200, content_type="application/json", body=pet())
        if path in ("/", "/app.js"):
            name = "index.html" if path == "/" else "app.js"
            return route.fulfill(status=200, content_type="text/html" if path == "/" else "text/javascript",
                                 body=(ROOT / "data" / name).read_bytes())
        route.fulfill(status=404, body="not found")

    local.route(LOCAL + "**", stick_http)
    p = local.new_page()
    p.on("console", lambda m: m.type == "error" and local_errors.append(m.text))
    p.on("pageerror", lambda e: local_errors.append(str(e)))
    p.goto(LOCAL)
    p.wait_for_function("() => document.getElementById('status').textContent.startsWith('Updated')")
    s = p.evaluate("""() => ({shown: !document.getElementById("voice").hidden,
        line: document.getElementById("voiceLine").textContent,
        buttons: [...document.querySelectorAll("#voice button")].filter((b) => b.checkVisibility()).length})""")
    check(s == {"shown": True, "line": "Voice messages are recorded on the online page, not on the Stick's Wi-Fi.", "buttons": 0},
          "local http: the voice section is one line, no button", s)
    check(set(loaded) <= {"/", "/app.js", "/api/pet"} and not local_errors,
          "local http: no new request, no console error", (sorted(set(loaded)), local_errors))
    local.close()

    for name, seen in problems.items():
        check(not seen, f"no console error or CSP refusal on the Pages origin: {name}", seen)
    browser.close()

print(f"{passed} of {passed + failed} checks passed")
sys.exit(1 if failed else 0)

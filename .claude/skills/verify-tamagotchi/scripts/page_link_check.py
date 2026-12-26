#!/usr/bin/env python3
"""Check how the page follows its link to the Stick, in headless Chrome. No broker, no Stick, no secrets.

Usage (outside the sandbox, where Chrome can start), with a Python that has Playwright:
  <python> .claude/skills/verify-tamagotchi/scripts/page_link_check.py [checkout]

Playwright serves data/ and web/mqtt.min.js from the checkout (default: this one) at the Pages URL, so
the page runs on its real origin under its own CSP, with the real mqtt.min.js. Its WebSocket is a
broker in the page that speaks MQTT 3.1.1: it grants or refuses each SUBSCRIBE, sends the retained
messages a filter matches, and can drop the socket and refuse new ones. From http://192.168.4.1 the
page's fetch of /api/pet is scripted instead.
  - refused: a login whose SUBACK is 128, following a Stick or searching for one, says it can't read
    the Stick, opens the login, and stops reconnecting. A SUBACK of 1 shows "Waiting for the Stick…",
    and a socket that drops before its SUBACK says "Lost the broker", not refused
  - relogin: after following one Stick, a login with no id that finds two takes no online flag from
    the first Stick's topics (read from the page's link, as nothing on screen shows it while stopped)
  - search drop: the socket drops during the 2 s search and no reconnect gets through, so the line
    stays "Lost the broker" and the search gives no verdict
  - no can: a state with no "can" list turns every button off with no error, and the next state
    with one turns them back on. Over HTTP it shows the pet, not "Can't reach the Stick"
  - overlap: over HTTP, two polls where the older answers last show the newer, and an older failure
    after a newer success doesn't say "Can't reach the Stick"
  - clean: no console error or CSP refusal in any of it
Exit 0 = every check passed.
"""
import json, pathlib, sys, time
from playwright.sync_api import TimeoutError, sync_playwright

ROOT = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parents[4])
PAGES = "https://joseph5105.github.io/Custom-Tamagotchi/"
LOCAL = "http://192.168.4.1/"
A, B = "abcdefgh", "hgfedcba"
REFUSED = "This login can't read the Stick."

BROKER = """
window.__broker = {suback: 1, answerSub: true, refuse: false, retained: {}, sockets: []};
const matches = (filter, topic) => {
  const f = filter.split("/"), t = topic.split("/");
  return f.every((level, i) => level === "#" || (i < t.length && (level === "+" || level === t[i])))
    && (f.at(-1) === "#" || f.length === t.length);
};
const length = (n) => { const out = []; do { out.push((n & 127) | (n > 127 ? 128 : 0)); n >>= 7; } while (n); return out; };
class FakeSocket extends EventTarget {
  constructor(url) {
    super();
    const broker = window.__broker;
    Object.assign(this, {url, protocol: "mqtt", extensions: "", readyState: 0, binaryType: "blob", bufferedAmount: 0,
                         pending: new Uint8Array(0), filters: []});
    broker.sockets.push(this);
    setTimeout(() => {
      if (broker.refuse) return this.drop();
      this.readyState = 1;
      this.fire("open", new Event("open"));
    }, 0);
  }
  fire(type, event) { this.dispatchEvent(event); this["on" + type]?.(event); }
  reply(bytes) {
    setTimeout(() => this.readyState === 1 && this.fire("message", new MessageEvent("message", {data: new Uint8Array(bytes).buffer})), 0);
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
    const type = first >> 4, broker = window.__broker;
    if (type === 1) this.reply([0x20, 2, 0, 0]);
    if (type === 8) {
      const filters = [];
      for (let i = 2; i < body.length; i += 2 + (body[i] << 8 | body[i + 1]) + 1) {
        filters.push(new TextDecoder().decode(body.subarray(i + 2, i + 2 + (body[i] << 8 | body[i + 1]))));
      }
      if (!broker.answerSub) return;
      this.reply([0x90, 2 + filters.length, body[0], body[1], ...filters.map(() => broker.suback)]);
      if (broker.suback & 128) return;
      this.filters.push(...filters);
      for (const [topic, payload] of Object.entries(broker.retained)) {
        if (filters.some((f) => matches(f, topic))) this.publish(topic, payload, true);
      }
    }
    if (type === 10) this.reply([0xB0, 2, body[0], body[1]]);
    if (type === 12) this.reply([0xD0, 0]);
    if (type === 3 && (first >> 1) & 3) {
      const at = 2 + (body[0] << 8 | body[1]);
      this.reply([0x40, 2, body[at], body[at + 1]]);
    }
  }
  publish(topic, payload, retain) {
    const t = new TextEncoder().encode(topic), p = new TextEncoder().encode(payload);
    this.reply([0x30 | (retain ? 1 : 0), ...length(2 + t.length + p.length), t.length >> 8, t.length & 255, ...t, ...p]);
  }
  drop() {
    if (this.readyState === 3) return;
    this.readyState = 3;
    this.fire("error", new Event("error"));
    this.fire("close", new CloseEvent("close", {code: 1006}));
  }
  close() { this.readyState = 3; this.fire("close", new CloseEvent("close", {code: 1000})); }
}
for (const [i, name] of ["CONNECTING", "OPEN", "CLOSING", "CLOSED"].entries()) FakeSocket[name] = FakeSocket.prototype[name] = i;
window.WebSocket = FakeSocket;
window.__send = (topic, payload) => {
  for (const s of window.__broker.sockets) if (s.readyState === 1 && s.filters.some((f) => matches(f, topic))) s.publish(topic, payload, false);
};
window.__csp = [];
document.addEventListener("securitypolicyviolation", (e) => window.__csp.push(`${e.violatedDirective} ${e.blockedURI}`));
"""

# Over HTTP, each fetch of /api/pet takes the next scripted reply: {delay, pet} or {delay, fail}.
# With none left it answers the default pet at once, or, once window.__hang is set, never.
HTTP_FETCH = """
window.__replies = [];
window.__hang = false;
const realFetch = window.fetch;
window.fetch = (url, opts) => {
  if (!String(url).endsWith("/api/pet")) return realFetch(url, opts);
  const next = window.__replies.shift();
  if (!next) return window.__hang ? new Promise(() => {}) : realFetch(url, opts);
  return new Promise((resolve, reject) => setTimeout(() => next.fail ? reject(new TypeError("Failed to fetch"))
    : resolve(new Response(JSON.stringify(next.pet), {status: 200, headers: {"Content-Type": "application/json"}})), next.delay));
};
"""

passed = failed = 0


def check(ok, name, detail=""):
    global passed, failed
    passed, failed = passed + bool(ok), failed + (not ok)
    print(f"{'PASS' if ok else 'FAIL'} {name}{'' if ok else '  -- ' + str(detail)[:600]}")
    return ok


def pet(**more):
    p = {"stage": "Baby", "form": "Baby", "full": 80, "happy": 70, "hyg": 90, "energy": 60, "poops": 0,
         "asleep": False, "sick": False, "age": 100, "mistakes": 0, "last": 0, "can": ["feed", "play"],
         "at": int(time.time())}
    p.update(more)
    for key in [k for k, v in p.items() if v is None]:
        del p[key]
    return p


def login(stick):
    return ("localStorage.setItem('tama-login', JSON.stringify("
            + json.dumps({"host": "broker.invalid", "user": "phone", "pass": "x", "stick": stick}) + "));")


with sync_playwright() as pw:
    try:
        browser = pw.chromium.launch(channel="chrome", headless=True)
    except Exception:
        browser = pw.chromium.launch(headless=True)
    problems = {}

    def open_page(name, before="", stick=A, retained=None):
        ctx = browser.new_context(locale="en-US")
        ctx.set_default_timeout(8000)
        files = {"": ROOT / "data/index.html", "index.html": ROOT / "data/index.html",
                 "app.js": ROOT / "data/app.js", "mqtt.min.js": ROOT / "web/mqtt.min.js"}

        def serve(route):
            path = route.request.url.split("?")[0][len(PAGES):]
            if path == "fw/manifest.json":
                return route.fulfill(status=200, content_type="application/json", body='{"version": 0}')
            if path not in files:
                return route.fulfill(status=404, body="not found")
            kind = "text/html" if files[path].suffix == ".html" else "text/javascript"
            route.fulfill(status=200, content_type=kind, body=files[path].read_bytes())

        ctx.route(PAGES + "**", serve)
        page = ctx.new_page()
        seen = problems.setdefault(name, [])
        page.on("console", lambda m: m.type == "error" and seen.append(m.text))
        page.on("pageerror", lambda e: seen.append(str(e)))
        page.add_init_script(BROKER + f"window.__broker.retained = {json.dumps(retained or {})};" + before)
        page.add_init_script(login(stick))
        page.goto(PAGES)
        return page

    def close(page, name):
        problems[name].extend(page.evaluate("() => window.__csp"))
        page.context.close()

    def status(page):
        return page.locator("#status").text_content()

    def wait_status(page, start, timeout=8000):
        """The line once it starts with start, or as it stands at the timeout, for the check to fail on."""
        try:
            page.wait_for_function("(s) => document.getElementById('status').textContent.startsWith(s)", arg=start, timeout=timeout)
        except TimeoutError:
            pass
        return status(page)

    def on_buttons(page):
        return page.evaluate("() => [...document.querySelectorAll('#actions button')].filter((b) => !b.disabled).map((b) => b.textContent)")

    # ---- refused ----
    for name, stick in [("refused, following", A), ("refused, searching", "")]:
        page = open_page(name, "window.__broker.suback = 0x80;", stick=stick)
        text = wait_status(page, REFUSED)
        opened = page.locator("#loginBox").get_attribute("open") is not None
        time.sleep(6)  # past the 2 s search and the 5 s reconnect
        sockets = page.evaluate("() => window.__broker.sockets.length")
        check(text.startswith(REFUSED) and status(page) == text and opened and sockets == 1,
              f"{name}: a SUBACK of 128 says so, opens the login, and stops", (status(page), opened, sockets))
        close(page, name)

    page = open_page("granted", retained={f"tama/{A}/online": "0"})
    check(wait_status(page, "The Stick is offline") == "The Stick is offline and hasn't sent its pet yet.",
          "granted: the retained flag arrives and the line follows it", status(page))
    close(page, "granted")

    page = open_page("drop before SUBACK", "window.__broker.answerSub = false;")
    wait_status(page, "Waiting for the Stick")
    page.evaluate("() => { window.__broker.refuse = true; window.__broker.sockets[0].drop(); }")
    text = wait_status(page, "Lost the broker")
    time.sleep(0.5)
    check(not status(page).startswith(REFUSED), "a socket that drops before its SUBACK: lost, not refused", status(page))
    close(page, "drop before SUBACK")

    # ---- relogin ----
    flags = {f"tama/{A}/online": "1", f"tama/{B}/online": "1"}
    page = open_page("relogin", stick=A, retained=flags)
    wait_status(page, "Waiting for the Stick")
    check(page.evaluate("() => link.online") == "1", "first login: the Stick's own flag", page.evaluate("() => link.online"))
    page.evaluate("() => { document.getElementById('loginBox').open = true; }")
    page.locator("#login input[name=stick]").fill("")
    page.locator("#login button", has_text="Connect").click()
    text = wait_status(page, "2 Sticks use this broker", 5000)
    check(page.evaluate("() => link.online") == "",
          "a new login with no id takes no flag through the last Stick's topics", page.evaluate("() => link.online"))
    close(page, "relogin")

    # ---- search drop ----
    page = open_page("search drop", stick="", retained={f"tama/{A}/online": "1"})
    wait_status(page, "Looking for your Stick")
    page.evaluate("() => { window.__broker.refuse = true; window.__broker.sockets[0].drop(); }")
    wait_status(page, "Lost the broker")
    time.sleep(2.5)
    check(status(page).startswith("Lost the broker"), "a drop during the search: still lost, no verdict", status(page))
    close(page, "search drop")

    # ---- no can, on the broker ----
    page = open_page("no can", retained={f"tama/{A}/online": "1", f"tama/{A}/state": json.dumps(pet())})
    wait_status(page, "Online.")
    check(on_buttons(page) == ["Feed", "Play"], "a state with can: its buttons on", on_buttons(page))
    page.evaluate("(p) => window.__send(p[0], p[1])", [f"tama/{A}/state", json.dumps(pet(can=None, full=33))])
    time.sleep(1.5)  # the page repaints each second
    stats = page.locator("#stats .num").all_text_contents()
    check(on_buttons(page) == [] and stats[0] == "33", "a state with no can: shown, every button off", (on_buttons(page), stats))
    page.evaluate("(p) => window.__send(p[0], p[1])", [f"tama/{A}/state", json.dumps(pet(can=["clean"]))])
    time.sleep(0.3)
    check(on_buttons(page) == ["Clean"], "the next state with can: its buttons on", on_buttons(page))
    close(page, "no can")

    # ---- on the Stick's own Wi-Fi ----
    local = browser.new_context(locale="en-US")
    local_errors = []
    served = {"body": pet()}

    def stick_http(route):
        path = route.request.url[len(LOCAL) - 1:].split("?")[0]
        if path == "/api/pet":
            return route.fulfill(status=200, content_type="application/json", body=json.dumps(served["body"]))
        if path in ("/", "/app.js"):
            name = "index.html" if path == "/" else "app.js"
            return route.fulfill(status=200, content_type="text/html" if path == "/" else "text/javascript",
                                 body=(ROOT / "data" / name).read_bytes())
        route.fulfill(status=404, body="not found")

    local.route(LOCAL + "**", stick_http)
    p = local.new_page()
    p.on("console", lambda m: m.type == "error" and local_errors.append(m.text))
    p.on("pageerror", lambda e: local_errors.append(str(e)))
    p.add_init_script(HTTP_FETCH)
    served["body"] = pet(can=None, full=33)
    p.goto(LOCAL)
    wait_status(p, "Updated")
    check(status(p).startswith("Updated") and on_buttons(p) == [] and p.locator("#stats .num").all_text_contents()[0] == "33",
          "http, a state with no can: shown, every button off", (status(p), on_buttons(p)))
    served["body"] = pet()

    p.evaluate("() => { window.__hang = true; }")  # the 3 s poll stays out of the way
    p.evaluate("""(pets) => {
      window.__replies.push({delay: 800, pet: pets[0]}, {delay: 0, pet: pets[1]});
      refresh();
      refresh();
    }""", [pet(full=10), pet(full=90)])
    time.sleep(1.2)
    full = p.locator("#stats .num").all_text_contents()[0]
    check(full == "90", "http overlap: the older reply, landing last, is dropped", full)
    p.evaluate("""(pets) => {
      window.__replies.push({delay: 800, fail: true}, {delay: 0, pet: pets[0]});
      refresh();
      refresh();
    }""", [pet(full=55)])
    time.sleep(1.2)
    full = p.locator("#stats .num").all_text_contents()[0]
    check(full == "55" and status(p).startswith("Updated"), "http overlap: an older failure, landing last, is dropped",
          (full, status(p)))
    check(not local_errors, "http: no console error", local_errors)
    local.close()

    for name, seen in problems.items():
        check(not seen, f"no console error or CSP refusal: {name}", seen)
    browser.close()

print(f"{passed} of {passed + failed} checks passed")
sys.exit(1 if failed else 0)

#!/usr/bin/env python3
"""Check the pet's page (data/index.html, data/app.js) in a real browser, against the real broker,
with this Mac playing the Stick (ARCHITECTURE.md section 14, 10c). No Stick and no home Wi-Fi needed.

Usage (outside the sandbox, from the repo root, with the venv from SKILL.md):
  .claude/page-venv/bin/python .claude/skills/verify-tamagotchi/scripts/page_check.py

It reads BROKER_HOST, STICK_USER, STICK_PASS, PHONE_USER and PHONE_PASS from .claude/online.env
(git-ignored) and never prints them: the transcript shows <host>, <id> and ******** in their place.

A fake Stick, a paho client with the stick login on TLS 8883, takes a random id and does what the
firmware does: a Will of retained "0" on tama/<id>/online, retained "1" there once connected, the
pet as retained JSON on tama/<id>/state with "at", and a persistent session that takes QoS 1 actions
on tama/<id>/action and answers each with a new state. Headless Chrome opens the page at its Pages
URL, https://joseph5105.github.io/Custom-Tamagotchi/, with Playwright serving the files from this
checkout, so the page runs from the real origin and its WebSocket goes to the real broker:
  - site: the three files the Pages workflow publishes stay under 150 KB gzipped, mqtt.min.js matches
    the workflow's pinned sha256, and none of the broker's secrets is in data/, web/ or .github/
  - page-finds-stick: with the Stick id left empty, the page finds the fake Stick by its online flag
  - page-shows-state: the stats, the stage, "Online", and the state's age from "at"
  - page-feed-reaches-stick: tapping Feed delivers {"action":"feed"} to the fake Stick within 3 s,
    the new state shows, and the buttons stay off for a scene's 1.5 s
  - page-remembers-login: after a reload, the login in localStorage connects with no typing
  - page-shows-offline: the fake Stick drops its socket, the broker sends its Will, the page says
    "Offline, last seen"
  - page-action-while-offline: Feed while offline says it waits for the check-in, and the fake Stick
    gets it when it connects again
  - every action the fake Stick takes must arrive at QoS 1, since a sleeping Stick's session keeps
    only QoS 1
  - page-relogin-race: with a second Stick's online flag planted, a login with no id starts a search,
    and a login with the id sent before the search ends stays "Online." after the search's 2 s
  - page-buttons-follow-link: on a second page whose WebSocket runs through Playwright, Play is
    tapped and the socket cut mid-hold; once the hold has ended every button is still off, and Feed
    comes back when the page reconnects
  - page-bad-login: a wrong password shows "refused"
  - page-local-http: from http://192.168.4.1 (served by Playwright with a fake /api/pet), the page
    uses HTTP: it shows the pet, posts Feed to /api/action, shows the setup form, and never loads
    mqtt.min.js or opens a WebSocket, with no console error (so no CSP refusal) there either
  - page-csp (11c): the page's Content Security Policy is in force (eval is refused) and sends no
    referrer, and page-console-clean shows it refused nothing the page needs on the Pages origin
  - page-framed (11c): another site's page that frames the page gets an empty frame, no buttons
Then it clears the fake Stick's retained topics and ends its session.

Transcript and screenshots: .claude/verify-evidence/page-check-<timestamp>.*, the login inputs
masked. Exit 0 = every check passed.
"""
import argparse, base64, gzip, hashlib, json, os, random, re, subprocess, sys, tempfile, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from online_check import ENV, Client, Fail, Log, check, firmware_root, read_env  # noqa: E402

from playwright.sync_api import sync_playwright  # noqa: E402

PAGES_URL = "https://joseph5105.github.io/Custom-Tamagotchi/"
LOCAL_URL = "http://192.168.4.1/"
SITE = {"index.html": "data/index.html", "app.js": "data/app.js", "mqtt.min.js": "web/mqtt.min.js"}
WORKFLOW = ".github/workflows/pages.yml"
SITE_GZIP_MAX = 150 * 1024
TAP_MAX_S = 3
SCENE_S = 1.5
GIVE_UP_S = 4    # app.js's GIVE_UP_MS: the longest a tap holds the buttons
FIND_S = 2       # app.js's FIND_MS: how long the page looks for its Stick
ID_CHARS = "abcdefghijkmnpqrstuvwxyz23456789"  # net.cpp's PASSWORD_CHARS
PET = {"stage": "Child", "form": "Child", "full": 42, "happy": 70, "hyg": 88, "energy": 61, "poops": 1,
       "asleep": False, "sick": False, "age": 1500, "mistakes": 2, "last": 0,
       "can": ["feed", "snack", "play", "clean", "sleep"]}


def stick_clock():
    """The Stick's clock: local time counted as Unix seconds."""
    return int(time.time() + time.localtime().tm_gmtoff)


class FakeStick:
    def __init__(self, log, env, root, sid):
        self.log, self.env, self.root, self.sid = log, env, root, sid
        self.base = f"tama/{sid}"
        self.pet = dict(PET)
        self.c = None

    def up(self, publish=True):
        self.c = Client(self.log, self.env, "stick", f"tama-{self.sid}", clean=False, cafile=self.root,
                        keepalive=10, will=f"{self.base}/online")
        check(self.c.up() == "Success", "the fake Stick's login")
        self.c.sub(f"{self.base}/action")
        if publish:
            self.c.pub(f"{self.base}/online", "1", retain=True)
            self.publish()

    def publish(self, at=None):
        self.pet["last"] = stick_clock()
        self.c.pub(f"{self.base}/state", json.dumps({**self.pet, "at": at or stick_clock()}), retain=True)

    def take(self, timeout, answer=True):
        """Waits for an action, checks it came at QoS 1, applies Feed as petApply does (+25 fullness),
        and publishes the new state unless answer is False."""
        m = self.c.wait_for(lambda m: m[0] == f"{self.base}/action", timeout)
        if m:
            self.c.got.remove(m)
            check(m[4] == 1, f"{m[1]} came at QoS {m[4]}: a sleeping Stick's session keeps only QoS 1")
            if answer:
                if json.loads(m[1]) == {"action": "feed"}:
                    self.pet["full"] = min(100, self.pet["full"] + 25)
                self.publish()
        return m

    def clear(self):
        c = Client(self.log, self.env, "stick", f"tama-{self.sid}", clean=True, cafile=self.root)  # ends the session
        if c.up() == "Success":
            for t in ("state", "online"):
                c.pub(f"{self.base}/{t}", b"", retain=True)
            c.down()


def site_checks(env):
    total = 0
    for served, path in SITE.items():
        total += len(gzip.compress(open(path, "rb").read(), 9))
    pinned = re.search(r"MQTT_JS_SHA256:\s*([0-9a-f]{64})", open(WORKFLOW).read())
    actual = hashlib.sha256(open(SITE["mqtt.min.js"], "rb").read()).hexdigest()
    check(pinned and pinned[1] == actual, f"web/mqtt.min.js sha256 {actual} is not the workflow's pin")
    check(total < SITE_GZIP_MAX, f"the site is {total} B gzipped, over {SITE_GZIP_MAX}")
    secrets = [env["BROKER_HOST"], env["BROKER_HOST"].split(".")[0], env["STICK_PASS"], env["PHONE_PASS"]]
    tracked = subprocess.run(["git", "ls-files", "data", "web", ".github"], capture_output=True, text=True).stdout.split()
    leaks = [f for f in tracked if any(s.encode() in open(f, "rb").read() for s in secrets)]
    check(not leaks, f"a broker secret is in {leaks}")
    html = open(SITE["index.html"]).read()
    style = re.search(r"<style>(.*?)</style>", html, re.S)[1]
    digest = base64.b64encode(hashlib.sha256(style.encode()).digest()).decode()
    check(f"'sha256-{digest}'" in html, f"the CSP's style-src hash isn't the <style>'s, sha256-{digest}")
    return f"style hash in the CSP, {total} B gzipped (bar {SITE_GZIP_MAX}), mqtt.min.js {actual[:12]}… pinned, no secret in {len(tracked)} files"


def first_stat(page, want, timeout_s=5):
    """Waits for the first stat to read `want`. Polls from here: wait_for_function evaluates a string,
    which the page's CSP refuses."""
    nums = page.locator(".stat .num")
    end = time.time() + timeout_s
    while time.time() < end:
        if nums.count() and nums.first.text_content() == want:
            return
        time.sleep(0.05)
    raise Fail(f"the first stat never read {want}")


def serve_site(route):
    name = route.request.url.split("?")[0].rsplit("/", 1)[-1] or "index.html"
    if name not in SITE:
        return route.fulfill(status=404, body="not found")
    types = {"html": "text/html; charset=utf-8", "js": "text/javascript; charset=utf-8"}
    route.fulfill(status=200, content_type=types[name.rsplit(".", 1)[-1]], body=open(SITE[name], "rb").read())


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--env", default=ENV)
    args = ap.parse_args()
    env = read_env(args.env)
    os.makedirs(".claude/verify-evidence", exist_ok=True)
    stem = time.strftime(".claude/verify-evidence/page-check-%Y%m%d-%H%M%S")
    log = Log(stem + ".log", env)
    git = subprocess.run(["git", "rev-parse", "--short", "HEAD"], capture_output=True, text=True).stdout.strip()
    dirty = "-dirty" if subprocess.run(["git", "status", "--porcelain"], capture_output=True, text=True).stdout else ""
    log.note("--", f"git {git}{dirty}, page at {PAGES_URL} served from this checkout")
    results = []

    def run(name, fn):
        try:
            results.append((name, "PASS", fn() or ""))
        except Fail as e:
            results.append((name, "FAIL", str(e)))
        except Exception as e:  # a browser or broker error is a failed check, with its type and message
            results.append((name, "FAIL", f"{type(e).__name__}: {e}"))
        log.note("==", f"{results[-1][1]} {name} {results[-1][2]}")

    run("site", lambda: site_checks(env))
    sid = "".join(random.choice(ID_CHARS) for _ in range(8))
    log.note("--", f"fake Stick id {sid}")

    with tempfile.TemporaryDirectory() as tmp, sync_playwright() as pw:
        root = firmware_root(tmp)
        stick = FakeStick(log, env, root, sid)
        try:
            browser = pw.chromium.launch(channel="chrome", headless=True)
        except Exception:
            browser = pw.chromium.launch(headless=True)
        log.note("--", f"browser {browser.browser_type.name} {browser.version}")
        ctx = browser.new_context(viewport={"width": 420, "height": 900})
        ctx.route(PAGES_URL + "**", serve_site)
        page = ctx.new_page()
        errors = []
        page.on("console", lambda m: m.type == "error" and errors.append(m.text))
        page.on("pageerror", lambda e: errors.append(str(e)))
        status = page.locator("#status")

        def status_has(text, timeout_s, where=status):
            end = time.time() + timeout_s
            while time.time() < end:
                if text in where.text_content():
                    return time.time()
                time.sleep(0.05)
            raise Fail(f"status never read {text!r}: {where.text_content()!r}")

        def stats():
            return {row.evaluate("r => r.firstChild.textContent"): int(row.locator(".num").text_content())
                    for row in page.locator(".stat").all()}

        def shoot(name):
            page.screenshot(path=f"{stem}-{name}.png", full_page=True, mask=[page.locator("#login input:visible")])
            log.note("--", f"screenshot {stem}-{name}.png, login inputs masked")

        try:
            stick.up()
            stick.publish(at=stick_clock() - 125)  # a state 2 min old

            def finds_stick():
                page.goto(PAGES_URL)
                check(page.locator("#setupBox").is_hidden(), "the Pages page shows the Stick's setup form")
                check(page.locator("#loginBox").is_visible(), "the Pages page shows no broker login")
                form = page.locator("#login")
                form.locator("[name=host]").fill(env["BROKER_HOST"])
                form.locator("[name=user]").fill(env["PHONE_USER"])
                form.locator("[name=pass]").fill(env["PHONE_PASS"])
                form.locator("[name=stick]").fill("")
                form.locator("button:not([type])").click()
                end = time.time() + 15
                while time.time() < end:
                    if form.locator("[name=stick]").input_value() == sid:
                        return "found it alone on the broker and filled it in"
                    if sid in status.text_content():
                        form.locator("[name=stick]").fill(sid)
                        form.locator("button:not([type])").click()
                        return f"listed it among several: {status.text_content()}"
                    time.sleep(0.1)
                raise Fail(f"never found {sid}: {status.text_content()!r}")

            def shows_state():
                status_has("Online. Updated 2 min ago.", 10)
                got = stats()
                want = {"Fullness": 42, "Happiness": 70, "Hygiene": 88, "Energy": 61}
                check(got == want, f"stats {got}, want {want}")
                check(page.locator("#stage").text_content() == "Child", f"stage {page.locator('#stage').text_content()}")
                check(page.locator("button", has_text="Feed").is_enabled(), "Feed is off though the pet takes it")
                check(page.locator("button", has_text="Wake").is_disabled(), "Wake is on though the pet is awake")
                shoot("online")
                return f"{got}, Child, status {status.text_content()!r}"

            def feed():
                tapped = time.time()
                page.locator("button", has_text="Feed").click()
                m = stick.take(TAP_MAX_S + 2)
                check(m, "the fake Stick got no action")
                tap_s = m[3] - tapped
                check(m[1] == '{"action":"feed"}', f"payload {m[1]!r}")
                check(tap_s <= TAP_MAX_S, f"tap to the Stick took {tap_s:.2f} s")
                end = time.time() + 5
                while time.time() < end and stats().get("Fullness") != 67:
                    time.sleep(0.05)
                shown_s = time.time() - tapped
                check(stats().get("Fullness") == 67, f"fullness after Feed {stats().get('Fullness')}")
                check(page.locator("button", has_text="Feed").is_disabled(), "Feed came back before the scene ended")
                feed_btn = page.locator("button", has_text="Feed")
                while time.time() < tapped + 6 and feed_btn.is_disabled():
                    time.sleep(0.02)
                back_s = time.time() - tapped
                check(SCENE_S <= back_s < 3, f"the buttons came back {back_s:.2f} s after the tap")
                return f"tap to the Stick {tap_s * 1000:.0f} ms (bar {TAP_MAX_S} s), new state shown at {shown_s * 1000:.0f} ms, buttons back at {back_s * 1000:.0f} ms"

            def remembers_login():
                saved = json.loads(page.evaluate("localStorage.getItem('tama-login')"))
                check(saved.get("stick") == sid and saved.get("host") == env["BROKER_HOST"], "localStorage lacks the login")
                page.reload()
                t = status_has("Online.", 10)
                check(page.locator("#loginBox").get_attribute("open") is None, "the login stayed open after a reload")
                check(stats().get("Fullness") == 67, "the reload shows another pet")
                return "connected from localStorage with no typing"

            def shows_offline():
                dropped = time.time()
                stick.c.drop()
                t = status_has("Offline, last seen", 25)
                shoot("offline")
                return f"{status.text_content()!r}, {t - dropped:.1f} s after the drop"

            def action_while_offline():
                page.locator("button", has_text="Feed").click()
                status_has("Feed waits for its check-in", 5)
                time.sleep(1)
                stick.up(publish=False)
                m = stick.take(8)
                check(m and m[1] == '{"action":"feed"}', f"the fake Stick never got the queued Feed: {stick.c.got}")
                stick.c.pub(f"{stick.base}/online", "1", retain=True)
                t = status_has("Online.", 10)
                check(stats().get("Fullness") == 92, f"fullness after the queued Feed {stats().get('Fullness')}")
                return "queued while away, delivered when the fake Stick came back, then shown"

            def csp():
                policy = page.locator("meta[http-equiv=Content-Security-Policy]").get_attribute("content")
                check(policy and "default-src 'none'" in policy, f"policy {policy!r}")
                # Playwright's own evaluate skips the CSP, but a script element it adds doesn't.
                ran = page.evaluate("""() => { const s = document.createElement('script');
                    s.textContent = 'window.cspLeak = 1'; document.head.append(s); return window.cspLeak === 1 }""")
                check(not ran, "an inline script ran, so the CSP isn't in force")
                referrer = page.locator("meta[name=referrer]").get_attribute("content")
                check(referrer == "no-referrer", f"referrer {referrer!r}")
                return f"in force (an inline script was refused), referrer {referrer}"

            run("page-finds-stick", finds_stick)
            run("page-shows-state", shows_state)
            run("page-feed-reaches-stick", feed)
            run("page-remembers-login", remembers_login)
            run("page-shows-offline", shows_offline)
            run("page-action-while-offline", action_while_offline)
            run("page-console-clean", lambda: check(not errors, f"console errors: {errors}") or "no console errors")
            run("page-csp", csp)  # after console-clean, since the refusal it provokes logs an error
            ctx.close()

            def bad_login():
                bad = browser.new_context()
                bad.route(PAGES_URL + "**", serve_site)
                p = bad.new_page()
                p.goto(PAGES_URL)
                p.locator("#login [name=host]").fill(env["BROKER_HOST"])
                p.locator("#login [name=user]").fill(env["PHONE_USER"])
                p.locator("#login [name=pass]").fill("wrong-" + sid)
                p.locator("#login [name=stick]").fill(sid)
                p.locator("#login button:not([type])").click()
                end = time.time() + 15
                while time.time() < end and "refused" not in p.locator("#status").text_content():
                    time.sleep(0.1)
                text = p.locator("#status").text_content()
                bad.close()
                check("refused" in text, f"status {text!r}")
                return repr(text)

            def framed():
                evil = browser.new_context()
                evil.route(PAGES_URL + "**", serve_site)
                evil.route("https://evil.example/**", lambda r: r.fulfill(
                    status=200, content_type="text/html",
                    body=f'<iframe src="{PAGES_URL}" width=420 height=800></iframe>'))
                p = evil.new_page()
                p.goto("https://evil.example/")
                time.sleep(2)
                where = p.url
                frame = next((f for f in p.frames if f.url.startswith(PAGES_URL)), None)
                buttons = frame.evaluate("document.querySelectorAll('button').length") if frame else 0
                kids = frame.evaluate("document.body.children.length") if frame else 0
                evil.close()
                if where.startswith(PAGES_URL):
                    return "the page took over the top window"
                check(frame and buttons == 0 and kids == 0, f"{buttons} buttons, {kids} elements in the frame")
                return f"top stays {where} (the browser refused the frame's navigation), frame empty"

            def local_http():
                local = browser.new_context()
                posts, loaded, sockets = [], [], []
                pet = {**PET, "full": 33}

                def stick_http(route):
                    path = route.request.url[len(LOCAL_URL) - 1:].split("?")[0]
                    loaded.append(path)
                    if path == "/api/pet":
                        return route.fulfill(status=200, content_type="application/json", body=json.dumps(pet))
                    if path == "/api/action" and route.request.method == "POST":
                        posts.append(route.request.post_data)
                        pet["full"] = 58
                        return route.fulfill(status=202, content_type="application/json", body='{"queued":true}')
                    if path in ("/", "/app.js"):
                        return serve_site(route)
                    route.fulfill(status=404, body="not found")

                local.route(LOCAL_URL + "**", stick_http)
                p = local.new_page()
                local_errors = []
                p.on("console", lambda m: m.type == "error" and local_errors.append(m.text))
                p.on("websocket", lambda ws: sockets.append(ws.url))
                p.goto(LOCAL_URL)
                first_stat(p, "33")
                check(p.locator("#setupBox").is_visible(), "the Stick's page hides its setup form")
                check(p.locator("#loginBox").is_hidden(), "the Stick's page shows the broker login")
                p.locator("button", has_text="Feed").click()
                first_stat(p, "58")
                local.close()
                check(posts == ['{"action":"feed"}'], f"POST bodies {posts}")
                check("/mqtt.min.js" not in loaded and not sockets, f"loaded {loaded}, sockets {sockets}")
                check(not local_errors, f"console errors: {local_errors}")
                return f"HTTP only: {sorted(set(loaded))}, POST {posts[0]}, no WebSocket"

            # A second page whose broker socket passes through Playwright, so a check can cut it.
            cut = {"sockets": [], "blocked": False}
            ctx2 = browser.new_context()
            ctx2.route(PAGES_URL + "**", serve_site)
            p2 = ctx2.new_page()
            p2_status = p2.locator("#status")

            def through(ws):
                if cut["blocked"]:
                    return ws.close()
                cut["sockets"].append((ws, ws.connect_to_server()))

            p2.route_web_socket(re.compile(r"^wss://.*/mqtt$"), through)

            def log_in(stick_id):
                form = p2.locator("#login")
                if not form.locator("[name=host]").is_visible():
                    p2.locator("#loginBox summary").click()
                form.locator("[name=host]").fill(env["BROKER_HOST"])
                form.locator("[name=user]").fill(env["PHONE_USER"])
                form.locator("[name=pass]").fill(env["PHONE_PASS"])
                form.locator("[name=stick]").fill(stick_id)
                form.locator("button:not([type])").click()

            def relogin_race():
                other = "".join(random.choice(ID_CHARS) for _ in range(8))
                stick.c.pub(f"tama/{other}/online", "1", retain=True)  # so a search finds two Sticks
                try:
                    p2.goto(PAGES_URL)
                    log_in("")
                    looked = status_has("Looking for your Stick", 10, p2_status)
                    log_in(sid)
                    online_s = status_has("Online.", 10, p2_status) - looked
                    check(online_s < FIND_S, f"the second login took {online_s:.2f} s, past the first search's end")
                    time.sleep(max(0, looked + FIND_S + 1 - time.time()))
                    text = p2_status.text_content()
                    check(text.startswith("Online."), f"the first login's search overrode the second: {text!r}")
                    check(p2.locator("button", has_text="Feed").is_enabled(), "Feed is off on the second login")
                finally:
                    stick.c.pub(f"tama/{other}/online", b"", retain=True)
                return f"online {online_s * 1000:.0f} ms after the re-login, still {text!r} {FIND_S + 1} s after the first search began"

            def buttons_follow_link():
                tapped = time.time()
                p2.locator("button", has_text="Play").click()
                m = stick.take(TAP_MAX_S + 2, answer=False)  # no new state, so the hold lasts GIVE_UP_S
                check(m and m[1] == '{"action":"play"}', f"the fake Stick got {m}")
                time.sleep(0.3)  # the PUBACK reaches the page
                cut["blocked"] = True
                for ws, server in cut["sockets"]:
                    ws.close()
                    server.close()
                status_has("Lost the broker", 5, p2_status)
                time.sleep(max(0, tapped + GIVE_UP_S + 1 - time.time()))
                live = [b.text_content() for b in p2.locator("#actions button").all() if b.is_enabled()]
                check(not live, f"{live} look tappable {GIVE_UP_S + 1} s after the tap, with the broker gone")
                cut["blocked"] = False
                back = status_has("Online.", 15, p2_status)
                check(p2.locator("button", has_text="Feed").is_enabled(), "Feed stayed off after the broker came back")
                return f"all buttons off {GIVE_UP_S + 1} s after the tap while cut, Feed back {back - tapped:.1f} s after the tap"

            run("page-relogin-race", relogin_race)
            run("page-buttons-follow-link", buttons_follow_link)
            ctx2.close()
            run("page-bad-login", bad_login)
            run("page-local-http", local_http)
            run("page-framed", framed)
        finally:
            stick.clear()
            browser.close()

    passed = sum(v == "PASS" for _, v, _ in results)
    log.note("==", f"{passed} of {len(results)} checks passed")
    text = open(stem + ".log").read()
    secrets = [env["BROKER_HOST"].split(".")[0], env["STICK_PASS"], env["PHONE_PASS"]]
    check(not any(s in text for s in secrets), "a secret reached the transcript")
    print(f"evidence: {stem}.log")
    return 0 if results and all(v == "PASS" for _, v, _ in results) else 1


if __name__ == "__main__":
    sys.exit(main())

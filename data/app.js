// The Tamagotchi companion page. One page, two ways to reach the pet (ARCHITECTURE.md section 14).
// Served by the Stick at 192.168.4.1, it polls the Stick over HTTP. Served anywhere else, as from
// GitHub Pages, it reaches the Stick through the MQTT broker, with a login kept in this browser.

// Another site may not frame the page to trick a tap (ARCHITECTURE.md section 15, row 6). A CSP in a
// <meta> can't say frame-ancestors, so a framed page empties itself, asks to be the top page, and stops.
if (window.top !== window.self) {
  document.body.replaceChildren();
  try {
    window.top.location = location.href;
  } catch {}
  throw new Error("framed by another page");
}

const STICK_HOST = "192.168.4.1";
const POLL_MS = 3000;
const NEED_BELOW = 25;  // a stat under this needs care, as on the Stick's screen
const ACTIONS = [["feed", "Feed"], ["snack", "Snack"], ["play", "Play"], ["clean", "Clean"],
                 ["sleep", "Sleep"], ["wake", "Wake"], ["medicine", "Medicine"]];
const STATS = [["full", "Fullness"], ["happy", "Happiness"], ["hyg", "Hygiene"], ["energy", "Energy"]];

const SCENE_MS = 1500;    // the longest action scene. The Stick queues 4 actions and plays one at a time
const GIVE_UP_MS = 4000;  // a sleeping Stick sends no state, so the buttons come back after this

const $ = (id) => document.getElementById(id);
const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));
const buttons = {};
let can = [];           // the actions the pet takes now, from its last state
let holding = false;    // a tap's scene is still playing
let canSend = () => true;  // the transport can deliver a tap now
let stateShown = () => {};

function age(minutes) {
  const days = Math.floor(minutes / 1440), hours = Math.floor(minutes / 60) % 24;
  return days ? `${days} d ${hours} h old` : hours ? `${hours} h ${minutes % 60} min old` : `${minutes} min old`;
}

function updateButtons() {
  for (const [key] of ACTIONS) buttons[key].disabled = holding || !canSend() || !can.includes(key);
}

// After a tap, wait for the Stick's next state and a scene's length, so taps never pile up in its
// queue faster than its scenes drain it.
async function holdButtons() {
  holding = true;
  updateButtons();
  const nextState = new Promise((resolve) => { stateShown = resolve; });
  await Promise.race([Promise.all([nextState, sleep(SCENE_MS)]), sleep(GIVE_UP_MS)]);
  holding = false;
  updateButtons();
}

function show(pet) {
  $("look").textContent = pet.form === "Egg" ? "🥚" : pet.asleep ? "😴" : pet.sick ? "🤒" : "🐱";
  $("stage").textContent = pet.form === pet.stage ? pet.stage : `${pet.stage} (${pet.form})`;
  $("age").textContent = age(pet.age);
  $("stats").replaceChildren(...STATS.map(([key, label]) => {
    const row = document.createElement("div"), bar = document.createElement("div");
    const fill = document.createElement("i"), num = document.createElement("span");
    row.className = "stat";
    bar.className = "bar";
    fill.style.width = `${pet[key]}%`;
    if (pet[key] < NEED_BELOW) fill.className = "low";
    num.className = "num";
    num.textContent = pet[key];
    bar.append(fill);
    row.append(label, bar, num);
    return row;
  }));
  const notes = [];
  if (pet.stage === "Egg") notes.push("It hatches 5 minutes after its first button press.");
  if (pet.asleep) notes.push("Asleep.");
  if (pet.sick) notes.push("Sick: give it medicine.");
  if (pet.poops) notes.push(`${pet.poops} poop${pet.poops > 1 ? "s" : ""}.`);
  notes.push(`Care mistakes: ${pet.mistakes}`);
  $("notes").textContent = notes.join(" ");
  can = pet.can;
  stateShown();
  updateButtons();
}

// ---- On the Stick's own Wi-Fi: HTTP ----

async function refresh() {
  try {
    const reply = await fetch("/api/pet", {cache: "no-store"});
    if (!reply.ok) throw new Error(reply.status);
    show(await reply.json());
    $("status").textContent = `Updated ${new Date().toLocaleTimeString()}`;
  } catch {
    $("status").textContent = "Can't reach the Stick. Is its Wi-Fi on, and is this phone joined to it?";
  }
}

async function postAction(key) {
  holdButtons();
  try {
    const reply = await fetch("/api/action", {
      method: "POST", headers: {"Content-Type": "application/json"}, body: JSON.stringify({action: key})});
    if (!reply.ok) $("status").textContent = `The Stick said ${reply.status}`;
  } catch {
    $("status").textContent = "Can't reach the Stick.";
  }
  setTimeout(refresh, 300);  // the Stick applies the action on its next loop
}

const SETUP_BODY_MAX = 935;  // include/web_api.h
const POSIX_TZ_BY_IANA_ZONE = {
  "America/Los_Angeles": "PST8PDT,M3.2.0,M11.1.0", "America/Denver": "MST7MDT,M3.2.0,M11.1.0",
  "America/Phoenix": "MST7", "America/Chicago": "CST6CDT,M3.2.0,M11.1.0",
  "America/New_York": "EST5EDT,M3.2.0,M11.1.0", "America/Anchorage": "AKST9AKDT,M3.2.0,M11.1.0",
  "Pacific/Honolulu": "HST10", "Europe/London": "GMT0BST,M3.5.0/1,M10.5.0",
  "Europe/Paris": "CET-1CEST,M3.5.0,M10.5.0/3", "Europe/Berlin": "CET-1CEST,M3.5.0,M10.5.0/3",
  "Asia/Kolkata": "IST-5:30", "Asia/Tokyo": "JST-9", "Australia/Sydney": "AEST-10AEDT,M10.1.0,M4.1.0/3",
  "UTC": "UTC0"};

function setupForm() {
  const form = $("setup");
  for (const [zone, tz] of Object.entries(POSIX_TZ_BY_IANA_ZONE)) {
    const option = document.createElement("option");
    option.value = tz;
    option.label = zone;
    $("zones").append(option);
  }
  form.tz.value = POSIX_TZ_BY_IANA_ZONE[Intl.DateTimeFormat().resolvedOptions().timeZone] ?? "";
  form.onsubmit = async (event) => {
    event.preventDefault();
    const body = new URLSearchParams(new FormData(form)).toString();
    if (body.length > SETUP_BODY_MAX) {
      $("setupStatus").textContent = `Too long for the Stick by ${body.length - SETUP_BODY_MAX} bytes. Shorten a field.`;
      return;
    }
    try {
      // X-Tama tells the Stick this came from its own page: another site's page can't send it.
      const reply = await fetch("/api/setup", {
        method: "POST", headers: {"X-Tama": "1"}, body: new URLSearchParams(body)});
      const answer = await reply.json();
      if (reply.ok) {
        form.pass.value = form.key.value = "";
        $("setupStatus").textContent = "Press A on the Stick to save. Then, on the Stick, set Net to Online.";
      } else if (reply.status === 409) {
        $("setupStatus").textContent = "The Stick is still asking about the last setup. Answer it on the Stick first.";
      } else {
        $("setupStatus").textContent = `Not saved: ${[answer.field, answer.error].filter(Boolean).join(" ")}.`;
      }
    } catch {
      $("setupStatus").textContent = "Can't reach the Stick.";
    }
  };
}

function startHttp() {
  $("setupBox").hidden = false;
  setupForm();
  refresh();
  setInterval(refresh, POLL_MS);
  return postAction;
}

// ---- Anywhere else: MQTT over secure WebSocket ----

const LOGIN_KEY = "tama-login";  // {host, user, pass, stick}, in this browser's localStorage only
const STICK_ID = /^[a-km-np-z2-9]{8}$/;  // the Stick's 8 characters, from net.cpp's PASSWORD_CHARS
const FIND_MS = 2000;     // retained online flags all arrive within this after subscribing

// What the page knows about the broker and the Stick. status() and firmwareRow() read only this.
const link = {
  phase: "login",       // login | connecting | finding | up | refused | lost | stopped
  online: "",           // the online flag: "1", "0", or "" before it arrives
  at: 0,                // the last state's "at": the Stick's clock, local time as Unix seconds
  note: "",             // the last action's outcome, until the next state
  problem: "",
  fw: 0, fwnew: 0, fwfail: 0,  // the last state's firmware: running, found by its last check, rolled back
  install: null,        // {version, step, retry, at} while Install runs, step a key of INSTALL_STEPS
  fwNote: "",           // why the last Install failed, until the next
};

// ---- Firmware: the newest signed release on Pages, and Install (ARCHITECTURE.md section 16) ----

// The Stick installs only a version its own last check found, so Install asks it to check first,
// unless its state already says it found that one. Then the Stick restarts, downloads, and
// restarts into the new firmware, or back into the old one. Try again is Install for a version that
// didn't start (fwfail): its install command says "retry", or the Stick refuses it.
// Each step: what the page sends, what the row says, how long it waits, and what it says after.
const INSTALLING = (v) => `Installing ${v}. The Stick restarts, downloads it, and restarts again, in about a minute.`;
const INSTALL_STEPS = {
  check: {command: () => ({cmd: "check"}),
          waitMs: 90000,  // a check waits for the Stick's screen to dim, 30 s after a press
          say: (v) => `Asking the Stick to fetch ${v}…`,
          late: (v) => `The Stick couldn't fetch ${v}. Try again in a minute.`},
  start: {command: (version, retry) => ({cmd: "install", version, ...(retry && {retry: true})}),
          waitMs: 30000,  // the Stick restarts at once, or refuses
          say: INSTALLING,
          late: () => "The Stick didn't start the install. It needs 50 % battery or USB power, and allows one try a minute."},
  restart: {waitMs: 300000,  // a download is under a minute, and the broker seconds after the restart
            say: INSTALLING,
            late: (v) => `No word from the Stick since it restarted for ${v}.`},
};

// The newest release on Pages, from fw/manifest.json: a version, 0 for none published,
// undefined while it loads, null if it couldn't be read.
let published;
const versionName = (v) => `${Math.floor(v / 10000)}.${Math.floor(v / 100) % 100}.${v % 100}`;
const firmwareOffer = () => Math.max(published || 0, link.fwnew);

function loadManifest() {
  fetch("fw/manifest.json", {cache: "no-store"})
    .then((reply) => reply.status === 404 ? {version: 0} : reply.ok ? reply.json() : Promise.reject())
    .then((m) => { published = Number.isInteger(m.version) && m.version >= 0 && m.version < 1e6 ? m.version : null; },
          () => { published = null; })
    .finally(paint);
}

// The Firmware row: its line, and the button's state ("" hidden, "on", or "off") and label.
function firmwareRow() {
  const offer = firmwareOffer(), name = versionName(offer), go = link.install;
  const row = (detail, button = "", label = "Install") => ({text: `Firmware ${versionName(link.fw)}. ${detail}`, button, label});
  if (go) return row(INSTALL_STEPS[go.step].say(versionName(go.version)));
  if (offer > link.fw) {
    const ready = link.phase === "up" && link.online === "1", failed = link.fwfail === offer;
    const news = failed ? `${name} didn't start, so the Stick went back.` : `Update ${name} available.`;
    const label = failed ? "Try again" : "Install";
    return row(`${link.fwNote}${news}${ready ? "" : ` ${label} when the Stick is online.`}`, ready ? "on" : "off", label);
  }
  if (published === undefined) return row("Checking for updates…");
  if (published === null) return row("Can't check for updates.");
  return row("Up to date.");
}

function paintFirmware() {
  $("firmware").hidden = !link.fw;
  if (!link.fw) return;
  const {text, button, label} = firmwareRow();
  $("fwText").textContent = text;
  $("install").textContent = label;
  $("install").hidden = !button;
  $("install").disabled = button !== "on";
}

const loadLogin = () => { try { return JSON.parse(localStorage.getItem(LOGIN_KEY)) ?? {}; } catch { return {}; } };

function ago(seconds) {
  const s = Math.max(0, Math.round(seconds));
  if (s < 10) return "just now";
  if (s < 60) return `${s} s ago`;
  if (s < 3600) return `${Math.floor(s / 60)} min ago`;
  if (s < 86400) return `${Math.floor(s / 3600)} h ago`;
  return `${Math.floor(s / 86400)} d ago`;
}

// The Stick counts local time as Unix seconds, so this assumes the phone is in the Stick's time zone.
const stickNow = () => Date.now() / 1000 - new Date().getTimezoneOffset() * 60;

function status() {
  switch (link.phase) {
    case "login": return "Enter the broker login below.";
    case "connecting": return "Connecting to the broker…";
    case "finding": return "Looking for your Stick on the broker…";
    case "refused": return `The broker refused this login: ${link.problem}. Check it below.`;
    case "lost": return `Lost the broker: ${link.problem}. Trying again…`;
    case "stopped": return link.problem;
  }
  if (!link.at) return link.online === "0" ? "The Stick is offline and hasn't sent its pet yet." : "Waiting for the Stick…";
  const seen = ago(stickNow() - link.at);
  const line = link.online === "1" ? `Online. Updated ${seen}.`
    : `Offline, last seen ${seen}. On battery it checks in once an hour and takes your actions then.`;
  return link.note ? `${line} ${link.note}` : line;
}

function paint() {
  $("status").textContent = status();
  paintFirmware();
  updateButtons();
}

function loadScript(src) {
  return new Promise((resolve, reject) => {
    const script = document.createElement("script");
    script.src = src;
    script.onload = resolve;
    script.onerror = () => reject(new Error(`can't load ${src}`));
    document.head.append(script);
  });
}

function loginForm(onLogin) {
  const form = $("login"), saved = loadLogin();
  $("loginBox").hidden = false;
  $("loginBox").open = !saved.host;
  for (const name of ["host", "user", "pass", "stick"]) if (saved[name]) form[name].value = saved[name];
  form.onsubmit = (event) => {
    event.preventDefault();
    const login = Object.fromEntries(new FormData(form));
    login.host = login.host.trim().replace(/^wss?:\/\//, "").replace(/[:/].*$/, "");
    login.stick = login.stick.trim();
    localStorage.setItem(LOGIN_KEY, JSON.stringify(login));
    $("loginBox").open = false;
    onLogin(login);
  };
  $("forget").onclick = () => {
    localStorage.removeItem(LOGIN_KEY);
    form.reset();
    location.reload();
  };
  if (saved.host) onLogin(saved);
}

function startMqtt() {
  let client = null, topics = null;
  canSend = () => link.phase === "up";

  function follow(id) {
    topics = {state: `tama/${id}/state`, action: `tama/${id}/action`, online: `tama/${id}/online`};
    client.subscribe([topics.state, topics.online], {qos: 1});
    link.phase = "up";
  }

  // With no id saved, the Stick's own retained online flag on tama/<id>/online names it.
  function find(login) {
    const finder = client, seen = new Set();
    link.phase = "finding";
    finder.subscribe("tama/+/online", {qos: 1});
    const onFlag = (topic) => {
      const id = topic.split("/")[1];
      if (topic.endsWith("/online") && STICK_ID.test(id)) seen.add(id);
    };
    finder.on("message", onFlag);
    setTimeout(() => {
      finder.removeListener("message", onFlag);
      if (finder !== client) return;  // a newer login replaced this connection
      finder.unsubscribe("tama/+/online");
      if (seen.size === 1) {
        login.stick = [...seen][0];
        $("login").stick.value = login.stick;
        localStorage.setItem(LOGIN_KEY, JSON.stringify(login));
        follow(login.stick);
      } else {
        link.phase = "stopped";
        link.problem = seen.size ? `${seen.size} Sticks use this broker (${[...seen].join(", ")}). Enter yours below.`
          : "No Stick has used this broker yet. Set the Stick's Net to Online, then connect again.";
        $("loginBox").open = true;
      }
      paint();
    }, FIND_MS);
  }

  function installStep(step, version, retry) {
    link.install = {version, step, retry, at: Date.now()};
    const command = INSTALL_STEPS[step].command?.(version, retry);
    if (!command) return;
    client.publish(topics.action, JSON.stringify(command), {qos: 1}, (err) => {
      if (!err) return;
      installEnd(`Not sent: ${err.message}. `);
      paint();
    });
  }

  function installEnd(note) {
    link.install = null;
    link.fwNote = note;
  }

  function installLate() {
    const go = link.install, step = go && INSTALL_STEPS[go.step];
    if (step && Date.now() - go.at > step.waitMs) installEnd(`${step.late(versionName(go.version))} `);
  }

  // Each state moves Install on: the check found the version, or the Stick came back from the restart.
  // A retry starts with fwfail at its version, so only a state after the restart says it failed again.
  function installWatch() {
    const go = link.install;
    if (!go) return;
    const failed = link.fwfail === go.version && (!go.retry || go.back);
    if (link.fw === go.version || failed) installEnd("");  // the row says which
    // A reconnect replays the retained state from before the restart, so wait for the Stick to be back.
    else if (go.step === "restart" && go.back) installEnd(`Couldn't install ${versionName(go.version)}. `);
    else if (go.step === "check" && link.fwnew === go.version) installStep("start", go.version, go.retry);
  }

  $("install").onclick = () => {
    const offer = firmwareOffer(), name = versionName(offer), retry = link.fwfail === offer;
    if (!confirm(retry ? `The Stick will restart to try ${name} again. Try again?`
                       : `The Stick will restart to install ${name}. Install?`)) return;
    link.fwNote = "";
    installStep(link.fwnew === offer ? "start" : "check", offer, retry);
    paint();
  };

  function connect(login) {
    if (client) client.end(true);
    Object.assign(link, {phase: "connecting", online: "", at: 0, note: "", problem: "",
                         fw: 0, fwnew: 0, fwfail: 0, install: null, fwNote: ""});
    paint();
    client = mqtt.connect(`wss://${login.host}:8084/mqtt`, {
      username: login.user, password: login.pass, protocolVersion: 4, clean: true,
      clientId: `tama-page-${Math.random().toString(16).slice(2, 10)}`,
      connectTimeout: 10000, reconnectPeriod: 5000});
    client.on("connect", () => {
      link.problem = "";
      if (STICK_ID.test(login.stick)) follow(login.stick); else find(login);
      paint();
    });
    client.on("message", (topic, payload) => {
      if (!topics) return;
      const text = payload.toString();
      if (topic === topics.online) {
        link.online = text;
        if (text === "0" && link.install?.step === "start") installStep("restart", link.install.version, link.install.retry);
        if (text === "1" && link.install?.step === "restart") link.install.back = true;
      }
      if (topic === topics.state && text) {
        try {
          const pet = JSON.parse(text);
          link.at = pet.at;
          link.note = "";
          Object.assign(link, {fw: pet.fw || 0, fwnew: pet.fwnew || 0, fwfail: pet.fwfail || 0});
          installWatch();
          show(pet);
        } catch { /* a state that isn't JSON leaves the page as it was */ }
      }
      paint();
    });
    client.on("error", (err) => {
      link.problem = err.message;
      if (err.code === 4 || err.code === 5) {  // MQTT 3.1.1 CONNACK: bad user name or password, not authorized
        link.phase = "refused";
        client.end(true);
        $("loginBox").open = true;
      }
      paint();
    });
    client.on("offline", () => {
      if (link.phase !== "refused") link.phase = "lost";
      link.problem ||= "no connection";
      paint();
    });
  }

  loadScript("mqtt.min.js").then(() => loginForm(connect), (err) => {
    Object.assign(link, {phase: "stopped", problem: `${err.message}. Reload to try again.`});
  });
  loadManifest();
  paint();
  setInterval(() => {
    installLate();
    paint();
  }, 1000);

  return (key) => {
    if (link.phase !== "up") return;
    holdButtons();
    client.publish(topics.action, JSON.stringify({action: key}), {qos: 1}, (err) => {
      link.note = err ? `Not sent: ${err.message}.` : link.online === "1" ? "" : `${LABELS[key]} waits for its check-in.`;
      paint();
    });
  };
}

const LABELS = Object.fromEntries(ACTIONS);
for (const [key, label] of ACTIONS) {
  const b = document.createElement("button");
  b.textContent = label;
  b.disabled = true;
  b.onclick = () => act(key);
  buttons[key] = b;
  $("actions").append(b);
}
const act = location.hostname === STICK_HOST ? startHttp() : startMqtt();

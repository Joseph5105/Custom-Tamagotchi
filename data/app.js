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
  can = Array.isArray(pet.can) ? pet.can : [];
  stateShown();
  updateButtons();
}

// ---- Voice clips (ARCHITECTURE.md section 17): tools/voice_encode.py's codec, step for step ----
// encode() must give the bytes voice_encode.encode() gives for the same samples, and decode() the
// samples the Stick plays (include/adpcm.h). voice_page_check.py compares them.

const VOICE_RATE = 12000;               // Hz, picked by ear on the SPK2 Hat (Notes from 15a)
const VOICE_CLIP_MAX = 64 * 1024 - 32;  // the Stick's voice region, less its slot header
const CLIP_HEADER = 12, BLOCK_BYTES = 256, BLOCK_SAMPLES = 1 + (BLOCK_BYTES - 4) * 2;  // 505
const PEAK = 32767 * 10 ** (-1 / 20);  // -1 dBFS
const STEPS = [
  7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88,
  97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
  724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660,
  4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818,
  18500, 20350, 22385, 24623, 27086, 29794, 32767];
const INDEX_STEP = [-1, -1, -1, -1, 2, 4, 6, 8];

function clip_bytes(samples) {
  const last = samples % BLOCK_SAMPLES;
  return CLIP_HEADER + (samples - last) / BLOCK_SAMPLES * BLOCK_BYTES + (last ? 4 + (last >> 1) : 0);
}

// The most samples whose clip fits the voice region: 129,192, so 10.77 s at 12 kHz.
const VOICE_SAMPLES_MAX = (() => {
  let n = 2 * VOICE_CLIP_MAX;
  while (clip_bytes(n) > VOICE_CLIP_MAX) n--;
  return n;
})();

// The decoder's step, as src/adpcm.cpp's nextSample(): adds and shifts, then clamps.
function decode_nibble(predictor, index, nibble) {
  const step = STEPS[index];
  let diff = step >> 3;
  if (nibble & 4) diff += step;
  if (nibble & 2) diff += step >> 1;
  if (nibble & 1) diff += step >> 2;
  predictor = nibble & 8 ? predictor - diff : predictor + diff;
  return [Math.max(-32768, Math.min(32767, predictor)), Math.max(0, Math.min(88, index + INDEX_STEP[nibble & 7]))];
}

// The IMA reference encoder's choice: the sign, then step, step/2 and step/4 in turn.
function choose_nibble(predictor, index, sample) {
  let step = STEPS[index], diff = sample - predictor, nibble = diff < 0 ? 8 : 0;
  diff = Math.abs(diff);
  for (const bit of [4, 2, 1]) {
    if (diff >= step) {
      nibble |= bit;
      diff -= step;
    }
    step >>= 1;
  }
  return nibble;
}

// A clip of 16-bit samples: the header, then blocks whose step index carries from one to the next.
function encode(pcm, rate) {
  const out = new Uint8Array(clip_bytes(pcm.length)), view = new DataView(out.buffer);
  out.set([0x49, 0x4D, 0x41, 0x31]);  // "IMA1"
  view.setUint32(4, rate, true);
  view.setUint32(8, pcm.length, true);
  let index = 0;
  for (let at = 0, off = CLIP_HEADER; at < pcm.length; at += BLOCK_SAMPLES, off += BLOCK_BYTES) {
    let predictor = pcm[at];
    view.setInt16(off, predictor, true);
    out[off + 2] = index;
    for (let i = 1; i < Math.min(BLOCK_SAMPLES, pcm.length - at); i++) {
      const nibble = choose_nibble(predictor, index, pcm[at + i]);
      [predictor, index] = decode_nibble(predictor, index, nibble);
      out[off + 4 + ((i - 1) >> 1)] |= i & 1 ? nibble : nibble << 4;
    }
  }
  return out;
}

// [rate, samples] of a clip, as src/adpcm.cpp's clipDecodeBlock() gives them.
function decode(clip) {
  const view = new DataView(clip.buffer, clip.byteOffset, clip.byteLength);
  const rate = view.getUint32(4, true), pcm = new Int16Array(view.getUint32(8, true));
  for (let at = 0, off = CLIP_HEADER; at < pcm.length; at += BLOCK_SAMPLES, off += BLOCK_BYTES) {
    let predictor = view.getInt16(off, true), index = Math.min(clip[off + 2], 88);
    pcm[at] = predictor;
    for (let i = 1; i < Math.min(BLOCK_SAMPLES, pcm.length - at); i++) {
      const byte = clip[off + 4 + ((i - 1) >> 1)];
      [predictor, index] = decode_nibble(predictor, index, i & 1 ? byte & 15 : byte >> 4);
      pcm[at + i] = predictor;
    }
  }
  return [rate, pcm];
}

// The sum of a[j] (times b[at + j] when b is given) as Python's sum() adds floats since 3.12:
// Neumaier's compensated sum, in order.
function pysum(a, b, at) {
  let s = 0, c = 0;
  for (let j = 0; j < a.length; j++) {
    const v = b ? a[j] * b[at + j] : a[j], t = s + v;
    c += Math.abs(s) >= Math.abs(v) ? s - t + v : v - t + s;
    s = t;
  }
  return c && Number.isFinite(c) ? s + c : s;
}

// x at rate_out: a Blackman-windowed sinc, 8 zero crossings a side, cutoff 0.45 of the lower rate.
function resample(x, rate_in, rate_out) {
  if (rate_in === rate_out) return Float64Array.from(x);
  const fc = 0.45 * Math.min(rate_in, rate_out) / rate_in;  // in cycles per input sample
  const half = Math.ceil(8 / (2 * fc));
  const xp = new Float64Array(x.length + 2 * (half + 1));
  xp.set(x, half + 1);
  const tables = new Map();  // the taps for each fraction of an input sample, of which there are few
  const outs = x.length * rate_out, out = new Float64Array((outs - outs % rate_in) / rate_in);
  for (let n = 0; n < out.length; n++) {
    const rem = n * rate_in % rate_out, whole = (n * rate_in - rem) / rate_out;
    let taps = tables.get(rem);
    if (!taps) {
      const frac = rem / rate_out, raw = [];
      for (let k = -half + 1; k <= half; k++) {
        const t = k - frac;
        const w = 0.42 + 0.5 * Math.cos(Math.PI * t / half) + 0.08 * Math.cos(2 * Math.PI * t / half);
        raw.push((t === 0 ? 2 * fc : Math.sin(2 * Math.PI * fc * t) / (Math.PI * t)) * w);
      }
      const total = pysum(raw);
      taps = raw.map((v) => v / total);
      tables.set(rem, taps);
    }
    out[n] = pysum(taps, xp, whole + 2);
  }
  return out;
}

// x scaled so its peak is PEAK, rounded to 16-bit samples.
function to_pcm(x) {
  let peak = 0;
  for (const v of x) peak = Math.max(peak, Math.abs(v));
  const scale = peak ? PEAK / peak : 1;
  return Int16Array.from(x, (v) => Math.max(-32768, Math.min(32767, Math.floor(v * scale + 0.5))));
}

// The clip the Stick plays for mono samples at any rate: at most VOICE_SAMPLES_MAX of them.
function voiceClip(mono, rate) {
  return encode(to_pcm(resample(mono, rate, VOICE_RATE).subarray(0, VOICE_SAMPLES_MAX)), VOICE_RATE);
}

const CRC_TABLE = Array.from({length: 256}, (_, n) => {
  for (let k = 0; k < 8; k++) n = n & 1 ? 0xEDB88320 ^ (n >>> 1) : n >>> 1;
  return n;
});

function crc32(bytes) {  // zlib's
  let c = -1;
  for (const b of bytes) c = CRC_TABLE[(c ^ b) & 255] ^ (c >>> 8);
  return ~c >>> 0;
}

// A clip as MQTT messages for tama/<id>/msg, chunk 0 first. Each is a 12-byte header, little-endian
// (kind u8 2 for voice, count u8, index u16, id u32, crc32 u32 of the whole clip), then the clip's
// next 1,024 B, or the rest in the last.
function voiceChunks(clip, id) {
  const count = Math.ceil(clip.length / 1024), crc = crc32(clip);
  return Array.from({length: count}, (_, index) => {
    const body = clip.subarray(index * 1024, (index + 1) * 1024);
    const chunk = new Uint8Array(12 + body.length), view = new DataView(chunk.buffer);
    view.setUint8(0, 2);
    view.setUint8(1, count);
    view.setUint16(2, index, true);
    view.setUint32(4, id, true);
    view.setUint32(8, crc, true);
    chunk.set(body, 12);
    return chunk;
  });
}

// ---- On the Stick's own Wi-Fi: HTTP ----

// The poll and the refresh after a tap can overlap, so a reply older than the last one answered is dropped.
let polls = 0, answered = 0;

async function refresh() {
  const poll = ++polls;
  let pet = null;
  try {
    const reply = await fetch("/api/pet", {cache: "no-store"});
    if (!reply.ok) throw new Error(reply.status);
    pet = await reply.json();
  } catch {}
  if (poll < answered) return;
  answered = poll;
  if (!pet) {
    $("status").textContent = "Can't reach the Stick. Is its Wi-Fi on, and is this phone joined to it?";
    return;
  }
  show(pet);
  $("status").textContent = `Updated ${new Date().toLocaleTimeString()}`;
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
  $("voice").hidden = false;  // a plain http page may not use the microphone
  $("voiceLine").textContent = "Voice messages are recorded on the online page, not on the Stick's Wi-Fi.";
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
  stick: "",            // the Stick's id, once followed
  voice: 0, heard: 0,   // the last state's voice kept on the Stick, and that voice once she heard it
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

// ---- Voice messages: record, preview, send (ARCHITECTURE.md section 17, milestone 15) ----

const VOICE_KEY = "tama-voice";  // the last voice sent: {stick, id, sent, before, heard}, in this browser
const VOICE_MAX_MS = VOICE_SAMPLES_MAX / VOICE_RATE * 1000;
const VOICE_MIN_S = 0.5;
const DECODE_RATE = 48000;       // Opus's own rate, and 4 times VOICE_RATE
const SILENT_BELOW = 1 / 1024;   // a peak under -60 dBFS: the microphone gave nothing
const CLOCK = {weekday: "short", hour: "numeric", minute: "2-digit"};

// The composer is at one step, and each step shows its own buttons.
const VOICE_BUTTONS = {idle: ["record"], asking: [], recording: ["stop"], encoding: [],
                       ready: ["record", "preview", "send"], sending: []};
const voice = {step: "idle", note: "", clip: null, secs: 0, started: 0, stop: null, id: 0, acked: 0, count: 0};
let sentVoice = (() => { try { return JSON.parse(localStorage.getItem(VOICE_KEY)); } catch { return null; } })();
let audioOut = null, previewing = null;

function saveSent(sent) {
  sentVoice = sent;
  localStorage.setItem(VOICE_KEY, JSON.stringify(sent));
}

function voiceLine() {
  switch (voice.step) {
    case "asking": return "Waiting for the microphone…";
    case "recording": return `Recording… ${Math.max(0, Math.ceil((VOICE_MAX_MS - (Date.now() - voice.started)) / 1000))} s left.`;
    case "encoding": return "Getting it ready…";
    case "sending": return `Sending… ${voice.acked} of ${voice.count}`;
    case "ready": return voice.note || `${voice.secs.toFixed(1)} s recorded. Preview it, then Send.${
      canSend() ? "" : " Send works once the page reaches the broker."}`;
  }
  return voice.note || "Record a voice message. She hears it when she presses Listen on the Stick.";
}

// The last voice sent to this Stick: sent, delivered, heard, or replaced by another before she heard it.
function sentLine() {
  const s = sentVoice;
  if (!s || s.stick !== link.stick) return "";
  const sent = `Sent ${new Date(s.sent).toLocaleString([], CLOCK)}.`;
  if (s.heard) return `${sent} Heard ✓ by ${new Date(s.heard * 1000).toLocaleString([], {...CLOCK, timeZone: "UTC"})}, her time.`;
  if (link.voice === s.id) return `${sent} Delivered. She hears it when she presses Listen.`;
  if (link.voice && link.voice !== s.before) return `${sent} Replaced by another voice before she heard it.`;
  return `${sent} ${link.online === "1" ? "On its way to the Stick." : "It waits for the Stick's next check-in."}`;
}

function paintVoice() {
  $("voiceLine").textContent = voiceLine();
  $("voiceSent").textContent = sentLine();
  for (const name of ["record", "stop", "preview", "send"]) $(name).hidden = !VOICE_BUTTONS[voice.step].includes(name);
  $("record").textContent = voice.clip ? "Re-record" : "Record";
  $("send").disabled = !canSend();
}

async function startRecording() {
  previewing?.stop();
  voice.note = "";
  if (!navigator.mediaDevices?.getUserMedia || !window.MediaRecorder) {
    voice.note = "This browser can't record. Try a recent Safari or Chrome.";
    return paintVoice();
  }
  voice.step = "asking";
  paintVoice();
  let stream = null;
  try {
    stream = await navigator.mediaDevices.getUserMedia({audio: true});
    const recorder = new MediaRecorder(stream), parts = [];
    recorder.ondataavailable = (event) => parts.push(event.data);
    recorder.onstop = () => {
      for (const track of stream.getTracks()) track.stop();
      finishRecording(parts, recorder.mimeType, Date.now() - voice.started);
    };
    recorder.start();
    const timer = setInterval(() => Date.now() - voice.started >= VOICE_MAX_MS ? voice.stop() : paintVoice(), 200);
    voice.stop = () => {
      clearInterval(timer);
      voice.step = "encoding";
      paintVoice();
      recorder.stop();
    };
    Object.assign(voice, {step: "recording", clip: null, started: Date.now()});
  } catch (err) {
    for (const track of stream?.getTracks() ?? []) track.stop();  // the recorder failed, so free the microphone
    voice.step = voice.clip ? "ready" : "idle";
    voice.note = err.name === "NotAllowedError" ? "The microphone is blocked. Allow it for this page in the browser's settings, then Record again."
      : err.name === "NotFoundError" ? "No microphone found." : `Can't record: ${err.message}.`;
  }
  paintVoice();
}

// The recording as mono samples at DECODE_RATE.
async function recordedSamples(parts, type) {
  const audio = await new OfflineAudioContext(1, 1, DECODE_RATE).decodeAudioData(await new Blob(parts, {type}).arrayBuffer());
  const mono = new Float64Array(audio.length);
  for (let ch = 0; ch < audio.numberOfChannels; ch++) audio.getChannelData(ch).forEach((v, i) => { mono[i] += v; });
  return mono.map((v) => v / audio.numberOfChannels);
}

async function finishRecording(parts, type, ms) {
  let mono = null;
  try {
    mono = ms < VOICE_MIN_S * 1000 ? new Float64Array(0) : await recordedSamples(parts, type);
  } catch {}
  voice.step = "idle";
  if (!mono) voice.note = "Couldn't read the recording. Record again.";
  else if (mono.length < VOICE_MIN_S * DECODE_RATE) voice.note = "Too short. Record at least half a second.";
  else if (mono.every((v) => Math.abs(v) < SILENT_BELOW)) voice.note = "That was silent. Check the microphone, then Record again.";
  else {
    voice.clip = voiceClip(mono, DECODE_RATE);
    Object.assign(voice, {step: "ready", secs: new DataView(voice.clip.buffer).getUint32(8, true) / VOICE_RATE});
  }
  paintVoice();
}

// Plays the clip as the Stick will: decoded with its arithmetic, at its rate.
function playPreview() {
  const [rate, pcm] = decode(voice.clip);
  audioOut ||= new AudioContext();
  audioOut.resume();  // in case the browser suspended it, as after the microphone ran
  const buffer = audioOut.createBuffer(1, pcm.length, rate);
  buffer.getChannelData(0).set(Float32Array.from(pcm, (v) => v / 32768));
  previewing?.stop();
  previewing = audioOut.createBufferSource();
  previewing.buffer = buffer;
  previewing.connect(audioOut.destination);
  previewing.start();
}

function paint() {
  $("status").textContent = status();
  paintFirmware();
  paintVoice();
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

  // The broker grants a subscribe 128 when the login's rules don't let it read the topic. A dropped
  // connection fails the subscribe too, with no SUBACK, and the reconnect subscribes again.
  function subscribe(filters) {
    const asker = client;
    asker.subscribe(filters, {qos: 1}, (err, subs, suback) => {
      if (asker !== client || !suback?.granted?.some((qos) => qos & 128)) return;
      asker.end(true);
      Object.assign(link, {phase: "stopped", problem: "This login can't read the Stick. Check its rules on the broker, then connect again."});
      $("loginBox").open = true;
      paint();
    });
  }

  function follow(id) {
    topics = {state: `tama/${id}/state`, action: `tama/${id}/action`, msg: `tama/${id}/msg`, online: `tama/${id}/online`};
    subscribe([topics.state, topics.online]);
    link.phase = "up";
    link.stick = id;
  }

  // With no id saved, the Stick's own retained online flag on tama/<id>/online names it.
  function find(login) {
    const finder = client, seen = new Set();
    link.phase = "finding";
    subscribe("tama/+/online");
    const onFlag = (topic) => {
      const id = topic.split("/")[1];
      if (topic.endsWith("/online") && STICK_ID.test(id)) seen.add(id);
    };
    finder.on("message", onFlag);
    setTimeout(() => {
      finder.removeListener("message", onFlag);
      // A newer login replaced this connection, or it dropped and the reconnect searches again.
      if (finder !== client || !finder.connected) return;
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

  $("voice").hidden = false;
  $("record").onclick = startRecording;
  $("stop").onclick = () => voice.stop();
  $("preview").onclick = playPreview;
  // Send publishes every chunk at once, QoS 1, so the broker keeps them for a sleeping Stick.
  // The voice counts as sent once the broker has acknowledged each.
  $("send").onclick = () => {
    let id = 0;
    while (!id) id = crypto.getRandomValues(new Uint32Array(1))[0];
    const chunks = voiceChunks(voice.clip, id), before = link.voice;
    Object.assign(voice, {step: "sending", note: "", id, acked: 0, count: chunks.length});
    for (const chunk of chunks) {
      client.publish(topics.msg, chunk, {qos: 1, retain: false}, (err) => {
        if (voice.id !== id) return;  // an earlier chunk of this voice failed
        if (err) Object.assign(voice, {step: "ready", note: `Not sent: ${err.message}. Send again.`, id: 0});
        else if (++voice.acked === chunks.length) {
          saveSent({stick: link.stick, id, sent: Date.now(), before, heard: 0});
          Object.assign(voice, {step: "idle", clip: null, id: 0});
        }
        paint();
      });
    }
    paint();
  };

  function connect(login) {
    if (client) client.end(true);
    topics = null;
    Object.assign(link, {phase: "connecting", online: "", at: 0, note: "", problem: "",
                         fw: 0, fwnew: 0, fwfail: 0, install: null, fwNote: "", stick: "", voice: 0, heard: 0});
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
          Object.assign(link, {fw: pet.fw || 0, fwnew: pet.fwnew || 0, fwfail: pet.fwfail || 0,
                               voice: pet.voice || 0, heard: pet.heard || 0});
          installWatch();
          // A later voice replaces ours on the Stick, so the page keeps when it first saw ours heard.
          if (sentVoice?.stick === link.stick && link.heard === sentVoice.id && !sentVoice.heard) {
            saveSent({...sentVoice, heard: link.at});
          }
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

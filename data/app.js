// The Tamagotchi companion page. It reads the pet from the Stick every few seconds and sends
// care actions, which the Stick applies as if a button were pressed (ARCHITECTURE.md section 12).

const POLL_MS = 3000;
const NEED_BELOW = 25;  // a stat under this needs care, as on the Stick's screen
const ACTIONS = [["feed", "Feed"], ["snack", "Snack"], ["play", "Play"], ["clean", "Clean"],
                 ["sleep", "Sleep"], ["wake", "Wake"], ["medicine", "Medicine"]];
const STATS = [["full", "Fullness"], ["happy", "Happiness"], ["hyg", "Hygiene"], ["energy", "Energy"]];

const $ = (id) => document.getElementById(id);
const buttons = {};

function age(minutes) {
  const days = Math.floor(minutes / 1440), hours = Math.floor(minutes / 60) % 24;
  return days ? `${days} d ${hours} h old` : hours ? `${hours} h ${minutes % 60} min old` : `${minutes} min old`;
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
  if (pet.stage === "Egg") notes.push("It hatches 5 minutes after it was laid.");
  if (pet.asleep) notes.push("Asleep.");
  if (pet.sick) notes.push("Sick: give it medicine.");
  if (pet.poops) notes.push(`${pet.poops} poop${pet.poops > 1 ? "s" : ""}.`);
  notes.push(`Care mistakes: ${pet.mistakes}`);
  $("notes").textContent = notes.join(" ");
  for (const [key] of ACTIONS) buttons[key].disabled = !pet.can.includes(key);  // what it takes now
}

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

async function act(key) {
  for (const b of Object.values(buttons)) b.disabled = true;
  try {
    const reply = await fetch("/api/action", {
      method: "POST", headers: {"Content-Type": "application/json"}, body: JSON.stringify({action: key})});
    if (!reply.ok) $("status").textContent = `The Stick said ${reply.status}`;
  } catch {
    $("status").textContent = "Can't reach the Stick.";
  }
  setTimeout(refresh, 300);  // the Stick applies the action on its next loop
}

// The setup form (section 14). The Stick takes 256 bytes at most, counted after form encoding.
const SETUP_MAX = 256;
const ZONES = {  // POSIX time zones for the zones a browser names most
  "America/Los_Angeles": "PST8PDT,M3.2.0,M11.1.0", "America/Denver": "MST7MDT,M3.2.0,M11.1.0",
  "America/Phoenix": "MST7", "America/Chicago": "CST6CDT,M3.2.0,M11.1.0",
  "America/New_York": "EST5EDT,M3.2.0,M11.1.0", "America/Anchorage": "AKST9AKDT,M3.2.0,M11.1.0",
  "Pacific/Honolulu": "HST10", "Europe/London": "GMT0BST,M3.5.0/1,M10.5.0",
  "Europe/Paris": "CET-1CEST,M3.5.0,M10.5.0/3", "Europe/Berlin": "CET-1CEST,M3.5.0,M10.5.0/3",
  "Asia/Kolkata": "IST-5:30", "Asia/Tokyo": "JST-9", "Australia/Sydney": "AEST-10AEDT,M10.1.0,M4.1.0/3",
  "UTC": "UTC0"};

function setupForm() {
  const form = $("setup");
  for (const [zone, tz] of Object.entries(ZONES)) {
    const option = document.createElement("option");
    option.value = tz;
    option.label = zone;
    $("zones").append(option);
  }
  form.tz.value = ZONES[Intl.DateTimeFormat().resolvedOptions().timeZone] ?? "";
  form.onsubmit = async (event) => {
    event.preventDefault();
    const body = new URLSearchParams(new FormData(form)).toString();
    if (body.length > SETUP_MAX) {
      $("setupStatus").textContent = `Too long for the Stick by ${body.length - SETUP_MAX} bytes. Shorten a field.`;
      return;
    }
    try {
      const reply = await fetch("/api/setup", {method: "POST", body: new URLSearchParams(body)});
      const answer = await reply.json();
      if (reply.ok) {
        form.pass.value = form.key.value = "";
        $("setupStatus").textContent = "Saved. On the Stick, set Net to Online.";
      } else {
        $("setupStatus").textContent = `Not saved: ${[answer.field, answer.error].filter(Boolean).join(" ")}.`;
      }
    } catch {
      $("setupStatus").textContent = "Can't reach the Stick.";
    }
  };
}

for (const [key, label] of ACTIONS) {
  const b = document.createElement("button");
  b.textContent = label;
  b.disabled = true;
  b.onclick = () => act(key);
  buttons[key] = b;
  $("actions").append(b);
}
setupForm();
refresh();
setInterval(refresh, POLL_MS);

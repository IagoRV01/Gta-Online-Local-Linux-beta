// GodEye control (Phase 10): log in, then act on the game. The backend checks the role, the cooldown and every value;
// the buttons only show what this role may do and count the cooldowns down.
"use strict";

let auth = { user: null };

// mood: which Zorua says it (zorua.js); nothing without the sprites
function toast(text, bad = false, mood = bad ? "error" : "") {
  const t = $("toast");
  t.innerHTML = (mood ? zMood(mood, "zport") : "") + `<span>${esc(text)}</span>`;
  t.className = "toast show" + (bad ? " bad" : "");
  clearTimeout(toast.timer);
  toast.timer = setTimeout(() => { t.className = "toast"; }, 3500);
}

async function api(path, body) {
  const r = await fetch(path, {
    method: body ? "POST" : "GET",
    headers: body ? { "Content-Type": "application/json", ...(auth.csrf ? { "X-CSRF-Token": auth.csrf } : {}) } : {},
    body: body ? JSON.stringify(body) : undefined,
    credentials: "same-origin",
  });
  let data = {};
  try { data = await r.json(); } catch { /* empty */ }
  return { ok: r.ok, status: r.status, data };
}

function renderAuth() {
  const who = $("who");
  if (!auth.user) {
    const canSignup = !!auth.setup || !!auth.signup?.length;
    who.innerHTML = auth.control === false && !canSignup ? "" : `<button id="loginBtn" class="ghost">${auth.setup ? "Set up GodEye" : canSignup ? "Log in · Sign up" : "Log in"}</button>`;
    $("control").hidden = true;
    $("gameBox").hidden = true;
    $("rwBtn").hidden = true;
    if (typeof closeRewind === "function" && rewind) closeRewind();
    if (typeof closePanel === "function") closePanel();
    const b = $("loginBtn");
    if (b) b.onclick = () => openAuth(auth.setup ? "signup" : "login");
    return;
  }
  who.innerHTML = `${zRole(auth.role)}<span><b>${esc(auth.user)}</b> · ${esc(auth.role)}</span>${auth.panel ? `<button id="panelBtn" class="ghost">Panel</button>` : ""}<button id="logoutBtn" class="ghost">Log out</button>`;
  if (auth.panel) $("panelBtn").onclick = () => ($("panelView").hidden ? openPanel() : closePanel());
  $("logoutBtn").onclick = async () => { await api("api/logout", {}); const r = await api("api/me"); auth = r.data || { user: null }; renderAuth(); };
  $("control").hidden = false;
  if (typeof loadGame === "function") loadGame();   // Phase 14: credits, events, leaderboard
  $("roleTag").textContent = auth.role;
  for (const g of document.querySelectorAll(".ctl")) g.hidden = !g.dataset.need.split(" ").some((a) => auth.can.includes(a));
  for (const b of document.querySelectorAll("[data-act], [data-place]")) b.hidden = !auth.can.includes(b.dataset.act ?? b.dataset.place);
  $("markName").parentElement.hidden = !auth.can.includes("mark");
  $("rwBtn").hidden = false;
  camPower("status");
  onDrive(auth.drive || null);
}

// the access dialog: log in, or make an account (the first one is the ADMIN; then a side to play)
const ROLE_BLURB = {
  HACKER: "Cars, radars, traffic lights and drones: hack the city.",
  DISPATCH: "Stars, police units, roadblocks and the helicopter: hunt the players.",
  OPERATOR: "Weather, time, supply crates, cameras and events: run the show.",
};
let authMode = "login";
function openAuth(mode) {
  authMode = mode;
  const signup = mode === "signup", roles = auth.setup ? [] : auth.signup || [];
  for (const b of document.querySelectorAll("[data-auth]")) b.classList.toggle("on", b.dataset.auth === mode);
  $("authTabs").hidden = !!auth.setup || !roles.length || auth.control === false;
  $("setupNote").hidden = !auth.setup;
  $("pw2Row").hidden = !signup;
  $("rolePick").hidden = !signup || !roles.length;
  $("roleChoices").innerHTML = roles.map((r, i) => `<label class="rolecard">${zRole(r)}<input type="radio" name="role" value="${r}"${i ? "" : " checked"}><span><b>${r}</b><small>${esc(ROLE_BLURB[r] || "")}</small></span></label>`).join("");
  $("loginGo").textContent = !signup ? "Log in" : auth.setup ? "Make the ADMIN account" : "Create account";
  $("loginForm").password.autocomplete = signup ? "new-password" : "current-password";
  $("loginErr").textContent = "";
  zSet("loginZ", "login");
  if (!$("loginDlg").open) $("loginDlg").showModal();
}
for (const b of document.querySelectorAll("[data-auth]")) b.onclick = () => openAuth(b.dataset.auth);

$("loginForm").addEventListener("submit", async (ev) => {
  ev.preventDefault();
  const f = new FormData(ev.target);
  let r;
  if (authMode === "signup") {
    if (f.get("password") !== f.get("password2")) { $("loginErr").textContent = "the two passwords differ"; zSet("loginZ", "loginBad"); return; }
    r = await api("api/register", { name: f.get("name"), password: f.get("password"), role: f.get("role") || "" });
  } else r = await api("api/login", { name: f.get("name"), password: f.get("password") });
  if (!r.ok) { $("loginErr").textContent = r.data.error || "login failed"; zSet("loginZ", "loginBad"); return; }
  auth = r.data;
  ev.target.reset();
  $("loginDlg").close();
  renderAuth();
  toast(authMode === "signup" ? `Welcome, ${auth.user}! You play as ${auth.role}.` : `Logged in as ${auth.user} (${auth.role})`, false, "welcome");
  loadAudit();
  loadGame();
});
$("loginCancel").onclick = () => $("loginDlg").close();

// ---- actions
const PLAYER_ACTIONS = new Set(["wanted", "alert", "roadblock", "drone", "rcbomb", "taxis", "heli", "spikes", "emp", "brakes", "jam", "swarm", "heal", "move"]);
const FREE = new Set(["freerc", "freeknoway"]);

async function act(payload) {
  if (PLAYER_ACTIONS.has(payload.action)) {
    if (selected == null || !players.get(selected)?.info.playing) { toast("Pick a player who is in the world first.", true); return; }
    payload.target = selected;
  }
  if (FREE.has(payload.action)) {   // free driving (2026-11-17): on the picked camera, else the server's first one
    const cam = camTarget();
    if (cam !== "all") payload.camera = cam;
  }
  let r = await api("api/action", payload);
  if (r.status === 202 && r.data.puzzle) {   // Phase 14: a hacking minigame first
    const answer = await hack(r.data.puzzle, r.data.price);
    if (answer == null) { toast("Hack aborted.", true, "aborted"); return; }
    r = await api("api/action", { ...payload, puzzle: { id: r.data.puzzle.id, answer } });
    hackFlash(r.ok, r.ok ? "granted" : /slow/.test(r.data.error || "") ? "slow" : "denied");
  }
  auth.cooldowns = auth.cooldowns || {};
  if (r.data.cooldownUntil) auth.cooldowns[payload.action] = r.data.cooldownUntil;
  const mood = { 402: "credits", 429: "cooldown", 503: "offline", 403: r.data.denied ? "denied" : "error" }[r.status] ?? "error";
  if (!r.ok) { toast(r.data.error || "refused", true, mood); updateCooldowns(); if (r.status === 401) { auth = { user: null, control: true }; renderAuth(); } return; }
  if (r.data.credits != null && typeof onCredits === "function") onCredits(r.data.credits);
  if (r.data.drive) onDrive(r.data.drive);   // a drone / RC car / taxi: yours to drive for two minutes
  if (typeof loadGame === "function") loadGame();
  updateCooldowns();
  if ((payload.action === "camera" || FREE.has(payload.action)) && $("videoBox").hidden) $("liveBtn").click();   // what the camera now shows, at once
}

// ---- driving a hack (2026-11-17): the buyer of a drone, RC Bandito or taxi hack drives it for two minutes. The stick
// goes over the WebSocket 10 times a second; with no stick (pad closed, page gone) the hack's own AI takes it back.
let drive = null;
const DRIVE = {
  drone: { name: "TASER DRONE", action: "ZAP", alt: true, boost: false,
    keys: "<kbd>W</kbd><kbd>S</kbd> forward/back · <kbd>A</kbd><kbd>D</kbd> turn · <kbd>R</kbd><kbd>F</kbd> up/down · <kbd>Space</kbd> zap (within 20 m)" },
  rcbomb: { name: "RC BANDITO C4", action: "BOOM", alt: false, boost: false,
    keys: "<kbd>W</kbd><kbd>S</kbd> throttle/reverse · <kbd>A</kbd><kbd>D</kbd> steer · <kbd>Space</kbd> detonate" },
  taxis: { name: "HACKED KNOWAY", action: "HORN", alt: false, boost: true,
    keys: "<kbd>W</kbd><kbd>S</kbd> throttle/reverse · <kbd>A</kbd><kbd>D</kbd> steer · <kbd>Shift</kbd> boost · <kbd>Space</kbd> horn" },
};
DRIVE.freerc = { ...DRIVE.rcbomb, name: "RC BANDITO" };     // free driving: in the camera's GTA, the camera follows it
DRIVE.freeknoway = { ...DRIVE.taxis, name: "KNOWAY" };
const KEYMAP = { KeyW: "up", ArrowUp: "up", KeyS: "down", ArrowDown: "down", KeyA: "left", ArrowLeft: "left", KeyD: "right", ArrowRight: "right",
  KeyR: "rise", PageUp: "rise", KeyF: "sink", PageDown: "sink", Space: "action", KeyE: "action", ShiftLeft: "boost", ShiftRight: "boost" };
const held = new Set();
function onDrive(d) {
  drive = d && d.until > Date.now() ? d : null;
  driving = drive ? { target: drive.target, kind: drive.kind } : null;
  held.clear();
  for (const b of document.querySelectorAll("[data-d]")) b.classList.remove("on");
  $("drivePad").hidden = !drive;
  if (!drive) return;
  const D = DRIVE[drive.action];
  $("dName").textContent = D.name;
  $("dTarget").textContent = drive.free ? `free drive · ${drive.targetName || "camera"}` : drive.targetName || `player ${drive.target}`;
  $("dKeys").innerHTML = D.keys;
  $("dAction").textContent = D.action;
  $("dAlt").hidden = !D.alt;
  $("dBoost").hidden = !D.boost;
  $("dCam").hidden = drive.free || !auth.can?.includes("camera");
}
function stick() {
  const h = (k) => held.has(k);
  return { x: (h("right") ? 100 : 0) - (h("left") ? 100 : 0), y: (h("up") ? 100 : 0) - (h("down") ? 100 : 0),
    z: (h("rise") ? 100 : 0) - (h("sink") ? 100 : 0), b: (h("action") ? 1 : 0) | (h("boost") ? 2 : 0) };
}
setInterval(() => {
  if (!drive) return;
  const left = Math.ceil((drive.until - Date.now()) / 1000);
  if (left <= 0) { const free = drive.free; onDrive(null); toast(free ? "Your two minutes are up." : "Your two minutes are up: the hack is on its own now.", false); return; }
  $("dLeft").textContent = `${Math.floor(left / 60)}:${String(left % 60).padStart(2, "0")}`;
  if (ws?.readyState === 1) ws.send(JSON.stringify({ t: "steer", csrf: auth.csrf, ...stick() }));
}, 100);
const typing = (e) => /^(INPUT|TEXTAREA|SELECT)$/.test(e.target?.tagName) || e.target?.isContentEditable;
addEventListener("keydown", (e) => {
  const k = KEYMAP[e.code];
  if (!drive || !k || typing(e) || e.ctrlKey || e.metaKey || e.altKey) return;
  e.preventDefault();
  held.add(k);
});
addEventListener("keyup", (e) => { const k = KEYMAP[e.code]; if (k) held.delete(k); });
addEventListener("blur", () => held.clear());
for (const b of document.querySelectorAll("[data-d]")) {   // the touch pad
  const k = b.dataset.d;
  const down = (e) => { e.preventDefault(); b.setPointerCapture?.(e.pointerId); held.add(k); b.classList.add("on"); };
  const up = () => { held.delete(k); b.classList.remove("on"); };
  b.addEventListener("pointerdown", down);
  b.addEventListener("pointerup", up);
  b.addEventListener("pointercancel", up);
  b.addEventListener("lostpointercapture", up);
}
$("dStop").onclick = () => { const free = drive?.free; onDrive(null); toast(free ? "Released: it waits there until its time is up." : "Released: the hack's own AI drives it now.", false); };
$("dCam").onclick = () => { if (drive) act({ action: "camera", camera: camTarget(), value: "gadget", target: drive.target }); };

// ---- the camera client's power (ADMIN, 2026-11-16): the camera GTA on the server PC, on and off
async function camPower(op) {
  if (!auth.panel) { $("camPower").hidden = true; return; }
  $("camPower").hidden = false;
  const r = await api("api/panel/camera", { op });
  if (!r.ok) { $("camPowerState").textContent = r.data.error || "?"; return; }
  const p = r.data;
  $("camPowerState").textContent = p.busy ? (p.op === "start" ? "starting (a few minutes)…" : "stopping…") : p.running ? "on" : "off";
  $("camOn").disabled = p.busy || p.running;
  $("camOff").disabled = p.busy || !p.running;
  if (op !== "status") toast(op === "start" ? "Starting the camera GTA: it takes a few minutes." : "Stopping the camera GTA.", false);
}
$("camOn").onclick = () => camPower("start");
$("camOff").onclick = () => camPower("stop");
setInterval(() => { if (auth && auth.panel && !$("control").hidden) camPower("status"); }, 8000);

for (const b of document.querySelectorAll("[data-act]")) {
  b.addEventListener("click", () => {
    const p = { action: b.dataset.act, value: b.dataset.value };
    if (p.action === "traffic") p.seconds = Number($("trafficSecs").value);
    if (p.action === "blackout" && p.value === "on") p.seconds = Number($("blackoutSecs").value);
    act(p);
  });
}

$("weatherPick").onchange = () => { const v = $("weatherPick").value; $("weatherPick").value = ""; if (v) act({ action: "weather", value: v }); };
$("timeForm").addEventListener("submit", (ev) => { ev.preventDefault(); if ($("timePick").value) act({ action: "time", value: $("timePick").value.slice(0, 5) }); });

$("msgForm").addEventListener("submit", (ev) => {
  ev.preventDefault();
  const text = $("msgText").value.trim();
  if (!text) return;
  const target = selected != null && players.get(selected)?.info.playing ? selected : "all";
  act({ action: "notify", target, text }).then(() => { $("msgText").value = ""; });
});

function updateCooldowns() {
  if (!auth.user) return;
  const now = Date.now();
  for (const b of document.querySelectorAll("[data-act], [data-place]")) {
    const key = b.dataset.act ?? b.dataset.place, until = auth.cooldowns?.[key] ?? 0;
    const left = Math.ceil((until - now) / 1000);
    if (!b.dataset.label) b.dataset.label = b.textContent;
    const price = typeof priceOf === "function" ? priceOf(key, b.dataset.value) : 0;   // Phase 14
    b.disabled = left > 0;
    b.textContent = left > 0 ? `${b.dataset.label} · ${left}s` : b.dataset.label + (price ? ` ◈${price}` : "");
    b.title = typeof needsHack === "function" && needsHack(key, b.dataset.value) ? "Needs a hack first" : "";
  }
  const p = selected != null ? players.get(selected)?.info : null, car = selected != null ? freeCars.get(selected) : null;
  $("targetName").textContent = car ? `${car.driver || "free drive"}'s ${car.kind === 7 ? "RC Bandito" : "Knoway"}`
    : p ? (p.playing ? p.name : `${p.name} (story mode)`) : "pick a player on the list";
}
setInterval(updateCooldowns, 500);

// ---- cameras (Phase 12): which camera client, then a CCTV camera or a way to frame the selected player
let camList = [], cctvList = [];
let camIds = new Set();   // the camera clients' netIds (free driving shows up as their rcbomb / taxis)
const isCam = (id) => camIds.has(Number(id));
function onCameras(cams, cctv) {
  camIds = new Set(cams.map((c) => c.id));
  camList = cams;
  if (cctv) {
    cctvList = cctv;
    $("cctvBtns").innerHTML = cctv.map((c) => `<button data-cctv="${esc(c.id)}" title="${esc(c.zone)}">${esc(c.id.replace("CAM_", ""))} ${esc(c.name)}</button>`).join("");
    for (const b of document.querySelectorAll("[data-cctv]")) b.onclick = () => act({ action: "camera", camera: camTarget(), value: "cctv", text: b.dataset.cctv });
  }
  const pick = $("camPick"), keep = pick.value;
  pick.innerHTML = `<option value="all">All cameras</option>` + cams.map((c) => `<option value="${c.id}">${esc(c.name)}</option>`).join("");
  pick.value = [...pick.options].some((o) => o.value === keep) ? keep : "all";
  $("camState").innerHTML = cams.length ? cams.map((c) => `<span><b>${esc(c.name)}</b> · ${esc(c.label)}</span>`).join("") : "No camera client is connected.";
}
const camTarget = () => ($("camPick").value === "all" ? "all" : Number($("camPick").value));
for (const b of document.querySelectorAll("[data-cam]")) {
  b.addEventListener("click", () => {
    // a player in the world, or a free driver's car (2026-11-18)
    if (selected == null || !(players.get(selected)?.info.playing || freeCars.has(selected))) { toast("Pick a player (or a free driver) first.", true); return; }
    act({ action: "camera", camera: camTarget(), value: b.dataset.cam, target: selected });
  });
}

// ---- the event feed (every viewer sees what GodEye did)
const events = [];
function onGodEyeEvent(e) {
  events.unshift(e);
  if (events.length > 30) events.pop();
  $("events").innerHTML = events.map((x) => {
    const t = new Date(x.at);
    const hhmm = `${String(t.getHours()).padStart(2, "0")}:${String(t.getMinutes()).padStart(2, "0")}`;
    return `<div class="ev"><time>${hhmm}</time><span><b>${esc(x.user)}</b> ${esc(describe(x))}</span></div>`;
  }).join("");
}
function describe(e) {
  const [verb, a, ...rest] = e.line.split(" ");
  const name = (id) => players.get(Number(id))?.info.name ?? (freeCars.has(Number(id)) ? `${freeCars.get(Number(id)).driver || "a free driver"}'s car` : `player ${id}`);
  switch (verb) {
    case "wanted": return `set ${name(a)}'s wanted level ${rest[0]}`;
    case "alert": return `sent a police alert to ${name(a)}`;
    case "roadblock": return `set up a roadblock ahead of ${name(a)}`;
    case "heli": return `sent a police helicopter after ${name(a)}`;
    case "spikes": return `laid spike strips ahead of ${name(a)}`;
    case "emp": return `switched off ${name(a)}'s car with an EMP`;
    case "brakes": return `cut ${name(a)}'s brakes`;
    case "jam": return `jammed ${name(a)}'s radar`;
    case "swarm": return `turned the traffic against ${name(a)}`;
    case "drop": return `dropped a supply crate${a === "all" ? "" : ` for ${name(a)}`}`;
    case "mark": return rest[0] === "clear" ? "cleared the marks on the map" : `marked "${rest.slice(2).join(" ")}" on ${a === "all" ? "everyone" : name(a)}'s map`;
    case "heal": return `healed ${name(a)}`;
    case "move": return `moved ${name(a)}`;
    case "freeze": return a === "on" ? "stopped the clock" : "set the clock running";
    case "drone": return `sent a taser drone after ${name(a)}`;
    case "rcbomb": return isCam(a) ? "took an RC Bandito for a drive" : `sent an RC Bandito packed with C4 at ${name(a)}`;
    case "taxis": return isCam(a) ? "took a Knoway for a drive" : `hacked the Knoway self-driving cars to ram ${name(a)}`;
    case "traffic": return a === "normal" ? "put the traffic lights back to normal" : `turned every traffic light ${a.toUpperCase()}${rest[0] > 0 ? ` for ${rest[0]} s` : ""}`;
    case "blackout": return a === "on" ? "cut the city's power" : "turned the power back on";
    case "weather": return a === "auto" ? "let the weather run on its own" : `changed the weather to ${a}`;
    case "time": return `set the time to ${a} ${rest.join(":")}`;
    case "notify": return `sent a message to ${a === "all" ? "everyone" : name(a)}`;
    case "event": return rest[0] ? `started "${EVENT_NAMES[a] ?? a}" on ${name(rest[0])}` : `started the event "${EVENT_NAMES[a] ?? a}"`;
    case "eventEnd": return `"${EVENT_NAMES[a] ?? a}" is over`;
    case "eventStop": return `stopped "${EVENT_NAMES[a] ?? a}"`;
    case "bounty": return `collected a ${rest[0]}-credit bounty on ${name(a)}`;
    case "camera": return rest[0] === "cctv" ? `switched ${a === "all" ? "the cameras" : "a camera"} to ${rest[1]}` : `put ${a === "all" ? "the cameras" : "a camera"} on ${name(rest[1])} (${rest[0]})`;
  }
  return e.line;
}

async function loadAudit() {
  const a = await api("api/audit");
  if (!a.ok) return;
  events.length = 0;
  for (const e of a.data.slice().reverse()) onGodEyeEvent(e);
}

(async () => {
  const r = await api("api/me");
  auth = r.data || { user: null };
  renderAuth();
  if (auth.map3d === false && is3d) setView(false);   // a remembered 3D view on the public address, before logging in
  if (auth.user) loadAudit();
})();

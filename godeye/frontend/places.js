// GodEye 2 (2026-12-23): places on the map. Marks and supply crates that everyone sees, the menu of a right click (or a
// long press), and the rewind of the last half hour. Loaded after control.js; the backend checks every request again.
"use strict";

// ---- marks and crates: {id, kind, x, y, name, by, target, until}
let places = [];
function onPlaces(list) { places = list || []; need2d = true; }
const livePlaces = () => { const t = Date.now(); return places.filter((p) => p.until > t); };
setInterval(() => { if (places.length) { const n = livePlaces(); if (n.length !== places.length) { places = n; need2d = true; } } }, 1000);
const placeColor = (p) => (p.kind === "drop" ? "#3ddc84" : "#c792ff");
const placeName = (p) => (p.target === "all" ? p.name : `${p.name} → ${players.get(Number(p.target))?.info.name ?? "one player"}`);

function drawPlaces() {
  const c = ctx;
  for (const p of livePlaces()) {
    const [x, y] = toScreen(p.x, p.y), col = placeColor(p);
    if (x < -60 || y < -40 || x > view.w + 60 || y > view.h + 40) continue;
    c.lineWidth = 2; c.strokeStyle = "#071018"; c.fillStyle = col;
    c.beginPath();
    if (p.kind === "drop") { c.roundRect(x - 7, y - 7, 14, 14, 3); c.fill(); c.stroke(); c.beginPath(); c.moveTo(x - 7, y); c.lineTo(x + 7, y); c.moveTo(x, y - 7); c.lineTo(x, y + 7); c.stroke(); }
    else { c.arc(x, y - 12, 7, Math.PI * 0.85, Math.PI * 2.15); c.lineTo(x, y); c.closePath(); c.fill(); c.stroke(); c.beginPath(); c.arc(x, y - 12, 2.4, 0, 7); c.fillStyle = "#071018"; c.fill(); }
    c.font = "600 11px system-ui, sans-serif"; c.textAlign = "center"; c.textBaseline = "top";
    c.lineWidth = 3; c.strokeStyle = "rgba(4, 8, 12, .85)"; c.strokeText(placeName(p), x, y + 10);
    c.fillStyle = col; c.fillText(placeName(p), x, y + 10);
  }
}

// ---- the menu on the map: what can be done at that spot, for this role
const menu = $("mapMenu");
let menuAt = null;
const may = (a) => !!auth.user && !!auth.can?.includes(a);
const chosen = () => (selected != null && players.get(selected)?.info.playing ? players.get(selected).info : null);
function openMenu(x, y, wx, wy) {
  menuAt = { x: Math.round(wx * 10) / 10, y: Math.round(wy * 10) / 10 };
  const p = chosen(), price = (a) => { const n = typeof priceOf === "function" ? priceOf(a, "") : 0; return n ? ` ◈${n}` : ""; };
  const items = [];
  if (may("mark")) {
    items.push(`<input id="mmName" maxlength="24" placeholder="Name of the mark" aria-label="Name of the mark">`, `<button data-m="mark">Mark for everyone${price("mark")}</button>`);
    if (p) items.push(`<button data-m="mark" data-one="1">Mark for ${esc(p.name)}${price("mark")}</button>`);
  }
  if (may("drop")) items.push(`<button data-m="drop">Supply crate here${price("drop")}</button>`);
  if (may("move") && p) items.push(`<button data-m="move">Move ${esc(p.name)} here</button>`);
  if (may("mark") && livePlaces().some((q) => q.kind === "mark")) items.push(`<button data-m="clear">Clear every mark</button>`);
  items.push(`<button data-m="copy">Copy ${menuAt.x.toFixed(0)}, ${menuAt.y.toFixed(0)}</button>`);
  menu.innerHTML = items.join("");
  menu.hidden = false;
  menu.style.left = Math.max(6, Math.min(x, view.w - menu.offsetWidth - 6)) + "px";
  menu.style.top = Math.max(6, Math.min(y, view.h - menu.offsetHeight - 6)) + "px";
  for (const b of menu.querySelectorAll("[data-m]")) b.onclick = () => {
    const at = menuAt, name = $("mmName")?.value.trim() ?? "";
    closeMenu();
    if (b.dataset.m === "copy") { navigator.clipboard?.writeText(`${at.x}, ${at.y}`).then(() => toast("Copied.", false), () => toast("This browser does not let the page copy.", true)); return; }
    if (b.dataset.m === "clear") { act({ action: "mark", value: "clear" }); return; }
    act({ action: b.dataset.m, ...at, ...(b.dataset.m === "mark" ? { text: name, target: b.dataset.one ? selected : "all" } : {}), ...(b.dataset.m === "drop" ? { target: "all" } : {}) });
  };
}
function closeMenu() { menu.hidden = true; menuAt = null; }
canvas.addEventListener("contextmenu", (e) => { e.preventDefault(); if (armed) { arm(null); return; } openMenu(e.offsetX, e.offsetY, ...toWorld(e.offsetX, e.offsetY)); });
addEventListener("keydown", (e) => { if (e.key === "Escape") { closeMenu(); arm(null); } });

// ---- a button that needs a spot: press it, then click the map
let armed = null, press = null, hold = 0;
function arm(what) {
  armed = what;
  canvas.classList.toggle("aim", !!what);
  for (const b of document.querySelectorAll("[data-place]")) b.classList.toggle("on", b.dataset.place === what);
}
for (const b of document.querySelectorAll("[data-place]")) b.addEventListener("click", async () => {
  if (armed === b.dataset.place) { arm(null); return; }
  if (b.dataset.place === "move" && !chosen()) { toast("Pick a player who is in the world first.", true); return; }
  if (is3d) await setView(false);
  arm(b.dataset.place);
  toast("Now click the spot on the map.");
});
canvas.addEventListener("pointerdown", (e) => {
  closeMenu();
  press = e.button === 0 ? { x: e.offsetX, y: e.offsetY } : null;
  clearTimeout(hold);
  if (press && e.pointerType === "touch") hold = setTimeout(() => { if (press && pointers.size === 1) { const p = press; press = null; openMenu(p.x, p.y, ...toWorld(p.x, p.y)); } }, 550);
});
canvas.addEventListener("pointermove", (e) => { if (press && Math.hypot(e.offsetX - press.x, e.offsetY - press.y) > 6) { press = null; clearTimeout(hold); } });
canvas.addEventListener("pointerup", (e) => {
  clearTimeout(hold);
  if (!press || !armed) { press = null; return; }
  const [x, y] = toWorld(e.offsetX, e.offsetY), what = armed;
  press = null; arm(null);
  act({ action: what, x: Math.round(x * 10) / 10, y: Math.round(y * 10) / 10, ...(what === "move" ? {} : { target: "all" }), ...(what === "mark" ? { text: $("markName").value.trim() } : {}) });
});

// ---- the rewind: where everyone was in the last half hour, on the 2D map
let rewind = null;   // { list: [[ms ago, players]], span, at (ms ago), playing, from (when it was asked) }
const clock = (ms) => `−${Math.floor(ms / 60000)}:${String(Math.floor(ms / 1000) % 60).padStart(2, "0")}`;
async function openRewind() {
  if (rewind) { closeRewind(); return; }
  if (is3d) await setView(false);
  const r = await api("api/history");
  if (!r.ok || !Array.isArray(r.data) || r.data.length < 2) { toast(r.data?.error || "Nobody has been in the world in the last half hour.", true); return; }
  rewind = { list: r.data, span: r.data[0][0], at: r.data[0][0], playing: true };
  follow = null;
  $("rwBar").hidden = false;
  $("rwBtn").classList.add("on");
  $("rwSlide").max = String(Math.round(rewind.span / 1000));
  showRewind();
}
function closeRewind() { rewind = null; $("rwBar").hidden = true; $("rwBtn").classList.remove("on"); need2d = true; }
function showRewind() {
  $("rwSlide").value = String(Math.round((rewind.span - rewind.at) / 1000));
  $("rwTime").textContent = clock(rewind.at);
  $("rwPlay").textContent = rewind.playing ? "Pause" : "Play";
  need2d = true;
}
$("rwBtn").onclick = openRewind;
$("rwClose").onclick = closeRewind;
$("rwPlay").onclick = () => { if (!rewind) return; if (!rewind.playing && rewind.at <= 0) rewind.at = rewind.span; rewind.playing = !rewind.playing; showRewind(); };
$("rwSlide").oninput = () => { if (rewind) { rewind.at = Math.max(0, rewind.span - Number($("rwSlide").value) * 1000); rewind.playing = false; showRewind(); } };
setInterval(() => {   // plays 15 times faster than life
  if (!rewind?.playing) return;
  rewind.at = Math.max(0, rewind.at - 50 * Number($("rwSpeed").value));
  if (!rewind.at) rewind.playing = false;
  showRewind();
}, 50);
function drawRewind() {
  const L = rewind.list, c = ctx;
  let i = 0;
  while (i < L.length - 2 && L[i + 1][0] > rewind.at) i++;
  const a = L[i], b = L[i + 1], f = Math.max(0, Math.min(1, (a[0] - rewind.at) / Math.max(1, a[0] - b[0])));
  const next = new Map(b[1].map((p) => [p[0], p]));
  for (const p of a[1]) {
    const q = next.get(p[0]) ?? p, near = Math.hypot(q[2] - p[2], q[3] - p[3]) < 400;   // farther: they were moved, not driving
    const wx = near ? p[2] + (q[2] - p[2]) * f : p[2], wy = near ? p[3] + (q[3] - p[3]) * f : p[3], h = p[4] + (((q[4] - p[4] + 540) % 360) - 180) * f, col = colorOf(p[0]);
    c.lineWidth = 2; c.strokeStyle = col; c.globalAlpha = 0.5;   // the two minutes before
    c.beginPath();
    let last = null;
    for (let k = Math.max(0, i - 60); k <= i; k++) {
      const o = L[k][1].find((z) => z[0] === p[0]);
      if (!o) { last = null; continue; }
      const [sx, sy] = toScreen(o[2], o[3]);
      if (last && Math.hypot(o[2] - last[2], o[3] - last[3]) < 400) c.lineTo(sx, sy); else c.moveTo(sx, sy);
      last = o;
    }
    const [x, y] = toScreen(wx, wy);
    if (last) c.lineTo(x, y);
    c.stroke(); c.globalAlpha = 1;
    c.save(); c.translate(x, y); c.rotate(-h * Math.PI / 180);
    c.beginPath();
    if (p[6]) c.roundRect(-6, -9, 12, 18, 3); else { c.moveTo(0, -11); c.lineTo(8, 8); c.lineTo(0, 4); c.lineTo(-8, 8); c.closePath(); }
    c.fillStyle = col; c.strokeStyle = "#071018"; c.lineWidth = 2; c.fill(); c.stroke(); c.restore();
    c.font = "600 12px system-ui, sans-serif"; c.textAlign = "center"; c.textBaseline = "bottom";
    c.lineWidth = 3; c.strokeStyle = "rgba(4, 8, 12, .85)";
    const text = p[1] + (p[5] ? ` ${"★".repeat(p[5])}` : "");
    c.strokeText(text, x, y - 15); c.fillStyle = "#fff"; c.fillText(text, x, y - 15);
  }
}

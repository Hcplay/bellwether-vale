import { drawAtlas } from "./atlas.mjs?v=ea18c284baab";
import { actions, districts, messages, missions, foes, vows } from "./text.mjs?v=ea18c284baab";
import { Sound } from "./sound.mjs?v=ea18c284baab";

const $ = (id) => document.getElementById(id);
const canvas = $("game");
const stage = $("stage");
if (!canvas.requestPointerLock) stage.dataset.mouse = "drag";
const portrait = matchMedia("(orientation: portrait)");
const handheld = matchMedia("(pointer: coarse)");
const fullTarget = [stage, document.documentElement].find(
  (element) => element?.requestFullscreen || element?.webkitRequestFullscreen,
);
const requestFull = fullTarget?.requestFullscreen ?? fullTarget?.webkitRequestFullscreen;
const fullscreenElement = () => document.fullscreenElement ?? document.webkitFullscreenElement;
const needsLandscape = () => handheld.matches && portrait.matches;
const sound = new Sound();
const keys = new Set();
const look = [0, 0];
let native,
  frameTime,
  paused = true,
  running = false,
  pending = 0,
  prior = 0;
let mover = null,
  viewer = null,
  shield = null,
  saved = load("vale-save", 0);
let objectiveAction = 0,
  flasks = 0,
  shownMessage = 0,
  gameState = 0;
let touchSize = load("vale-control-size", 100);
let availableWidth = 0,
  availableHeight = 0;
let fullscreenUnavailable = !requestFull;
let startWhenLandscape = false;
let orientationLockRequested = false;
let lookSensitivity = 1,
  showEnemyBar = true;
let cueTimer = 0,
  messageAge = 0;
let resumeRecord = readResume(),
  nextSaveAt = 0,
  hasPlayed = false;

if (resumeRecord) saved = resumeRecord.data[9];

function readResume() {
  try {
    const record = JSON.parse(localStorage.getItem("vale-resume-v1"));
    if (
      Array.isArray(record?.data) &&
      [10, 16].includes(record.data.length) &&
      record.data.every(Number.isFinite) &&
      typeof record.position === "boolean" &&
      Number.isInteger(record.data[9]) &&
      record.data[9] >= 0 &&
      record.data[9] < 1 << 24
    ) {
      if (record.data.length === 10) record.data.push(0, 0, 0, 40, 0, 0);
      if (!Number.isInteger(record.route) || record.route < 0 || record.route > 127) delete record.route;
      return record;
    }
  } catch {}
  return null;
}

function writeResume(record) {
  if (record) {
    record.route = route;
    record.tracking = tracking;
  }
  resumeRecord = record;
  try {
    if (record) localStorage.setItem("vale-resume-v1", JSON.stringify(record));
    else localStorage.removeItem("vale-resume-v1");
  } catch {}
}

function captureResume() {
  if (!hasPlayed || gameState === 1) return;
  const location = native._vale_capture_resume();
  if (location < 0) return;
  const start = native._vale_resume_buffer() >> 2;
  const data = Array.from(native.HEAPF32.subarray(start, start + 16));
  if (location === 2 && resumeRecord?.position && resumeRecord.data[9] === data[9]) {
    data.splice(0, 5, ...resumeRecord.data.slice(0, 5));
    writeResume({ data, position: true });
  } else {
    writeResume({ data, position: location === 1 });
  }
  return location;
}

function restoreResume() {
  if (!resumeRecord) return;
  native.HEAPF32.set(resumeRecord.data, native._vale_resume_buffer() >> 2);
  native._vale_restore_resume(+resumeRecord.position);
}

function showContinue() {
  if (resumeRecord || saved) {
    $("play").textContent = "Continue";
    $("status").textContent = resumeRecord?.position ? "Your journey awaits." : "Continue from the refuge.";
  }
}

function load(key, fallback) {
  try {
    return Number(localStorage.getItem(key) ?? fallback) || fallback;
  } catch {
    return fallback;
  }
}
function save(key, value) {
  try {
    localStorage.setItem(key, String(value));
  } catch {}
}
// Three road choices, one of four Vale vows and one of four Citadel vows.
// Rotate all three assignments on a new journey. Reopening a save keeps them.
function chooseRoute() {
  let previous;
  try {
    previous = Number(localStorage.getItem("vale-last-route") ?? -1);
  } catch {
    previous = -1;
  }
  if (!Number.isInteger(previous) || previous < 0 || previous > 127) return Math.floor(Math.random() * 128);
  const other = (old, count) => (old + 1 + Math.floor(Math.random() * (count - 1))) % count;
  return other(previous & 7, 8) | (other((previous >> 3) & 3, 4) << 3) | (other(previous >> 5, 4) << 5);
}
const route = resumeRecord?.route ?? chooseRoute();
let tracking = resumeRecord?.tracking === true;
function clearJourney() {
  save("vale-last-route", route);
  writeResume(null);
  save("vale-save", 0);
}
let sheetTrigger,
  mapFromGame = false,
  confirmAction,
  pointerAttack = false,
  mouseGuard = false;
let lastSerial = -1,
  hintAge = 0,
  lostContext = false;
const prefIds = [
  "music",
  "sfx",
  "enemy-bar",
  "size",
  "sensitivity",
  "resolution",
  "difficulty",
  "fov",
  "motion",
  "snap",
  "dither",
  "auto-full",
];
$("resolution").selectedIndex = handheld.matches ? 2 : 3;
$("auto-full").checked = handheld.matches;
$("motion").checked = matchMedia("(prefers-reduced-motion: reduce)").matches;
$("size").value = touchSize;
try {
  const prefs = JSON.parse(localStorage.getItem("vale-options"));
  for (const id of prefIds) {
    const el = $(id);
    if (typeof prefs?.[id] === "boolean" && el.type === "checkbox") el.checked = prefs[id];
    else if (typeof prefs?.[id] === "string" && el.type !== "checkbox") {
      const old = el.value;
      el.value = prefs[id];
      if (!el.value) el.value = old;
    }
  }
} catch {}
function settings() {
  sound.music = $("music").checked;
  sound.effects = $("sfx").checked;
  showEnemyBar = $("enemy-bar").checked;
  lookSensitivity = +$("sensitivity").value;
  touchSize = +$("size").value;
  stage.style.setProperty("--scale", touchSize / 100);
  native?._vale_settings(
    $("resolution").selectedIndex,
    +$("snap").checked,
    +$("dither").checked,
    +$("fov").value,
    $("difficulty").selectedIndex,
    +$("motion").checked,
  );
}
$("settings").addEventListener("input", () => {
  settings();
  const prefs = {};
  for (const id of prefIds) prefs[id] = $(id).type === "checkbox" ? $(id).checked : $(id).value;
  save("vale-options", JSON.stringify(prefs));
  if (running && paused && !lostContext) native._vale_preview();
  syncView();
});
function openSheet(id, title) {
  if ($("sheet").hidden) sheetTrigger = document.activeElement;
  for (const child of document.querySelectorAll(".sheet-inner > div")) child.hidden = child.id !== id;
  $("sheet-title").textContent = title;
  $("sheet").hidden = false;
  $("sheet").scrollTop = 0;
  $("restart").hidden = !running || gameState !== 0;
  $("new-game").hidden = !running && !resumeRecord && !saved;
  document.querySelector(".box").inert = true;
  $("corners").inert = true;
  $("back").focus();
}
function closeSheet() {
  $("sheet").hidden = true;
  document.querySelector(".box").inert = false;
  $("corners").inert = false;
  if (mapFromGame) {
    mapFromGame = false;
    if (!needsLandscape() && !lostContext) resume();
  } else sheetTrigger?.focus();
}
function openMap() {
  if (!running || gameState !== 0 || !prior || lostContext) return;
  mapFromGame = !paused;
  pause();
  openSheet("atlas", "Field map");
  drawAtlas($("chart"), $("log"), prior, route, missions, districts, vows, tracking, () => {
    tracking = !tracking;
    captureResume();
    closeSheet();
  });
}
$("back").onclick = closeSheet;
$("sheet").onclick = (e) => {
  if (e.target === $("sheet")) closeSheet();
};
$("options").onclick = () => openSheet("settings", "Settings");
$("guide").onclick = () => openSheet("help", "How to play");
$("credits").onclick = () => openSheet("about", "Credits");
$("map").onclick = $("journal").onclick = openMap;
$("menu-full").onclick = () => void enterFullscreen();
$("cancel").onclick = closeSheet;
$("accept").onclick = () => {
  closeSheet();
  confirmAction?.();
};
function confirmMenu(title, detail, action) {
  confirmAction = action;
  $("confirm-text").textContent = detail;
  openSheet("confirm", title);
}
$("new-game").onclick = () =>
  confirmMenu("New journey", "Replace this campaign and its checkpoints with a new route?", () => {
    clearJourney();
    location.reload();
  });
$("restart").onclick = () =>
  confirmMenu(
    "Return to refuge",
    "Return to your last fire with full health and flasks? Quest progress is kept.",
    restart,
  );
settings();
showContinue();

async function get(url, type, startup) {
  for (let attempt = 0; ; attempt++) {
    const request = new AbortController();
    const abort = () => request.abort();
    startup.addEventListener("abort", abort, { once: true });
    const timeout = setTimeout(abort, 20000);
    try {
      if (startup.aborted) throw Error("Loading stopped");
      const resource = new URL(url, import.meta.url);

      const response = await fetch(resource, {
        signal: request.signal,
        cache: attempt ? "reload" : "default",
      });
      if (!response.ok) throw Error(`HTTP ${response.status}`);
      return await response[type]();
    } catch (error) {
      if (startup.aborted) throw error;
      if (attempt)
        throw Error(`Couldn't download ${url}. Check your connection and try again.`, { cause: error });
    } finally {
      clearTimeout(timeout);
      startup.removeEventListener("abort", abort);
    }
  }
}
async function downloadGame(signal) {
  const offline = typeof localBuild !== "undefined";
  const bytes = (name) => Uint8Array.from(atob(localBuild[name]), (c) => c.charCodeAt(0)).buffer;
  const [engine, wasmBinary, archive] = await Promise.all([
    offline
      ? import("data:text/javascript;base64," + localBuild["engine.mjs"])
      : import("./engine.mjs?v=ea18c284baab"),
    offline ? bytes("engine.wasm") : get("./engine.wasm?v=ea18c284baab", "arrayBuffer", signal),
    offline ? bytes("world.bin") : get("./world.bin?v=ea18c284baab", "arrayBuffer", signal),
  ]);
  $("status").textContent = "Opening the Vale…";
  const raw = await new Response(
    new Blob([archive]).stream().pipeThrough(new DecompressionStream("gzip")),
  ).arrayBuffer();
  return [engine.default, wasmBinary, raw];
}
async function bootstrap() {
  const startup = new AbortController();
  const signal = startup.signal;
  let timeout;
  const deadline = new Promise((_, reject) => {
    timeout = setTimeout(
      () => reject(Error("The download took too long. Check your connection and try again.")),
      60000,
    );
  });
  let factory, wasmBinary, raw;
  try {
    [factory, wasmBinary, raw] = await Promise.race([downloadGame(startup.signal), deadline]);
  } finally {
    clearTimeout(timeout);
    startup.abort();
  }

  native = await factory({ canvas, wasmBinary, locateFile: (name) => name });
  native.FS.mkdirTree("/game");
  const view = new DataView(raw);
  const decoder = new TextDecoder();
  const clips = [];
  for (let cursor = 0; cursor < raw.byteLength; ) {
    const nameSize = view.getUint16(cursor, true);
    const size = view.getUint32(cursor + 2, true);
    cursor += 6;
    const name = decoder.decode(new Uint8Array(raw, cursor, nameSize));
    cursor += nameSize;
    const content = new Uint8Array(raw, cursor, size);
    cursor += size;
    if (name.startsWith("audio/")) clips.push([name.slice(6, -4), content]);
    else {
      const path = "/game/" + name;
      native.FS.mkdirTree(path.slice(0, path.lastIndexOf("/")));
      native.FS.writeFile(path, content);
    }
  }
  if (!native._vale_start(saved >>> 0, route)) throw Error("WebGL 2 could not start on this device.");
  restoreResume();
  availableWidth = availableHeight = 0;
  resize();
  settings();
  native._vale_preview();
  // Audio decoding can be slow on phones. The first frame can draw while it runs.
  setTimeout(() => {
    for (const [name, data] of clips) {
      sound.decode(name, data).catch((error) => console.warn(`Couldn't load audio ${name}`, error));
    }
  }, 0);
}

function resize() {
  const w = Math.max(1, canvas.clientWidth);
  const h = Math.max(1, canvas.clientHeight);
  const scaleForBudget = Math.sqrt((2560 * 1440) / (w * h));
  const ratio = Math.min(devicePixelRatio || 1, scaleForBudget);
  const width = Math.round(w * ratio);
  const height = Math.round(h * ratio);
  if (availableWidth === width && availableHeight === height) return;
  availableWidth = width;
  availableHeight = height;
  canvas.width = width;
  canvas.height = height;
  const aspect = Math.max(1.32, Math.min(2.5, w / h));
  const fit = Math.abs(w / h - aspect) >= 0.03;
  stage.style.setProperty("--side", (fit ? Math.max(0, (w - h * aspect) / 2) : 0) + "px");
  stage.style.setProperty("--top", (fit ? Math.max(0, (h - w / aspect) / 2) : 0) + "px");
  native?._vale_resize(width, height);
  if (running && paused) native._vale_preview();
}
new ResizeObserver(resize).observe(canvas);

function clearControls() {
  keys.clear();
  look[0] = look[1] = 0;
  pointerAttack = mouseGuard = false;
  mover = viewer = shield = null;
  $("stick").hidden = true;
  pending = 0;
}

function showPanel(status, button, allowSettings, heading = "Paused") {
  clearControls();
  paused = true;
  if (prior) sound.ambience(prior, false);
  $("controls").hidden = true;
  $("hud").hidden = true;
  $("panel").hidden = false;
  stage.dataset.menu = "pause";
  $("title").textContent = heading;
  $("status").textContent = status;
  $("status").hidden = !status;
  $("play").textContent = button;
  if (document.pointerLockElement) document.exitPointerLock();
  $("journal").hidden = !allowSettings;
  $("options").hidden = !allowSettings;
  $("guide").hidden = !allowSettings;
  $("options").setAttribute("aria-expanded", "false");
  $("settings").hidden = true;
}
function pause() {
  if (!running || paused) return;
  captureResume();
  showPanel("", "Continue", true);
  if (document.pointerLockElement) document.exitPointerLock();
}
function interrupt() {
  if (!running || !hasPlayed || gameState !== 0) return;
  if (!paused) pause();
  mapFromGame = false;
}
function syncView() {
  $("rotate-hint").hidden = !needsLandscape();
  $("menu-full").hidden = $("fullscreen").hidden = !requestFull || Boolean(fullscreenElement());
  $("view-status").hidden = !fullscreenUnavailable || !handheld.matches || Boolean(fullscreenElement());
  $("view-status").textContent =
    "Fullscreen depends on your browser. Turn your phone sideways to use the full game view.";
  $("enable-audio").hidden = !sound.needsGesture();
  resize();
  if (needsLandscape() && running && !paused) pause();
  if (!needsLandscape() && startWhenLandscape) resume();
}
function lockLandscape() {
  if (!fullscreenElement()) orientationLockRequested = false;
  if (!handheld.matches || !fullscreenElement() || orientationLockRequested || !screen.orientation?.lock)
    return;
  orientationLockRequested = true;
  screen.orientation.lock("landscape").catch(() => {});
}
async function enterFullscreen() {
  if (requestFull && !fullscreenElement()) {
    try {
      await requestFull.call(fullTarget);
      fullscreenUnavailable = false;
    } catch {
      fullscreenUnavailable = true;
    }
  }
  lockLandscape();
  syncView();
}
function resume() {
  if (needsLandscape()) {
    showPanel("", "Continue", !startWhenLandscape, "Landscape mode");
    syncView();
    return;
  }
  startWhenLandscape = false;
  hasPlayed = true;
  paused = false;
  delete stage.dataset.menu;
  $("panel").hidden = true;
  $("controls").hidden = false;
  $("hud").hidden = false;
  frameTime = undefined;
  syncView();
}
$("play").addEventListener("click", async () => {
  sound.unlock();
  if ($("auto-full").checked) void enterFullscreen();
  if (lostContext) {
    location.reload();
    return;
  }
  if (running) {
    if (needsLandscape()) {
      syncView();
      return;
    }
    if (gameState !== 0) restart();
    else resume();
    return;
  }
  $("play").disabled = true;
  for (const b of document.querySelectorAll(".menu button:not(#play)")) b.disabled = true;
  $("status").textContent = "Loading the Vale…";
  try {
    await bootstrap();
    running = true;
    startWhenLandscape = true;
    resume();
    requestAnimationFrame(tick);
  } catch (error) {
    console.error(error);
    native = undefined;
    $("status").textContent = error instanceof Error ? error.message : "Couldn't open the Vale. Try again.";
    $("play").textContent = "Try again";
  } finally {
    for (const b of document.querySelectorAll(".menu button")) b.disabled = false;
  }
});
$("pause").addEventListener("click", pause);
function restart() {
  if (gameState === 1) {
    clearJourney();
    location.reload();
    return;
  }
  native._vale_reset();
  gameState = 0;
  captureResume();
  resume();
}
$("fullscreen").addEventListener("click", () => {
  sound.unlock();
  void enterFullscreen();
});
$("enable-audio").addEventListener("click", () => {
  sound.unlock();
  syncView();
});
sound.onStateChange = syncView;
portrait.addEventListener("change", syncView);
handheld.addEventListener("change", syncView);
for (const name of ["fullscreenchange", "webkitfullscreenchange"]) {
  document.addEventListener(name, () => {
    lockLandscape();
    syncView();
  });
}
window.addEventListener("resize", syncView);
window.addEventListener("blur", interrupt);
window.addEventListener("pagehide", interrupt);
syncView();
document.addEventListener("visibilitychange", () => {
  if (document.hidden) interrupt();
});
canvas.addEventListener("webglcontextlost", (event) => {
  event.preventDefault();
  pause();
  $("status").textContent = "Graphics context lost. Reload this page to continue from your saved progress.";
  $("status").hidden = false;
  lostContext = true;
  mapFromGame = false;
  closeSheet();
  $("play").textContent = "Reload game";
  $("options").hidden = $("journal").hidden = true;
});

const length = (x, y) => Math.hypot(x, y);
function tick(time) {
  requestAnimationFrame(tick);
  const dt = frameTime === undefined ? 1 / 60 : Math.min(0.05, (time - frameTime) / 1000);
  frameTime = time;
  if (paused) {
    return;
  }
  const x = (mover?.x || 0) + +keys.has("KeyD") - +keys.has("KeyA");
  const y = (mover?.y || 0) + +keys.has("KeyW") - +keys.has("KeyS");
  const turn = dt * 2.45 * lookSensitivity;
  look[0] += turn * (+keys.has("ArrowRight") - +keys.has("ArrowLeft"));
  look[1] += turn * (+keys.has("ArrowDown") - +keys.has("ArrowUp"));
  const moveScale = Math.max(1, length(x, y));
  const flags = native._vale_step(
    dt,
    x / moveScale,
    y / moveScale,
    look[0],
    look[1],
    pending |
      (pointerAttack || keys.has("KeyJ") ? 1 : 0) |
      (mouseGuard || (shield && !shield.used) || keys.has("KeyF") ? 2 : 0) |
      (keys.has("ShiftLeft") || keys.has("ShiftRight") || mover?.y > 0.94 ? 4 : 0),
  );
  look[0] = look[1] = pending = 0;
  const hud = native.HEAPF32.subarray(native._vale_hud() >> 2, (native._vale_hud() >> 2) + 55);
  const eventSave =
    prior &&
    (prior[47] !== hud[47] ||
      prior[48] !== hud[48] ||
      prior[4] !== hud[4] ||
      prior[46] !== hud[46] ||
      prior[16] !== hud[16] ||
      prior[52] !== hud[52]);
  if (hud[52] === 2 || (prior && prior[51] !== hud[51])) tracking = false;
  prior = hud.slice();
  const progressChanged = hud[28] !== saved;
  if (progressChanged) {
    saved = hud[28];
    save("vale-save", saved);
  }
  updateHud(hud, dt, flags);
  if (eventSave || progressChanged || gameState !== 0 || time >= nextSaveAt) {
    nextSaveAt = time + 800;
    captureResume();
  }
  sound.events(flags);
  sound.ambience(hud, !paused);
}
function put(id, value) {
  const el = $(id);
  if (el.textContent !== String(value)) el.textContent = value;
}
function updateHud(hud, dt, flags) {
  const mission = hud[45];
  const dx = hud[53] - hud[35],
    dz = hud[54] - hud[36];
  const angle = tracking ? Math.atan2(-dx, -dz) - hud[37] : hud[22];
  const task = tracking
    ? vows[hud[51]][hud[52] + 1]
    : (missions[mission] || "Realm cleansed") + (mission === 1 ? " · " + hud[19] + "/" + hud[20] : "");
  put("objective", task);
  $("path").dataset.vow = String(tracking);
  $("needle").style.transform = "rotate(" + -angle + "rad)";
  put("range", Math.round(tracking ? Math.hypot(dx, dz) : hud[21]) + " m");
  $("health").max = hud[1];
  $("health").value = hud[0];
  $("stamina").max = hud[3];
  $("stamina").value = hud[2];
  put("hp", Math.ceil(hud[0]) + " / " + hud[1]);
  put("district", districts[hud[12]] || "");
  $("charge").value = hud[38];
  const ready = hud[38] >= 100;
  $("charge").dataset.ready = $("pulse").dataset.ready = String(ready);
  $("pulse").disabled = !ready;
  put("pulse-label", (handheld.matches ? "" : "R  ") + (ready ? "Ring" : Math.floor(hud[38]) + "%"));
  put("inventory", hud[28] & 1024 ? hud[25] + " relics" : hud[19] + " / 2 seals");
  const enemy = hud[40],
    boss = hud[23] >= 0;
  $("enemy").hidden = (!boss && (!showEnemyBar || enemy < 0)) || (hud[13] < 0 && !boss);
  put("enemy-name", (foes[boss ? hud[24] : enemy] || "") + (hud[43] === 2 ? " · II" : ""));
  $("enemy-health").value = Math.max(0, boss ? hud[23] : hud[13]);
  const bearing = Math.abs(hud[42]) < 0.74 ? "" : hud[42] > 0 ? "← " : "→ ";
  const intent = hud[50]
    ? "Dodge out of the circle"
    : hud[41] > 0
      ? bearing + (hud[41] > 0.55 ? "Guard now" : "Incoming")
      : boss
        ? "Guard to reflect magic"
        : "";
  put("intent", intent);
  $("enemy").dataset.warn = String(!!(hud[50] || hud[41]));
  objectiveAction = hud[26];
  flasks = hud[16];
  put("flasks", (handheld.matches ? "" : "H  ") + flasks + "/" + hud[17]);
  $("heal").disabled = !flasks || hud[0] >= hud[1];
  $("action").hidden = !actions[objectiveAction];
  const action = objectiveAction === 25 ? vows[hud[51]][2] : actions[objectiveAction];
  put("action", (handheld.matches ? "" : "E  ·  ") + (action || ""));
  $("attack").dataset.busy = $("guard").dataset.busy = String(!hud[34]);
  $("dodge").dataset.busy = String(hud[39] < 1);
  const cue =
    flags & (1 << 22)
      ? "Resonance"
      : flags & (1 << 24)
        ? "Phase II"
        : flags & (1 << 16)
          ? "Riposte"
          : flags & (1 << 15)
            ? "Perfect parry"
            : flags & (1 << 23)
              ? "Bell ready"
              : flags & (1 << 8)
                ? "Restored"
                : flags & (1 << 4)
                  ? "Foe fallen"
                  : flags & (1 << 1) && hud[7] > 1
                    ? "Chain × " + hud[7]
                    : "";
  if (cue) {
    cueTimer = 0.92;
    put("combat-cue", cue);
  }
  cueTimer -= dt;
  $("combat-cue").hidden = cueTimer <= 0;
  $("combat-cue").style.opacity = Math.max(0, Math.min(1, cueTimer * 3));
  if (hud[27] !== shownMessage || hud[49] !== lastSerial) {
    shownMessage = hud[27];
    lastSerial = hud[49];
    messageAge = 0;
    const message = shownMessage === 1 ? null : messages[shownMessage];
    $("message").hidden = !message;
    if (message) {
      const title = shownMessage === 47 || shownMessage === 48 ? vows[hud[51]][0] : message[0];
      put("message-title", title);
      const newVow = (shownMessage === 2 || shownMessage === 30) && hud[52] < 2;
      put("message-detail", message[1] + (newVow ? "  ·  Map vow — " + vows[hud[51]][0] : ""));
    }
  }
  messageAge += dt;
  if (!$("message").hidden) {
    const end = hud[29] > 0.3 ? 2.4 : 5.5;
    $("message").style.opacity = Math.max(0, Math.min(1, messageAge * 6, (end - messageAge) * 2));
    if (messageAge > end) $("message").hidden = true;
  }
  hintAge += dt;
  put(
    "hint",
    objectiveAction
      ? ""
      : !document.pointerLockElement && !stage.dataset.mouse
        ? "Click to look  ·  WASD to move  ·  M for map"
        : hintAge < 10
          ? "Shift to sprint  ·  E to interact  ·  Esc to pause"
          : "",
  );
  gameState = hud[11];
  if (gameState !== 0) {
    const died = gameState === 2;
    if (!died) clearJourney();
    showPanel(
      died ? "Your quest progress is safe." : hud[4] + " foes defeated · " + hud[15] + " points",
      died ? "Return to refuge" : "Begin again",
      false,
      died ? "You fell" : "Realm cleansed",
    );
  }
}

window.addEventListener("keydown", (event) => {
  if (event.code === "Escape" || event.code === "KeyM") {
    if (event.repeat) return;
    if (!$("sheet").hidden) closeSheet();
    else if (event.code === "KeyM") openMap();
    else if (!paused) pause();
    else if (running && gameState === 0 && !lostContext) resume();
    return;
  }
  if (paused) return;
  if (sound.needsGesture()) sound.unlock();
  keys.add(event.code);
  const commands = { Space: 8, KeyQ: 16, KeyH: 32, KeyE: 64, KeyJ: 1, KeyR: 128 };
  if (commands[event.code]) {
    event.preventDefault();
    if (!event.repeat) pending |= commands[event.code];
  }
});
window.addEventListener("keyup", (event) => keys.delete(event.code));
canvas.addEventListener("contextmenu", (event) => event.preventDefault());
canvas.addEventListener("pointerdown", (event) => {
  if (paused) return;
  if (sound.needsGesture()) sound.unlock();
  event.preventDefault();
  if (event.pointerType === "mouse") {
    if (document.pointerLockElement === canvas) {
      if (event.button === 0) {
        pending |= 1;
        pointerAttack = true;
      }
      if (event.button === 2) mouseGuard = true;
    } else {
      if (event.button === 2) mouseGuard = true;
      else if (event.button === 0) {
        if (stage.dataset.mouse === "drag") {
          pending |= 1;
          pointerAttack = true;
        } else
          canvas.requestPointerLock?.()?.catch?.(() => {
            stage.dataset.mouse = "drag";
          });
      }
    }
    return;
  }
  const point = { id: event.pointerId, sx: event.clientX, sy: event.clientY, x: 0, y: 0 };
  if (event.clientX < innerWidth * 0.46 && event.clientY > innerHeight * 0.31 && !mover) {
    mover = point;
    $("stick").style.left = event.clientX + "px";
    $("stick").style.top = event.clientY + "px";
    $("stick").firstElementChild.style.transform = "translate(0px,0px)";
    $("stick").hidden = false;
  } else if (!viewer) viewer = point;
  canvas.setPointerCapture(event.pointerId);
});
canvas.addEventListener("pointermove", (event) => {
  if (paused || event.pointerType === "mouse") return;
  const factor = (2.65 * lookSensitivity) / Math.max(canvas.clientHeight, 360);
  if (mover?.id === event.pointerId) {
    const radius = (48 * touchSize) / 100;
    const dx = event.clientX - mover.sx,
      dy = event.clientY - mover.sy;
    const d = length(dx, dy);
    const amount = Math.max(0, (Math.min(1, d / radius) - 0.08) / 0.92);
    mover.x = d ? (dx / d) * amount : 0;
    mover.y = d ? (-dy / d) * amount : 0;
    $("stick").firstElementChild.style.transform = `translate(${mover.x * 31}px,${-mover.y * 31}px)`;
  } else if (viewer?.id === event.pointerId) {
    look[0] += (event.clientX - viewer.sx) * factor;
    look[1] += (event.clientY - viewer.sy) * factor;
    viewer.sx = event.clientX;
    viewer.sy = event.clientY;
  }
});
document.addEventListener("pointerlockerror", () => {
  stage.dataset.mouse = "drag";
});
document.addEventListener("mousemove", (event) => {
  if (
    !paused &&
    (document.pointerLockElement === canvas || (stage.dataset.mouse === "drag" && event.buttons))
  ) {
    look[0] += event.movementX * 0.0028 * lookSensitivity;
    look[1] += event.movementY * 0.0028 * lookSensitivity;
  }
});
document.addEventListener("pointerlockchange", () => {
  if (document.pointerLockElement !== canvas) pointerAttack = mouseGuard = false;
});
for (const type of ["pointerup", "pointercancel", "lostpointercapture"]) {
  canvas.addEventListener(type, (event) => {
    if (mover?.id === event.pointerId) {
      mover = null;
      $("stick").hidden = true;
    }
    if (viewer?.id === event.pointerId) viewer = null;
  });
}
for (const type of ["pointerup", "pointercancel"])
  window.addEventListener(type, (event) => {
    if (event.pointerType === "mouse" && event.button === 2) mouseGuard = false;
    if (event.pointerType === "mouse" && event.button === 0) pointerAttack = false;
  });
function press(id, fn) {
  const button = $(id);
  button.addEventListener("pointerdown", (event) => {
    if (!paused && event.button === 0) {
      event.preventDefault();
      fn(event);
    }
  });
  button.addEventListener("click", (event) => {
    if (!paused && event.detail === 0) fn(event);
  });
}
press("attack", () => {
  pending |= 1;
});
press("action", () => {
  pending |= 64;
});
press("jump", () => {
  pending |= 8;
});
press("dodge", () => {
  pending |= 16;
});
press("heal", () => {
  pending |= 32;
});
press("pulse", () => {
  pending |= 128;
});
$("attack").addEventListener("pointerdown", (e) => {
  if (!paused && e.button === 0) {
    pointerAttack = true;
    $("attack").setPointerCapture(e.pointerId);
  }
});
$("attack").addEventListener("lostpointercapture", () => {
  pointerAttack = false;
});
const guard = $("guard");
guard.addEventListener("pointerdown", (event) => {
  if (paused || shield) return;
  event.preventDefault();
  shield = { id: event.pointerId, x: event.clientX, y: event.clientY, used: false };
  guard.setPointerCapture(event.pointerId);
});
guard.addEventListener("pointermove", (event) => {
  if (shield?.id !== event.pointerId || shield.used) return;
  const dx = event.clientX - shield.x,
    dy = event.clientY - shield.y;
  if (length(dx, dy) < (30 * touchSize) / 100) return;
  shield.used = true;
  pending |= dy < -Math.abs(dx) ? 8 : 16;
});
for (const type of ["pointerup", "pointercancel", "lostpointercapture"]) {
  guard.addEventListener(type, (event) => {
    if (shield?.id === event.pointerId) shield = null;
  });
}

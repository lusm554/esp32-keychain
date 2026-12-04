#pragma once

namespace lily_web {
constexpr int paletteCount = 3;
constexpr char presencePath[] = "/presence";
constexpr const char *paths[paletteCount] = {"/palette/0", "/palette/1", "/palette/2"};

inline char page[] = R"HTML(<!doctype html>
<html lang="ru">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Расцветка букета</title>
<style>
:root{color-scheme:dark;font:16px/1.5 system-ui,sans-serif;background:#141218;color:#f8edf7}
body{min-height:100vh;min-height:100svh;margin:0;display:grid;grid-template-columns:minmax(0,1fr);place-items:center}
main{width:min(34rem,calc(100% - 2rem));text-align:center;padding:1.75rem 0}
h1{font-size:clamp(1.7rem,5vw,2.4rem);line-height:1.16;margin:0 0 1.65rem;letter-spacing:-.03em}
#palettes{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:clamp(.4rem,2vw,.85rem)}
button{appearance:none;min-width:0;padding:.6rem .24rem .7rem;border:1px solid #625466;
border-radius:.95rem;background:#231e27;color:inherit;font:inherit;font-size:clamp(.75rem,3.2vw,1rem);
cursor:pointer;transition:border-color .15s,background .15s}
button:disabled{cursor:default}
button:not(:disabled):hover,button:focus-visible{background:#332735;border-color:#ffcadd}
button:focus-visible{outline:2px solid #ffcadd;outline-offset:3px}
.swatch{display:block;border-radius:.58rem;aspect-ratio:1.36;margin:0 .2rem .55rem;
background:linear-gradient(137deg,var(--a),var(--b) 54%,var(--c))}
[data-current="0"] #palettes button:nth-child(1),[data-current="1"] #palettes button:nth-child(2),
[data-current="2"] #palettes button:nth-child(3){border-color:#ffcadd}
p{margin:1rem 0 0;color:#d0c0d0;font-size:.88rem}
[hidden]{display:none!important}
#game{margin-top:1.75rem;padding-top:1.25rem;border-top:1px solid #625466}
#game h2{margin:0 0 .45rem;font-size:1.25rem;letter-spacing:.08em}
#game p{margin:.5rem 0 1rem}
.controller-row{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:.65rem}
#game button{min-height:44px;font-size:.94rem}
#game .player-one{border-color:#67bfae;color:#a6f5e1}
#game .player-two{border-color:#c582a6;color:#ffd2e9}
#game .drive{min-height:99px;touch-action:none;user-select:none;-webkit-user-select:none}
#game .drive:active{background:#52394a}
.drive b{display:block;font-size:1.6rem;line-height:1.1}
#game .utility{margin-top:.7rem;min-width:8rem;padding-inline:.7rem}
#controller-title{color:#f8edf7;font-size:1rem;font-weight:600}
</style>
</head>
<body><main data-current="0">
<section id="bouquet">
<h1>Расцветка букета</h1>
<form id="palettes" method="post">
<button formaction="/palette/0"><span class="swatch" style="--a:#af70c6;--b:#f55c82;--c:#ffe8a6"></span>Летняя</button>
<button formaction="/palette/1"><span class="swatch" style="--a:#553980;--b:#ae83db;--c:#efdbff"></span>Лавандовая</button>
<button formaction="/palette/2"><span class="swatch" style="--a:#9b3732;--b:#f19550;--c:#ffedab"></span>Янтарная</button>
</form>
<p id="palette-feedback" role="status">Выбранная расцветка запомнится.</p>
</section>
<section id="game">
<h2>Signal Shift</h2>
<p>Лови жёлтые сигналы. Красные отнимают очко.</p>
<div id="controller-picker" class="controller-row">
<button type="button" class="player-one" data-slot="1">Контроллер 1</button>
<button type="button" class="player-two" data-slot="2">Контроллер 2</button>
</div>
<div id="controller" hidden>
<p id="controller-title"></p>
<div class="controller-row">
<button type="button" class="drive" data-move="left"><b aria-hidden="true">←</b>Влево</button>
<button type="button" class="drive" data-move="right"><b aria-hidden="true">→</b>Вправо</button>
</div>
<button type="button" id="new-round" class="utility" hidden>Новый раунд</button>
<button type="button" id="leave-game" class="utility">Выйти</button>
</div>
<p id="game-feedback" role="status"></p>
</section>
</main>
<script>
const menu = document.querySelector("main");
const buttons = Array.from(document.querySelectorAll("#palettes button"));
const feedback = document.querySelector("#palette-feedback");
let saving = false;
let selectionRevision = 0;

function heartbeat() {
  if (saving) return;
  const revision = selectionRevision;
  const controller = new AbortController();
  const timeout = setTimeout(() => controller.abort(), 1800);
  fetch("/presence", {method: "POST", signal: controller.signal})
    .then(response => response.ok ? response.text() : "")
    .then(color => {
      if (!saving && revision === selectionRevision && /^[0-2]$/.test(color)) {
        menu.dataset.current = color;
      }
    })
    .catch(() => {})
    .finally(() => clearTimeout(timeout));
}
heartbeat();
setInterval(heartbeat, 2000);

for (const [index, button] of buttons.entries()) {
  button.addEventListener("click", async event => {
    event.preventDefault();
    saving = true;
    ++selectionRevision;
    buttons.forEach(option => { option.disabled = true; });
    feedback.textContent = "Сохраняем расцветку…";
    const controller = new AbortController();
    const timeout = setTimeout(() => controller.abort(), 4000);

    try {
      const response = await fetch(button.getAttribute("formaction"), {
        method: "POST",
        signal: controller.signal
      });
      if (response.ok) {
        menu.dataset.current = String(index);
        feedback.textContent = "Расцветка применена и сохранена.";
        return;
      }
      feedback.textContent = "Не удалось сохранить расцветку. Попробуй ещё раз.";
    } catch {
      feedback.textContent = "Нет ответа от брелока. Проверь подключение к Wi-Fi.";
    } finally {
      clearTimeout(timeout);
      saving = false;
      buttons.forEach(option => { option.disabled = false; });
    }
  });
}
</script>
<script>
{
  const picker = document.querySelector("#controller-picker");
  const controls = document.querySelector("#controller");
  const bouquet = document.querySelector("#bouquet");
  const title = document.querySelector("#controller-title");
  const nextRound = document.querySelector("#new-round");
  const message = document.querySelector("#game-feedback");
  const token = ((Math.random() * 0xffffffff >>> 0) || 1).toString(16).padStart(8, "0");
  let slot = 0;
  let joined = false;
  let inFlight = false;
  let direction = "idle";
  let queued = "";
  let pointer = null;
  let generation = 0;

  function reset(text) {
    ++generation;
    slot = 0;
    joined = false;
    direction = "idle";
    pointer = null;
    queued = "";
    picker.hidden = false;
    bouquet.hidden = false;
    controls.hidden = true;
    nextRound.hidden = true;
    picker.querySelectorAll("button").forEach(button => { button.disabled = false; });
    message.textContent = text;
  }

  function path(action) {
    return "/game/" + slot + "/" + token + "/" + action;
  }

  async function send(action) {
    if (!slot) return;
    if (inFlight) {
      if (action === "leave" || action === "join" || (action === "again" && queued !== "leave")) {
        queued = action;
      } else if (action === "move" && !queued) {
        queued = "tick";
      }
      return;
    }
    inFlight = true;
    const requestGeneration = generation;
    const controller = new AbortController();
    const timeout = setTimeout(() => controller.abort(), 1200);
    try {
      const response = await fetch(path(action === "tick" || action === "move" ? direction : action), {
        method: "POST",
        signal: controller.signal
      });
      if (requestGeneration !== generation) return;
      if (action === "leave") {
        reset("");
      } else if (response.status === 409) {
        reset(action === "join" ? "Этот контроллер уже занят." : "Связь потеряна. Выбери контроллер снова.");
      } else if (!response.ok) {
        throw new Error("offline");
      } else {
        const finished = (await response.text()) === "finished";
        if (requestGeneration !== generation) return;
        joined = true;
        picker.hidden = true;
        bouquet.hidden = true;
        controls.hidden = false;
        title.textContent = "Контроллер " + slot;
        nextRound.hidden = !finished;
        if (finished) direction = "idle";
        message.textContent = finished ? "Раунд окончен. Счёт на экране брелока." : "";
      }
    } catch {
      if (requestGeneration !== generation) return;
      if (action === "leave") {
        reset("");
      } else if (!joined) {
        reset("Брелок не ответил. Попробуй снова.");
      } else {
        message.textContent = "Восстанавливаем связь…";
      }
    } finally {
      clearTimeout(timeout);
      inFlight = false;
      const next = queued;
      queued = "";
      if (next) send(next);
    }
  }

  for (const button of picker.querySelectorAll("button")) {
    button.addEventListener("click", () => {
      slot = Number(button.dataset.slot);
      picker.querySelectorAll("button").forEach(option => { option.disabled = true; });
      message.textContent = "Подключаем контроллер…";
      send("join");
    });
  }

  function move(value) {
    direction = value;
    if (joined) send("move");
  }

  for (const button of controls.querySelectorAll(".drive")) {
    button.addEventListener("pointerdown", event => {
      event.preventDefault();
      pointer = event.pointerId;
      button.setPointerCapture(pointer);
      move(button.dataset.move);
    });
    for (const type of ["pointerup", "pointercancel", "lostpointercapture"]) {
      button.addEventListener(type, event => {
        if (pointer === event.pointerId) {
          pointer = null;
          move("idle");
        }
      });
    }
  }

  document.querySelector("#leave-game").addEventListener("click", () => send("leave"));
  nextRound.addEventListener("click", () => send("again"));
  window.addEventListener("keydown", event => {
    if (joined && (event.key === "ArrowLeft" || event.key === "ArrowRight")) {
      event.preventDefault();
      if (!event.repeat) move(event.key === "ArrowLeft" ? "left" : "right");
    }
  });
  window.addEventListener("keyup", event => {
    const released = event.key === "ArrowLeft" ? "left" : (event.key === "ArrowRight" ? "right" : "");
    if (released === direction) move("idle");
  });
  window.addEventListener("blur", () => move("idle"));
  window.addEventListener("pagehide", () => {
    if (slot) navigator.sendBeacon(path("leave"));
    reset("");
  });
  setInterval(() => { if (joined) send("tick"); }, 180);
}
</script>
</body></html>)HTML";

constexpr char saved[] = R"HTML(<!doctype html><html lang="ru"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Расцветка сохранена</title>
<style>body{margin:0;min-height:100vh;display:grid;place-items:center;text-align:center;
background:#141218;color:#f8edf7;font:1rem system-ui}main{padding:1rem}p{color:#d0c0d0}</style>
<main><h1>Расцветка сохранена</h1><p>Букет уже на экране брелока.</p><a href="/">Выбрать другую</a></main></html>)HTML";

constexpr char saveFailed[] = "Could not save the palette. Please try again.";
}  // namespace lily_web

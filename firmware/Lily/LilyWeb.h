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
form{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:clamp(.4rem,2vw,.85rem)}
button{appearance:none;min-width:0;padding:.6rem .24rem .7rem;border:1px solid #625466;
border-radius:.95rem;background:#231e27;color:inherit;font:inherit;font-size:clamp(.75rem,3.2vw,1rem);
cursor:pointer;transition:border-color .15s,background .15s}
button:disabled{cursor:default}
button:not(:disabled):hover,button:focus-visible{background:#332735;border-color:#ffcadd}
button:focus-visible{outline:2px solid #ffcadd;outline-offset:3px}
.swatch{display:block;border-radius:.58rem;aspect-ratio:1.36;margin:0 .2rem .55rem;
background:linear-gradient(137deg,var(--a),var(--b) 54%,var(--c))}
[data-current="0"] button:nth-child(1),[data-current="1"] button:nth-child(2),
[data-current="2"] button:nth-child(3){border-color:#ffcadd}
p{margin:1rem 0 0;color:#d0c0d0;font-size:.88rem}
</style>
</head>
<body><main data-current="0">
<h1>Расцветка букета</h1>
<form method="post">
<button formaction="/palette/0"><span class="swatch" style="--a:#af70c6;--b:#f55c82;--c:#ffe8a6"></span>Летняя</button>
<button formaction="/palette/1"><span class="swatch" style="--a:#553980;--b:#ae83db;--c:#efdbff"></span>Лавандовая</button>
<button formaction="/palette/2"><span class="swatch" style="--a:#9b3732;--b:#f19550;--c:#ffedab"></span>Янтарная</button>
</form>
<p role="status">Выбранная расцветка запомнится.</p>
</main>
<script>
const menu = document.querySelector("main");
const buttons = Array.from(menu.querySelectorAll("button"));
const feedback = menu.querySelector('[role="status"]');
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
</body></html>)HTML";

constexpr char saved[] = R"HTML(<!doctype html><html lang="ru"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Расцветка сохранена</title>
<style>body{margin:0;min-height:100vh;display:grid;place-items:center;text-align:center;
background:#141218;color:#f8edf7;font:1rem system-ui}main{padding:1rem}p{color:#d0c0d0}</style>
<main><h1>Расцветка сохранена</h1><p>Букет уже на экране брелока.</p><a href="/">Выбрать другую</a></main></html>)HTML";

constexpr char saveFailed[] = "Could not save the palette. Please try again.";
}  // namespace lily_web

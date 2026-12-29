#pragma once

const char kPage[] PROGMEM = R"HTML(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Sputnik — Frame settings</title>
<style>
*{box-sizing:border-box}
body{font:16px/1.45 system-ui,sans-serif;color:#2e3027;background:#f7f3ea;margin:auto;padding:24px;max-width:440px}
header,.field,nav{display:flex;align-items:center;gap:8px}
header{justify-content:space-between;padding-bottom:16px;border-bottom:1px solid #dcd6ca}
strong,h1{font:normal 30px/1.15 Georgia,serif;letter-spacing:-.8px}
strong{display:flex;align-items:center;gap:10px;font-size:26px}
#timer,figcaption{font-size:13px;color:#655e55;font-variant-numeric:tabular-nums}
figure{text-align:center;margin:24px 0 20px}
#gallery{display:flex;align-items:center;justify-content:space-between;touch-action:pan-y}
#gallery button{flex:none;width:44px;border-radius:50%;font:28px/1 Georgia,serif}
canvas{display:block;width:clamp(144px,25vh,208px);background:#fffdf5;padding:14px;border:8px solid #885336;
  outline:1px solid #643916;outline-offset:-4px;box-shadow:0 8px 12px #49362125,1px 2px 3px #51361860}
figcaption{margin-top:14px;overflow-wrap:anywhere}
#title{display:block;margin:4px 0;color:#292d24;font:italic 24px/1.1 Georgia,serif}
a{color:#864326;text-underline-offset:3px}
h1{font-size:25px;margin:0 0 12px}
.field{border:1px solid #b7ae9d;border-radius:10px;background:#fffcf6;padding-right:15px}
input,button{font:inherit;color:inherit}
input{width:100%;min-width:0;font-size:22px;background:none;border:none;padding:10px 15px}
nav{margin:12px 0 20px}
button{cursor:pointer;min-height:44px;flex:1;border-radius:10px;border:1px solid #d5cfc3;background:none;padding:5px;font-size:14px}
button[aria-pressed=true]{border-color:#985132;color:#78361b;background:#f4e2d2}
button[type=submit]{width:100%;background:#234939;color:white;border:none;font-weight:600;font-size:16px;min-height:50px}
button:disabled{opacity:.58;cursor:default}
p{color:#665e50;text-align:center;font-size:14px;margin:15px auto;max-width:34ch}
[role=alert]{color:#9f321e}
@media(max-height:710px){body{padding:15px 20px}figure{margin:14px 0}canvas{width:140px;padding:10px}figcaption{margin-top:8px}#title{font-size:21px}}
</style>
<header>
  <strong><svg width="29" height="29" viewBox="0 0 30 30" aria-hidden="true">
    <circle cx="17" cy="13" r="11" fill="#ce5834"/>
    <path d="M0 21l9-10 8 9 6-5 7 6v6H0" fill="#234939" stroke="#f7f3ea" stroke-width="2"/>
  </svg>Sputnik</strong>
  <span id="timer"></span>
</header>
<main>
  <figure>
    <div id="gallery">
      <button type="button" aria-label="Previous artwork">‹</button>
      <canvas width="240" height="240" role="img"></canvas>
      <button type="button" aria-label="Next artwork">›</button>
    </div>
    <figcaption aria-live="polite">
      <span id="position"></span>
      <span id="title"></span>
      <span id="artist"></span>
      <a target="_blank" rel="noopener noreferrer" title="Hold to copy the link for later">Read more ↗</a>
    </figcaption>
  </figure>
  <form>
    <h1><label for="minutes">Change artwork every</label></h1>
    <div class="field">
      <input type="number" id="minutes" name="minutes" inputmode="numeric" required
             min="5" max="1380" step="1" value="@MINUTES@" aria-describedby="unit">
      <span id="unit">minutes</span>
    </div>
    <nav aria-label="Preset intervals">
      <button type="button" value="5">5 min</button>
      <button type="button" value="15">15 min</button>
      <button type="button" value="60">1 hr</button>
      <button type="button" value="360">6 hr</button>
    </nav>
    <button type="submit">Save &amp; sleep</button>
    <p role="alert" hidden></p>
  </form>
  <div role="status" hidden><h1></h1><span></span></div>
  <p>Press PTT to reopen settings. Hold a link to copy it for later.</p>
</main>
<script>
const get = s => document.querySelector(s);
const form = get('form'), minutes = get('#minutes'), save = get('[type=submit]');
const timer = get('#timer'), error = get('[role=alert]'), result = get('[role=status]');
const end = Date.now() + @SECONDS@ * 1000;

function finish(title, text) {
  clearInterval(clock);
  for (const button of arrows) button.style.visibility = 'hidden';
  timer.hidden = form.hidden = true;
  result.hidden = false;
  result.querySelector('h1').textContent = title;
  result.querySelector('span').textContent = text;
}
function tick() {
  const left = Math.max(0, Math.ceil((end - Date.now()) / 1000));
  timer.textContent = 'Wi-Fi · ' + Math.floor(left / 60) + ':' + String(left % 60).padStart(2,'0') + ' left';
  if (!left && !save.disabled) finish('Session ended', 'Reconnect to Sputnik and reload this page to make changes.');
}
const arrows = document.querySelectorAll('#gallery button');
const clock = setInterval(tick, 1000);
tick();

function markPreset() {
  for (const button of document.querySelectorAll('nav button')) {
    button.setAttribute('aria-pressed', button.value == minutes.valueAsNumber);
  }
}
get('nav').onclick = e => {
  if (e.target.value) {
    minutes.value = e.target.value;
    markPreset();
  }
};
minutes.oninput = markPreset;
markPreset();

form.onsubmit = async e => {
  e.preventDefault();
  if (save.disabled) return;
  const value = minutes.valueAsNumber;
  save.disabled = true;
  save.textContent = 'Saving…';
  error.hidden = true;
  const controller = new AbortController();
  const timeout = setTimeout(() => controller.abort(), 7000);
  try {
    const response = await fetch('/interval', {
      method: 'POST', body: new URLSearchParams({minutes:value}), signal:controller.signal
    });
    if (!response.ok || (await response.text()).trim() !== 'OK') throw Error();
    finish('Interval saved', 'Artwork changes every ' + value + ' minutes. Sputnik is turning off Wi-Fi.');
  } catch {
    error.textContent = 'Could not confirm the change. Check your Wi-Fi connection and try again.';
    error.hidden = false;
    save.disabled = false;
    save.textContent = 'Save & sleep';
  } finally {
    clearTimeout(timeout);
  }
};

const works = @WORKS@, current = @INDEX@;
const canvas = get('canvas'), link = get('a'), gallery = get('#gallery');
let index = current ? current - 1 : 0;
function draw(bytes) {
  const ctx = canvas.getContext('2d');
  const image = ctx.createImageData(240, 240);
  const inks = [0, 0xffffff, 0xffff00, 0xff0000, 0, 0x0000ff, 0x00ff00];
  let i = 0;
  for (const byte of bytes) {
    for (const code of [byte >> 4, byte & 15]) {
      const rgb = inks[code];
      image.data[i++] = rgb >> 16;
      image.data[i++] = (rgb >> 8) & 255;
      image.data[i++] = rgb & 255;
      image.data[i++] = 255;
    }
  }
  ctx.putImageData(image, 0, 0);
}
let request;
async function preview(step) {
  if (form.hidden) return;
  index = (index + step + works.length) % works.length;
  const work = works[index];
  get('#position').textContent = (index + 1 === current ? 'On display' : 'Preview') +
    ' · ' + (index + 1) + ' of @COUNT@';
  get('#title').textContent = work.title;
  link.hidden = !/^https:\/\//.test(work.url);
  if (!link.hidden) link.href = work.url;
  get('#artist').textContent = work.artist ? work.artist + (link.hidden ? '' : ' · ') : '';
  canvas.setAttribute('aria-label', work.title);
  canvas.getContext('2d').clearRect(0,0,240,240);
  if (request) request.abort();
  request = new AbortController();
  try {
    const response = await fetch('/frame?index=' + (index + 1), {signal:request.signal});
    const bytes = new Uint8Array(await response.arrayBuffer());
    if (!response.ok || bytes.length !== 28800) throw Error();
    draw(bytes);
  } catch (e) {
    if (e.name !== 'AbortError') get('#position').textContent = 'Preview unavailable';
  }
}
arrows[0].onclick = () => preview(-1);
arrows[1].onclick = () => preview(1);
if (works.length === 1) {
  for (const button of arrows) button.style.visibility = 'hidden';
}
let start;
gallery.ontouchstart = e => start = e.touches[0].clientX;
gallery.ontouchend = e => {
  const distance = e.changedTouches[0].clientX - start;
  if (Math.abs(distance) > 45) preview(distance < 0 ? 1 : -1);
};
preview(0);
</script>
</html>)HTML";

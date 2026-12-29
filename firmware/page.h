#pragma once

const char kPage[] PROGMEM = R"HTML(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="theme-color" content="#f7f3ea">
<title>Sputnik — Your gallery</title>
<style>
*{box-sizing:border-box}
[hidden]{display:none!important}
body{--paper:#f7f3ea;--green:#234939;--rust:#883d22;--rule:#dcd5c7;
  font:16px/1.45 system-ui,sans-serif;color:#2e3027;background:var(--paper);
  margin:auto;padding:18px 22px;max-width:465px;overflow-wrap:anywhere}
header,.row,nav,.field,.item,.choice{display:flex;align-items:center;gap:8px}
header,.row{justify-content:space-between}
header{padding-bottom:15px;position:sticky;top:0;z-index:2;background:var(--paper)}
header,nav,button:not(.card){overflow-wrap:normal}
strong,h1,h2{font:normal 25px/1.15 Georgia,serif;letter-spacing:-.6px;margin:0}
strong{display:flex;align-items:center;gap:9px;font-size:27px}
h1,h2{margin-bottom:12px}
a,.text{color:var(--rust);text-underline-offset:3px}
p{color:#665e50;text-align:center;font-size:14px;margin:12px auto}
small,figcaption,#timer{font-size:13px;color:#655e55;font-variant-numeric:tabular-nums}
button,input,.pick{font:inherit;color:inherit}
button,.pick{cursor:pointer;min-height:44px;border-radius:10px;border:1px solid #d5cfc3;
  background:none;padding:6px 12px;font-size:14px;font-weight:500}
button[aria-pressed=true]{color:var(--rust);background:#f4e2d2;border-color:#985132}
button:disabled,.pick:has(:disabled){cursor:default;opacity:.55}
button[type=submit],.pick{background:var(--green);color:white;border:0;font-weight:600}
button.primary,.pick{display:block;text-align:center;padding:13px 10px;width:100%;font-size:16px}
.text{background:none;border:0;padding:0 5px}
nav{padding:3px;border-radius:12px;background:#eae4d8;gap:2px;margin-bottom:19px}
nav button,.presets button{flex:1;border:none;padding:6px 2px}
nav button[aria-current=true]{background:#fffdf7;box-shadow:0 1px 3px #45382724}
figure{text-align:center;margin:0}
#gallery{touch-action:pan-y}
#gallery button{width:44px;border-radius:50%;font:28px/1 Georgia,serif}
canvas{display:block}
#art{width:min(62%,23vh,208px);background:#fffdf5;padding:13px;border:8px solid #885336;
  outline:1px solid #643916;outline-offset:-4px;box-shadow:0 8px 12px #49362125,1px 2px 3px #51361860}
figcaption{margin-top:14px}
#title{display:block;margin:3px 0;color:#292d24;font:italic 24px/1.1 Georgia,serif}
.actions{justify-content:center;margin:13px 0 18px;gap:14px}
.choice{min-height:44px;cursor:pointer;font-size:14px}
input{width:100%;min-width:0;accent-color:var(--green)}
input[type=checkbox]{flex:none;width:20px;height:20px;margin:0}
input:not([type=checkbox],[type=range]),.field{border:1px solid #b7ae9d;border-radius:10px;background:#fffcf6;min-height:46px;padding:9px 12px}
.field span{padding-right:12px;flex:none}
#frame .field{padding:0}
#minutes{background:none;border:0;font-size:21px}
.presets{margin:10px 0 2px}
.presets button{border:1px solid var(--rule)}
#rotation:not([hidden])~footer,#add:not([hidden])~footer:has(#notice:not([hidden])){position:sticky;bottom:0}
footer{background:var(--paper);padding:10px 0 max(8px,env(safe-area-inset-bottom));}
[role=alert]{color:#9f321e}
[role=alert].ok{color:var(--green)}
#rotation h1{margin:0}
.item{border-top:1px solid var(--rule);padding:5px 0;gap:12px}
.item label{min-width:0;flex:1;gap:12px;font-size:15px}
.item small,.card small{display:block;font-weight:400}
.item span{display:block}
.pick{position:relative;overflow:hidden}
.pick input{cursor:pointer;opacity:0;position:absolute;inset:0;height:100%;margin:0}
.pick:focus-within{outline:2px solid var(--rust);outline-offset:3px}
#browse h1{border-top:1px solid var(--rule);margin-top:18px;padding-top:18px}
#browse small,#edit label{font-size:14px}
#search{margin:12px 0}
#search button,.item button,#cancel{flex:none}
#results{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:15px 12px}
.card{text-align:left;padding:0;border:none;align-self:start;font-size:15px}
.card img{display:block;aspect-ratio:1;width:100%;object-fit:cover;margin-bottom:5px;border-radius:4px;background:#e8e2d9}
#crop{touch-action:none;cursor:move;width:min(240px,28vh,100%);margin:10px auto;outline:1px solid var(--rule)}
#edit label{display:block;margin-bottom:9px}
#edit .row{display:flex}
#edit p{margin:8px auto}
#zoom{flex:1;margin:0;min-height:36px}
#edit h1{margin-bottom:0}
@media(max-height:720px){body{padding:12px 18px}header{padding-bottom:10px}nav{margin-bottom:13px}
  #art{width:136px;padding:8px}figcaption{margin-top:9px}#title{font-size:21px}h2{font-size:22px}
  .actions{margin:8px auto 10px}.presets{margin-top:7px}footer{padding-top:7px}}
</style>
<header>
  <strong><svg width="29" height="29" viewBox="0 0 30 30" aria-hidden="true">
    <circle cx="17" cy="13" r="11" fill="#ce5834"/>
    <path d="M0 21l9-10 8 9 6-5 7 6v6H0" fill="#234939" stroke="#f7f3ea" stroke-width="2"/>
  </svg>Sputnik</strong>
  <span id="timer"></span>
</header>
<main hidden>
  <nav aria-label="Gallery settings">
    <button value="frame">Frame</button>
    <button value="rotation">Rotation</button>
    <button value="add">+ Add art</button>
  </nav>
  <section id="frame">
    <figure>
      <div id="gallery" class="row">
        <button aria-label="Previous artwork">‹</button>
        <canvas id="art" width="240" height="240" role="img"></canvas>
        <button aria-label="Next artwork">›</button>
      </div>
      <figcaption aria-live="polite">
        <span id="position"></span>
        <span id="title"></span>
        <span id="artist"></span>
        <a id="link" target="_blank" rel="noopener noreferrer">Read more ↗</a>
      </figcaption>
    </figure>
    <div class="row actions">
      <label class="choice"><input id="enabled" type="checkbox">In rotation</label>
      <button id="next" aria-pressed="false">Show next</button>
    </div>
    <h2><label for="minutes">Change artwork every</label></h2>
    <div class="row field">
      <input id="minutes" type="number" form="save" inputmode="numeric" required
             min="5" max="1380" step="1" aria-describedby="unit">
      <span id="unit">minutes</span>
    </div>
    <div class="row presets" role="group" aria-label="Preset intervals">
      <button value="5">5 min</button><button value="15">15 min</button>
      <button value="60">1 hr</button><button value="360">6 hr</button>
    </div>
  </section>
  <section id="rotation" hidden>
    <div class="row">
      <h1>Rotation</h1>
      <button class="text" id="all"></button>
    </div>
    <p id="summary"></p>
    <div id="list"></div>
    <template id="entry">
      <div class="item">
        <label class="choice"><input type="checkbox"><span><span></span><small></small></span></label>
        <button class="text view">View</button>
        <button class="text remove">Remove</button>
      </div>
    </template>
  </section>
  <section id="add" hidden>
    <div id="browse">
      <p id="space"></p>
      <label class="pick">Choose a photo<input type="file" id="photo" accept="image/*"></label>
      <h1>Art Institute of Chicago</h1>
      <small>Tap a public-domain work to crop and preview.</small>
      <form id="search" class="row">
        <input type="search" aria-label="Search the museum" placeholder="Artist or painting">
        <button type="submit">Search</button>
      </form>
      <p id="progress" role="status"></p>
      <div id="results"></div>
      <template id="card"><button class="card"><img loading="lazy" alt=""><span></span><small></small></button></template>
    </div>
    <form id="edit" hidden>
      <div class="row">
        <h1>Frame the artwork</h1>
        <button type="button" class="text" id="cancel">Cancel</button>
      </div>
      <canvas id="crop" width="240" height="240" tabindex="0" role="img" aria-label="Six-color crop. Drag or use arrow keys to reposition."></canvas>
      <label class="row">Zoom <input type="range" id="zoom" min="1" max="4" step=".01" value="1"></label>
      <p>Drag to position the six-color preview.</p>
      <label>Title <input id="name" required maxlength="192"></label>
      <label>Artist <input id="by" maxlength="96" placeholder="Optional"></label>
      <a id="source" target="_blank" rel="noopener noreferrer">Read more ↗</a>
      <p>Adding stores a copy. Save to show it next.</p>
      <button class="primary" type="submit">Add to frame</button>
    </form>
  </section>
  <footer>
    <p id="notice" role="alert" hidden></p>
    <form id="save"><button class="primary" type="submit">Save &amp; sleep</button></form>
  </footer>
</main>
<div id="status" role="status">
  <h1>Opening gallery…</h1>
  <div></div>
  <p>Tap PTT to wake Sputnik, then open <a href="http://sputnik.local/">sputnik.local</a>.</p>
</div>
<script src="/art.js"></script>
<script type="module">
const $ = s => document.querySelector(s);
const minutes = $('#minutes'), main = $('main'), timer = $('#timer'), form = $('#save');
const gallery = $('#gallery'), selected = $('#enabled'), next = $('#next');
let works, current, capacity, queued, index, clock, request;
let playing, pending = false;

// A sleeping frame cannot confirm a save. Keep edits visible on transient failures.
function finish(title, detail) {
  clearInterval(clock);
  main.hidden = timer.hidden = true;
  $('#status').hidden = false;
  $('#status h1').textContent = title;
  $('#status div').textContent = detail;
}
function notice(message = '', positive = false) {
  $('#notice').classList.toggle('ok', positive);
  $('#notice').hidden = !message;
  $('#notice').textContent = message;
}
async function post(path, data, success, headers = {}) {
  if (pending) return;
  pending = main.inert = true;
  notice('Saving…', true);
  const controller = new AbortController();
  const timeout = setTimeout(() => controller.abort(), 15000);
  try {
    const response = await fetch(path, {
      method:'POST', body:data, headers:{'X-Sputnik':'1', ...headers}, signal:controller.signal
    });
    const text = await response.text();
    if (!response.ok) return notice(text || 'Unable to save changes.');
    notice();
    success(text);
  } catch {
    notice('Could not confirm changes. Check the connection and reopen Sputnik.');
  } finally {
    clearTimeout(timeout);
    pending = main.inert = false;
  }
}
function tab(name) {
  for (const button of document.querySelectorAll('nav button')) {
    button.setAttribute('aria-current', button.value === name);
    $('#' + button.value).hidden = button.value !== name;
  }
  imageNo++;
  original = null;
  notice();
  form.hidden = name === 'add';
  if (name === 'frame') preview(0);
  if (name === 'rotation') list();
  if (name === 'add') browse();
  scrollTo(0, 0);
}
$('nav').onclick = e => {
  if (e.target.value) tab(e.target.value);
};

function markPreset() {
  for (const button of document.querySelectorAll('.presets button')) {
    button.setAttribute('aria-pressed', Number(button.value) === minutes.valueAsNumber);
  }
}
$('.presets').onclick = e => {
  if (e.target.value) {
    minutes.value = e.target.value;
    markPreset();
  }
};
minutes.oninput = markPreset;
minutes.oninvalid = () => { if ($('#frame').hidden) tab('frame'); };
form.onsubmit = e => {
  e.preventDefault();
  const value = minutes.valueAsNumber;
  const enabled = works.filter(w => w.enabled);
  if (!enabled.length) return notice('Select at least one artwork.');
  const data = new URLSearchParams({minutes:value, enabled:enabled.map(w => w.id).join(','), next:queued});
  post('/save', data, text => {
    if (text.trim() !== 'OK') throw Error();
    const choice = enabled.find(w => w.id === queued);
    const message = choice ? 'Next up · ' + choice.title + '. ' : '';
    finish('Rotation saved', message + 'Sputnik will wake every ' + value + ' minutes.');
  });
};

// Decode the same high-nibble-first E6 bytes for saved prints and new crops.
function draw(canvas, bytes) {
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
function source(link, url) {
  link.hidden = !/^https:\/\//.test(url);
  if (!link.hidden) link.href = url;
}
function markChoice() {
  const work = works[index];
  selected.checked = work.enabled;
  next.setAttribute('aria-pressed', queued === work.id);
  next.textContent = queued === work.id ? 'Showing next ✓' : 'Show next';
}
async function preview(step) {
  index = (index + step + works.length) % works.length;
  const work = works[index], canvas = $('#art');
  markChoice();
  $('#position').textContent = (work.id === current ? 'On display' : 'Preview') +
    ' · ' + (index + 1) + ' of ' + works.length;
  $('#title').textContent = work.title;
  source($('#link'), work.url);
  $('#artist').textContent = work.artist ? work.artist + ($('#link').hidden ? '' : ' · ') : '';
  canvas.setAttribute('aria-label', work.title);
  canvas.getContext('2d').clearRect(0,0,240,240);
  request?.abort();
  request = new AbortController();
  const signal = request.signal;
  try {
    const response = await fetch('/frame?index=' + work.id, {signal,cache:'no-store'});
    const bytes = new Uint8Array(await response.arrayBuffer());
    if (!response.ok || bytes.length !== 28800) throw Error();
    if (!signal.aborted) draw(canvas, bytes);
  } catch {
    if (!signal.aborted) $('#position').textContent = 'Preview unavailable';
  }
}
$('#gallery button').onclick = () => preview(-1);
$('#gallery button:last-child').onclick = () => preview(1);
let start;
gallery.ontouchstart = e => start = e.touches[0].clientX;
gallery.ontouchend = e => {
  const distance = e.changedTouches[0].clientX - start;
  if (Math.abs(distance) > 45) preview(distance < 0 ? 1 : -1);
};
function enable(work, value) {
  work.enabled = value;
  if (!value && queued === work.id) queued = 0;
  notice();
}
selected.onchange = () => {
  enable(works[index], selected.checked);
  markChoice();
};
next.onclick = () => {
  const work = works[index];
  queued = queued === work.id ? 0 : work.id;
  enable(work, true);
  markChoice();
};

function summary() {
  const n = works.filter(w => w.enabled).length, choice = works.find(w => w.id === queued);
  $('#summary').textContent = n + ' of ' + works.length + ' selected' + (choice ? ' · Next up · ' + choice.title : '');
  $('#all').textContent = n === works.length ? 'Clear all' : 'Select all';
}
$('#all').onclick = () => {
  const all = works.some(w => !w.enabled);
  works.forEach(w => enable(w, all));
  list();
};
function list() {
  summary();
  $('#list').replaceChildren();
  works.forEach((work,i) => {
    const item = $('#entry').content.cloneNode(true);
    const check = item.querySelector('input'), remove = item.querySelector('.remove');
    check.checked = work.enabled;
    check.onchange = () => { enable(work, check.checked); summary(); };
    item.querySelector('span span').textContent = work.title;
    item.querySelector('small').textContent = work.artist;
    item.querySelector('.view').onclick = () => { index = i; tab('frame'); };
    remove.hidden = work.id <= 64;
    remove.onclick = () => {
      if (playing.size === 1 && playing.has(work.id)) return notice('Save another artwork in rotation before removing this one.');
      if (!confirm('Remove “' + work.title + '” from Sputnik immediately?')) return;
      post('/remove', new URLSearchParams({id:work.id}), text => {
        if (text.trim() !== 'OK') throw Error();
        enable(work, false);
        playing.delete(work.id);
        if (current === work.id) current = 0;
        if (i < index || index === works.length - 1) index--;
        works.splice(i, 1);
        list();
      });
    };
    $('#list').append(item);
  });
}

// Search and image processing stay on the phone. Only the packed crop is sent.
const search = $('#search input'), photo = $('#photo'), edit = $('#edit'), results = $('#results');
let searchNo = 0, imageNo = 0;
function browse() {
  edit.hidden = true;
  $('#browse').hidden = false;
  const remaining = capacity - works.filter(w => w.id > 64).length;
  $('#space').textContent = remaining ? remaining + ' of ' + capacity + ' spaces free' :
    'Storage full. Remove one of your additions in Rotation.';
  photo.disabled = !remaining;
  for (const button of results.children) button.disabled = !remaining;
  if (!results.children.length) searchMuseum();
}
async function searchMuseum() {
  const seq = ++searchNo, progress = $('#progress');
  progress.textContent = 'Loading artworks…';
  results.replaceChildren();
  try {
    const items = await museum(search.value);
    if (seq !== searchNo) return;
    const hint = items.limited ? 'Museum unavailable. Searching the 16 highlights only. ' : '';
    progress.textContent = hint + (items.length ? '' : 'No matches. Try another search.');
    for (const work of items) {
      const card = $('#card').content.firstElementChild.cloneNode(true);
      const img = card.querySelector('img');
      img.referrerPolicy = 'no-referrer';
      img.crossOrigin = 'anonymous';
      img.onerror = () => {
        img.hidden = true;
        if (seq === searchNo) progress.textContent = 'Some images are unavailable. Try another work or choose a photo.';
      };
      img.src = work.thumb;
      card.querySelector('span').textContent = work.title;
      card.querySelector('small').textContent = work.artist;
      card.disabled = photo.disabled;
      card.onclick = () => openArt(work);
      results.append(card);
    }
  } catch {
    if (seq === searchNo) progress.textContent = 'Museum unavailable. Check your internet or choose a photo.';
  }
}
$('#search').onsubmit = e => { e.preventDefault(); searchMuseum(); };
search.onsearch = () => { if (!search.value) searchMuseum(); };
photo.onchange = () => {
  const file = photo.files[0];
  if (file) openArt({id:0, title:file.name.replace(/\.[^.]+$/, ''), artist:'', src:URL.createObjectURL(file)});
  photo.value = '';
};
$('#cancel').onclick = () => tab('add');

const crop = $('#crop'), zoom = $('#zoom'), title = $('#name'), by = $('#by');
const buffer = document.createElement('canvas');
buffer.width = buffer.height = 240;
const ctx = buffer.getContext('2d', {willReadFrequently:true});
let original, work, packed, x, y, drag;
function fit(value, limit) {
  let out = '', size = 0;
  const utf8 = new TextEncoder();
  for (const c of value.trim()) {
    size += utf8.encode(c).length;
    if (size > limit) break;
    out += c;
  }
  return out;
}
async function openArt(item) {
  const seq = ++imageNo, img = new Image();
  notice('Preparing preview…', true);
  try {
    img.crossOrigin = 'anonymous';
    img.referrerPolicy = 'no-referrer';
    img.src = item.src;
    try {
      await img.decode();
    } catch (error) {
      if (!item.thumb) throw error;
      img.src = item.thumb;
      await img.decode();
    }
    if (seq !== imageNo) return;
    original = img;
    work = item;
    zoom.value = 1;
    x = y = 0;
    render();
    title.value = fit(item.title,192);
    by.value = fit(item.artist,96);
    source($('#source'), item.url);
    edit.hidden = false;
    $('#browse').hidden = true;
    scrollTo(0, 0);
    notice();
  } catch {
    if (seq === imageNo) notice('Could not open the image. Try another artwork or a JPEG or PNG.');
  } finally {
    if (!item.id) URL.revokeObjectURL(item.src);
  }
}
function render() {
  const scale = 240 * zoom.valueAsNumber / Math.min(original.naturalWidth, original.naturalHeight);
  const w = original.naturalWidth * scale, h = original.naturalHeight * scale;
  const clamp = (v, limit) => Math.max(-limit, Math.min(limit, v));
  x = clamp(x,w/2-120);
  y = clamp(y,h/2-120);
  ctx.fillStyle = '#fff';
  ctx.fillRect(0,0,240,240);
  ctx.drawImage(original,120-w/2+x,120-h/2+y,w,h);
  packed = dither(ctx.getImageData(0,0,240,240));
  draw(crop,packed);
}
zoom.oninput = render;
crop.onpointerdown = e => {
  crop.setPointerCapture(e.pointerId);
  drag = e;
};
crop.onpointermove = e => {
  if (!drag || drag.pointerId !== e.pointerId) return;
  x += (e.clientX - drag.clientX) * 240 / crop.clientWidth;
  y += (e.clientY - drag.clientY) * 240 / crop.clientHeight;
  drag = e;
  render();
};
crop.onlostpointercapture = () => drag = null;
crop.onkeydown = e => {
  const move = {ArrowLeft:[-5,0], ArrowRight:[5,0], ArrowUp:[0,-5], ArrowDown:[0,5]}[e.key];
  if (!move) return;
  e.preventDefault();
  x += move[0];
  y += move[1];
  render();
};
edit.onsubmit = e => {
  e.preventDefault();
  title.value = fit(title.value,192);
  by.value = fit(by.value,96);
  if (!title.reportValidity()) return;
  const headers = {
    'Content-Type':'application/octet-stream', 'X-Museum':String(work.id),
    'X-Title':encodeURIComponent(title.value), 'X-Artist':encodeURIComponent(by.value)
  };
  post('/add', packed, text => {
    const {id} = JSON.parse(text);
    if (!Number.isInteger(id) || id <= 64) throw Error();
    works.push({id, title:title.value, artist:by.value, url:work.url, enabled:true});
    index = works.length - 1;
    queued = id;
    original = null;
    tab('frame');
    notice('Added to Sputnik. Save to show it next.', true);
  }, headers);
};

async function startSession() {
  try {
    const response = await fetch('/state', {cache:'no-store'});
    if (!response.ok) throw Error();
    const state = await response.json();
    works = state.works;
    playing = new Set(works.filter(w => w.enabled).map(w => w.id));
    capacity = state.capacity;
    current = state.current;
    queued = state.next;
    index = Math.max(0,works.findIndex(w => w.id === current));
    minutes.value = state.minutes;
    markPreset();
    $('#status').hidden = true;
    main.hidden = false;
    tab('frame');
    const deadline = Date.now() + state.seconds * 1000;
    function tick() {
      const left = Math.max(0,Math.ceil((deadline - Date.now()) / 1000));
      timer.textContent = 'Wi-Fi · ' + Math.floor(left/60) + ':' + String(left%60).padStart(2,'0') + ' left';
      if (!left && !pending) finish('Session ended','Unsaved rotation changes expired. Added artwork is still on the frame.');
    }
    clock = setInterval(tick,1000);
    tick();
  } catch {
    finish('Frame unavailable','Check that you and the frame are on the same Wi-Fi network.');
  }
}
startSession();
</script>
</html>)HTML";

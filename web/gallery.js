import { dither, draw, museum } from './art.js';

const $ = s => document.querySelector(s);
const minutes = $('#minutes'),
  main = $('main'),
  timer = $('#timer'),
  form = $('#save');
const gallery = $('#gallery'),
  selected = $('#enabled'),
  next = $('#next');
let works, current, firstAdded, capacity, queued, index, clock, request;
let playing,
  pending = false;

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
      method: 'POST',
      body: data,
      headers: { 'X-Sputnik': '1', ...headers },
      signal: controller.signal,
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
minutes.oninvalid = () => {
  if ($('#frame').hidden) tab('frame');
};
form.onsubmit = e => {
  e.preventDefault();
  const value = minutes.valueAsNumber;
  const enabled = works.filter(w => w.enabled);
  if (!enabled.length) return notice('Select at least one artwork.');
  const data = new URLSearchParams({
    minutes: value,
    enabled: enabled.map(w => w.id).join(','),
    next: queued,
  });
  post('/save', data, text => {
    if (text.trim() !== 'OK') throw Error();
    const choice = enabled.find(w => w.id === queued);
    const message = choice ? 'Next up · ' + choice.title + '. ' : '';
    finish('Rotation saved', message + 'Sputnik will wake every ' + value + ' minutes.');
  });
};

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
  const work = works[index],
    canvas = $('#art');
  markChoice();
  $('#position').textContent =
    (work.id === current ? 'On display' : 'Preview') + ' · ' + (index + 1) + ' of ' + works.length;
  $('#title').textContent = work.title;
  source($('#link'), work.url);
  $('#artist').textContent = work.artist ? work.artist + ($('#link').hidden ? '' : ' · ') : '';
  canvas.setAttribute('aria-label', work.title);
  canvas.getContext('2d').clearRect(0, 0, 240, 240);
  request?.abort();
  request = new AbortController();
  const signal = request.signal;
  try {
    const response = await fetch('/frame?index=' + work.id, { signal, cache: 'no-store' });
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
gallery.ontouchstart = e => (start = e.touches[0].clientX);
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
  const n = works.filter(w => w.enabled).length,
    choice = works.find(w => w.id === queued);
  $('#summary').textContent =
    n + ' of ' + works.length + ' selected' + (choice ? ' · Next up · ' + choice.title : '');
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
  works.forEach((work, i) => {
    const item = $('#entry').content.cloneNode(true);
    const check = item.querySelector('input'),
      remove = item.querySelector('.remove');
    check.checked = work.enabled;
    check.onchange = () => {
      enable(work, check.checked);
      summary();
    };
    item.querySelector('span span').textContent = work.title;
    item.querySelector('small').textContent = work.artist;
    item.querySelector('.view').onclick = () => {
      index = i;
      tab('frame');
    };
    remove.hidden = work.id < firstAdded;
    remove.onclick = () => {
      if (playing.size === 1 && playing.has(work.id))
        return notice('Save another artwork in rotation before removing this one.');
      if (!confirm('Remove “' + work.title + '” from Sputnik immediately?')) return;
      post('/remove', new URLSearchParams({ id: work.id }), text => {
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
const search = $('#search input'),
  photo = $('#photo'),
  edit = $('#edit'),
  results = $('#results');
let searchNo = 0,
  imageNo = 0;
function browse() {
  edit.hidden = true;
  $('#browse').hidden = false;
  const remaining = capacity - works.filter(w => w.id >= firstAdded).length;
  $('#space').textContent = remaining
    ? remaining + ' of ' + capacity + ' spaces free'
    : 'Storage full. Remove one of your additions in Rotation.';
  photo.disabled = !remaining;
  for (const button of results.children) button.disabled = !remaining;
  if (!results.children.length) searchMuseum();
}
async function searchMuseum() {
  const seq = ++searchNo,
    progress = $('#progress');
  progress.textContent = 'Loading artworks…';
  results.replaceChildren();
  try {
    const items = await museum(search.value);
    if (seq !== searchNo) return;
    const hint = items.limited ? 'Museum unavailable. Searching the highlights only. ' : '';
    progress.textContent = hint + (items.length ? '' : 'No matches. Try another search.');
    for (const work of items) {
      const card = $('#card').content.firstElementChild.cloneNode(true);
      const img = card.querySelector('img');
      img.referrerPolicy = 'no-referrer';
      img.crossOrigin = 'anonymous';
      img.onerror = () => {
        img.hidden = true;
        if (seq === searchNo)
          progress.textContent = 'Some images are unavailable. Try another work or choose a photo.';
      };
      img.src = work.thumb;
      card.querySelector('span').textContent = work.title;
      card.querySelector('small').textContent = work.artist;
      card.disabled = photo.disabled;
      card.onclick = () => openArt(work);
      results.append(card);
    }
  } catch {
    if (seq === searchNo)
      progress.textContent = 'Museum unavailable. Check your internet or choose a photo.';
  }
}
$('#search').onsubmit = e => {
  e.preventDefault();
  searchMuseum();
};
search.onsearch = () => {
  if (!search.value) searchMuseum();
};
photo.onchange = () => {
  const file = photo.files[0];
  if (file)
    openArt({
      id: 0,
      title: file.name.replace(/\.[^.]+$/, ''),
      artist: '',
      src: URL.createObjectURL(file),
    });
  photo.value = '';
};
$('#cancel').onclick = () => tab('add');

const crop = $('#crop'),
  zoom = $('#zoom'),
  title = $('#name'),
  by = $('#by');
const buffer = document.createElement('canvas');
buffer.width = buffer.height = 240;
const ctx = buffer.getContext('2d', { willReadFrequently: true });
let original, work, packed, x, y, drag;
function fit(value, limit) {
  let out = '',
    size = 0;
  const utf8 = new TextEncoder();
  for (const c of value.trim()) {
    size += utf8.encode(c).length;
    if (size > limit) break;
    out += c;
  }
  return out;
}
async function openArt(item) {
  const seq = ++imageNo,
    img = new Image();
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
    title.value = fit(item.title, 192);
    by.value = fit(item.artist, 96);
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
  const scale = (240 * zoom.valueAsNumber) / Math.min(original.naturalWidth, original.naturalHeight);
  const w = original.naturalWidth * scale,
    h = original.naturalHeight * scale;
  const clamp = (v, limit) => Math.max(-limit, Math.min(limit, v));
  x = clamp(x, w / 2 - 120);
  y = clamp(y, h / 2 - 120);
  ctx.fillStyle = '#fff';
  ctx.fillRect(0, 0, 240, 240);
  ctx.drawImage(original, 120 - w / 2 + x, 120 - h / 2 + y, w, h);
  packed = dither(ctx.getImageData(0, 0, 240, 240));
  draw(crop, packed);
}
zoom.oninput = render;
crop.onpointerdown = e => {
  crop.setPointerCapture(e.pointerId);
  drag = e;
};
crop.onpointermove = e => {
  if (!drag || drag.pointerId !== e.pointerId) return;
  x += ((e.clientX - drag.clientX) * 240) / crop.clientWidth;
  y += ((e.clientY - drag.clientY) * 240) / crop.clientHeight;
  drag = e;
  render();
};
crop.onlostpointercapture = () => (drag = null);
crop.onkeydown = e => {
  const move = { ArrowLeft: [-5, 0], ArrowRight: [5, 0], ArrowUp: [0, -5], ArrowDown: [0, 5] }[e.key];
  if (!move) return;
  e.preventDefault();
  x += move[0];
  y += move[1];
  render();
};
edit.onsubmit = e => {
  e.preventDefault();
  title.value = fit(title.value, 192);
  by.value = fit(by.value, 96);
  if (!title.reportValidity()) return;
  const headers = {
    'Content-Type': 'application/octet-stream',
    'X-Museum': String(work.id),
    'X-Title': encodeURIComponent(title.value),
    'X-Artist': encodeURIComponent(by.value),
  };
  post(
    '/add',
    packed,
    text => {
      const { id } = JSON.parse(text);
      if (!Number.isInteger(id) || id < firstAdded || id >= firstAdded + capacity) throw Error();
      works.push({ id, title: title.value, artist: by.value, url: work.url, enabled: true });
      index = works.length - 1;
      queued = id;
      original = null;
      tab('frame');
      notice('Added to Sputnik. Save to show it next.', true);
    },
    headers
  );
};

async function startSession() {
  try {
    const response = await fetch('/state', { cache: 'no-store' });
    if (!response.ok) throw Error();
    const state = await response.json();
    works = state.works;
    playing = new Set(works.filter(w => w.enabled).map(w => w.id));
    firstAdded = state.firstAdded;
    capacity = state.capacity;
    current = state.current;
    queued = state.next;
    index = Math.max(
      0,
      works.findIndex(w => w.id === current)
    );
    minutes.value = state.minutes;
    markPreset();
    $('#status').hidden = true;
    main.hidden = false;
    tab('frame');
    const deadline = Date.now() + state.seconds * 1000;
    function tick() {
      const left = Math.max(0, Math.ceil((deadline - Date.now()) / 1000));
      timer.textContent =
        'Wi-Fi · ' + Math.floor(left / 60) + ':' + String(left % 60).padStart(2, '0') + ' left';
      if (!left && !pending)
        finish(
          'Session ended',
          'Unsaved rotation changes expired. Added artwork is still on the frame.'
        );
    }
    clock = setInterval(tick, 1000);
    tick();
  } catch {
    finish('Frame unavailable', 'Check that you and the frame are on the same Wi-Fi network.');
  }
}
startSession();

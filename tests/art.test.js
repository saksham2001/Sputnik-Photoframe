// Run with node --test tests/art.test.js. No network or frame required.
const assert = require('node:assert/strict');
const {readFileSync} = require('node:fs');
const {join} = require('node:path');
const {test} = require('node:test');
const {runInNewContext} = require('node:vm');

const script = readFileSync(join(__dirname, '../firmware/art.js.h'), 'utf8')
  .split('R"JS(')[1].split(')JS"')[0];
function client(fetch) {
  const env = {fetch, URL, AbortController, setTimeout, clearTimeout};
  runInNewContext(script, env);
  return env;
}

test('a six-ink crop round trips without palette changes', () => {
  const row = [0x000000, 0xffffff, 0xffff00, 0xff0000, 0x0000ff, 0x00ff00];
  const data = new Uint8ClampedArray(240 * 240 * 4);
  for (let i = 0; i < data.length; i += 4) {
    const c = row[(i / 4) % row.length];
    data.set([c >> 16, (c >> 8) & 255, c & 255, 255], i);
  }
  const {dither} = client();
  const bytes = dither({width:240, height:240, data});
  assert.equal(bytes.length, 28800);
  assert.ok(bytes.every((b, i) => b === [0x01, 0x23, 0x56][i % 3]));
  for (let i = 0; i < data.length; i++) data[i] = i % 256;
  const valid = code => [0,1,2,3,5,6].includes(code);
  assert.ok(dither({width:240, height:240, data}).every(b => valid(b >> 4) && valid(b & 15)));
  assert.throws(() => dither({width:239, height:240, data}));
});

test('search requests public-domain images and skips unusable results', async () => {
  const image = {id:1, title:'Painting', artist_title:'Painter', is_public_domain:true, image_id:'a-b'};
  const {museum} = client(async url => {
    const filter = JSON.parse(url.searchParams.get('params'));
    assert.equal(filter.q, 'Cézanne & Monet');
    assert.equal(filter.query.bool.filter[0].term.is_public_domain, true);
    const data = [image, {...image, image_id:null}, {...image, is_public_domain:false}];
    return {ok:true, json:async () => ({data})};
  });
  const works = await museum(' Cézanne & Monet ');
  assert.equal(works.length, 1);
  assert.equal(works[0].artist, 'Painter');
  assert.equal(works[0].url, 'https://www.artic.edu/artworks/1');
  assert.match(works[0].src, /a-b\/full\/600,/);
});

test('highlights remain searchable when the museum is unavailable', async () => {
  const catalog = require('../art/chicago/catalog.json');
  const {museum} = client(async url => {
    if (String(url).endsWith('/catalog.json')) return {ok:true, json:async () => catalog};
    return {ok:false};
  });
  const works = await museum();
  assert.equal(works.length, Object.keys(catalog).length);
  for (const work of works) {
    const name = work.id + '.jpg';
    assert.equal(catalog[name].url, work.url);
    assert.ok(work.src.endsWith('/art/chicago/' + name));
    assert.equal(readFileSync(join(__dirname, '../art/chicago', name)).readUInt16BE(), 0xffd8);
  }
  const results = await museum('monet');
  assert.equal(results.limited, true);
  assert.ok(results.some(w => w.title === 'Water Lilies'));
});

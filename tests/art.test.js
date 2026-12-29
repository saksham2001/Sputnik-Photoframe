import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';
import { dither, draw, museum } from '../web/art.js';

test('a six-ink crop round trips without palette changes', () => {
  const row = [0x000000, 0xffffff, 0xffff00, 0xff0000, 0x0000ff, 0x00ff00];
  const data = new Uint8ClampedArray(240 * 240 * 4);
  for (let i = 0; i < data.length; i += 4) {
    const c = row[(i / 4) % row.length];
    data.set([c >> 16, (c >> 8) & 255, c & 255, 255], i);
  }
  const bytes = dither({ width: 240, height: 240, data });
  assert.equal(bytes.length, 28800);
  assert.ok(bytes.every((b, i) => b === [0x01, 0x23, 0x56][i % 3]));
  const ctx = {
    createImageData: (w, h) => ({ data: new Uint8ClampedArray(w * h * 4) }),
    putImageData: image => assert.deepEqual(image.data, data),
  };
  draw({ getContext: () => ctx }, bytes);
  for (let i = 0; i < data.length; i++) data[i] = i % 256;
  const valid = code => [0, 1, 2, 3, 5, 6].includes(code);
  assert.ok(dither({ width: 240, height: 240, data }).every(b => valid(b >> 4) && valid(b & 15)));
  assert.throws(() => dither({ width: 239, height: 240, data }));
});

test('search requests public-domain images and skips unusable results', async t => {
  const image = {
    id: 1,
    title: 'Painting',
    artist_title: 'Painter',
    is_public_domain: true,
    image_id: 'a-b',
  };
  t.mock.method(globalThis, 'fetch', async url => {
    const filter = JSON.parse(url.searchParams.get('params'));
    assert.equal(filter.q, 'Cézanne & Monet');
    assert.equal(filter.query.bool.filter[0].term.is_public_domain, true);
    const data = [image, { ...image, image_id: null }, { ...image, is_public_domain: false }];
    return { ok: true, json: async () => ({ data }) };
  });
  const works = await museum(' Cézanne & Monet ');
  assert.equal(works.length, 1);
  assert.equal(works[0].artist, 'Painter');
  assert.equal(works[0].url, 'https://www.artic.edu/artworks/1');
  assert.match(works[0].src, /a-b\/full\/600,/);
});

test('highlights remain searchable when the museum is unavailable', async t => {
  const folder = new URL('../art/chicago/', import.meta.url);
  const catalog = JSON.parse(readFileSync(new URL('catalog.json', folder)));
  t.mock.method(globalThis, 'fetch', async url => {
    if (String(url).endsWith('/catalog.json')) return { ok: true, json: async () => catalog };
    return { ok: false };
  });
  const works = await museum();
  assert.equal(works.length, Object.keys(catalog).length);
  for (const work of works) {
    const name = work.id + '.jpg';
    assert.equal(catalog[name].url, work.url);
    assert.ok(work.src.endsWith('/art/chicago/' + name));
    assert.equal(readFileSync(new URL(name, folder)).readUInt16BE(), 0xffd8);
  }
  const results = await museum('monet');
  assert.equal(results.limited, true);
  assert.ok(results.some(w => w.title === 'Water Lilies'));
});

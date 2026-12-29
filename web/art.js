// All online requests originate on the phone. Keep a small independent catalog
// so highlights still work during museum outages and can change without a reflash.
const collection = 'https://raw.githubusercontent.com/saksham2001/Sputnik-Photoframe/main/art/chicago/';
const institute = 'https://www.artic.edu/';
let picks;

async function readJSON(url) {
  const controller = new AbortController();
  const timeout = setTimeout(() => controller.abort(), 10000);
  try {
    const response = await fetch(url, {
      signal: controller.signal,
      credentials: 'omit',
      referrerPolicy: 'no-referrer',
    });
    if (!response.ok) throw Error('Collection unavailable');
    return await response.json();
  } finally {
    clearTimeout(timeout);
  }
}

async function highlights() {
  if (picks) return picks;
  const catalog = await readJSON(collection + 'catalog.json');
  picks = Object.entries(catalog)
    .filter(([name]) => /^[0-9]+[.]jpg$/.test(name))
    .map(([name, { title, artist }]) => {
      const id = parseInt(name, 10),
        src = collection + name;
      return { id, title, artist, url: institute + 'artworks/' + id, src, thumb: src };
    });
  return picks;
}

export async function museum(query = '') {
  const q = query.trim();
  if (!q) return highlights();
  const params = {
    q,
    limit: 24,
    fields: ['id', 'title', 'artist_title', 'image_id', 'is_public_domain'],
    query: {
      bool: {
        filter: [
          { term: { is_public_domain: true } },
          { exists: { field: 'image_id' } },
          { terms: { artwork_type_id: [1, 18] } }, // Paintings and prints
        ],
      },
    },
  };
  const url = new URL('https://api.artic.edu/api/v1/artworks/search');
  url.searchParams.set('params', JSON.stringify(params));
  try {
    const { data } = await readJSON(url);
    return data
      .filter(
        w =>
          w.is_public_domain === true &&
          Number.isInteger(w.id) &&
          w.title &&
          /^[0-9a-f-]+$/i.test(w.image_id)
      )
      .map(w => {
        const featured = picks?.find(p => p.id === w.id);
        if (featured) return featured;
        const file = size => institute + 'iiif/2/' + w.image_id + '/full/' + size + ',/0/default.jpg';
        return {
          id: w.id,
          title: w.title,
          artist: w.artist_title || '',
          url: institute + 'artworks/' + w.id,
          thumb: file(200),
          src: file(600),
        };
      });
  } catch {
    const list = await highlights();
    const matches = list.filter(w => (w.title + ' ' + w.artist).toLowerCase().includes(q.toLowerCase()));
    matches.limited = true;
    return matches;
  }
}

// E6 packs two pixels per byte. The controller skips ink code 4.
const inks = [[0, 0, 0], [255, 255, 255], [255, 255, 0], [255, 0, 0], null, [0, 0, 255], [0, 255, 0]];

export function draw(canvas, bytes) {
  const ctx = canvas.getContext('2d');
  const image = ctx.createImageData(240, 240);
  for (let i = 0; i < bytes.length * 2; i++) {
    const byte = bytes[i >> 1];
    const color = inks[i % 2 ? byte & 15 : byte >> 4];
    image.data.set(color, 4 * i);
    image.data[4 * i + 3] = 255;
  }
  ctx.putImageData(image, 0, 0);
}

// Serpentine Floyd–Steinberg diffusion.
export function dither({ width, height, data }) {
  if (width !== 240 || height !== 240) throw Error('Expected a 240 × 240 crop');
  const rgb = new Float32Array(data);
  const packed = new Uint8Array((width * height) / 2);
  for (let y = 0; y < height; y++) {
    const dx = y % 2 ? -1 : 1;
    for (let x = dx === 1 ? 0 : width - 1; x >= 0 && x < width; x += dx) {
      const pixel = y * width + x,
        i = pixel * 4;
      let code = 0,
        best = Infinity;
      for (let k = 0; k < inks.length; k++) {
        if (!inks[k]) continue;
        const [r, g, b] = inks[k];
        const score = (rgb[i] - r) ** 2 + (rgb[i + 1] - g) ** 2 + (rgb[i + 2] - b) ** 2;
        if (score < best) {
          best = score;
          code = k;
        }
      }
      packed[pixel >> 1] |= code << (pixel % 2 ? 0 : 4);
      for (let c = 0; c < 3; c++) {
        const error = Math.min(255, Math.max(-255, rgb[i + c] - inks[code][c])) / 16;
        const below = i + c + 4 * width;
        if (x + dx >= 0 && x + dx < width) rgb[i + c + 4 * dx] += 7 * error;
        if (y + 1 === height) continue;
        if (x - dx >= 0 && x - dx < width) rgb[below - 4 * dx] += 3 * error;
        rgb[below] += 5 * error;
        if (x + dx >= 0 && x + dx < width) rgb[below + 4 * dx] += error;
      }
    }
  }
  return packed;
}

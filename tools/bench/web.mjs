// Measures the browser client offline, and prints Markdown tables.
//
//   cmake --build --preset web
//   npm ci --prefix tools/accessibility
//   node tools/bench/web.mjs build-web/bin
//
// It takes the Chrome of this computer, or the program in CHROME, and three minutes. `firefox` or `webkit` as a second
// argument takes that build of Playwright, from `npx --prefix tools/accessibility playwright-core install firefox webkit`.
import { createReadStream } from 'node:fs';
import { createServer } from 'node:http';
import { createRequire } from 'node:module';
import { extname, join, normalize } from 'node:path';

const { chromium, firefox, webkit } = createRequire(new URL('../accessibility/package.json', import.meta.url))('playwright-core');

const TYPES = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm' };
const SETTINGS = 'nanommo:/home/web_user/.config/nanommo/settings.txtpb';
const VISITS = 5;
const FRAMES_MS = 10000;
// Playwright would ask for frames otherwise, which the page counts.
const WAITING = { polling: 20, timeout: 120000 };

const BROWSERS = {
  chrome: {
    name: 'Chrome',
    launch: () =>
      chromium.launch({
        args: ['--mute-audio', '--enable-gpu', '--ignore-gpu-blocklist', '--disable-renderer-backgrounding'],
        ...(process.env.CHROME ? { executablePath: process.env.CHROME } : { channel: 'chrome' }),
      }),
  },
  firefox: {
    name: 'Firefox',
    launch: () => firefox.launch({ firefoxUserPrefs: { 'media.volume_scale': '0.0' } }),
  },
  webkit: { name: 'WebKit', launch: () => webkit.launch() },
};

const [folder, wanted = 'chrome'] = process.argv.slice(2);
const program = BROWSERS[wanted];
if (!folder || !program) {
  console.error('usage: node tools/bench/web.mjs FOLDER_OF_THE_CLIENT [chrome|firefox|webkit]');
  process.exit(2);
}

const server = createServer((request, response) => {
  const path = normalize(new URL(request.url, 'http://localhost').pathname);
  createReadStream(join(folder, path))
    .on('open', () => response.setHeader('content-type', TYPES[extname(path)] ?? 'application/octet-stream'))
    .on('error', () => response.writeHead(404).end())
    .pipe(response);
});
await new Promise((ready) => server.listen(0, '127.0.0.1', ready));

// Runs in the page before its scripts.
function prepare({ key, quality, salt }) {
  const graphics = `quality: QUALITY_${quality} resolution: 1 frame_rate: 60 picked: true density: 1`;
  localStorage.setItem(key, `graphics { ${graphics} }\nprologue_seen: true\n`);

  // The start of each frame and its time on the main thread, in ms. The game asks for the next frame once it has
  // drawn one.
  window.frames = [];
  const ask = window.requestAnimationFrame.bind(window);
  let start = 0;
  let from = 0;
  window.requestAnimationFrame = (draw) => {
    if (from > 0) {
      window.frames.push([start, performance.now() - from]);
      followArrival();
    }
    return ask((refresh) => {
      start = refresh;
      from = performance.now();
      draw(refresh);
    });
  };

  // The loading screen takes a few draws and a land hundreds. Reading its pixels instead would wait for the GPU.
  const LAND = 60;
  let draws = 0;
  for (const name of ['drawArrays', 'drawElements', 'drawArraysInstanced', 'drawElementsInstanced']) {
    const draw = WebGL2RenderingContext.prototype[name];
    WebGL2RenderingContext.prototype[name] = function (...given) {
      ++draws;
      return draw.apply(this, given);
    };
  }
  const followArrival = () => {
    if (!window.shownAt && globalThis.Module?.nanommoShown) {
      window.shownAt = performance.now();
    } else if (!window.landAt && draws > LAND) {
      window.landAt = performance.now();
    }
    draws = 0;
  };

  // GPU drivers keep the compiled form of shaders between runs of a browser, and know a text by its bytes.
  // Asking a shader for its kind would wait for the ones before it.
  if (salt > 0) {
    const gl = WebGL2RenderingContext.prototype;
    const { createShader, shaderSource: give } = gl;
    const vertex = new WeakSet();
    gl.createShader = function (kind) {
      const shader = createShader.call(this, kind);
      if (kind === gl.VERTEX_SHADER) {
        vertex.add(shader);
      }
      return shader;
    };
    gl.shaderSource = function (shader, text) {
      const end = vertex.has(shader) ? 'gl_Position = vec4(salted); return;' : 'discard;';
      const main = `uniform float salted;\nvoid main() {\n  if (salted > ${salt.toFixed(9)}) { ${end} }\n`;
      give.call(this, shader, text.replace(/void main\(\s*(void)?\)\s*\{/, main));
    };
  }
}

// Plays offline in a browser without a history, and gives back what `measure` does with the page.
async function visit({ quality = 'MEDIUM', salt = 0, width = 960, height = 540 }, measure) {
  const browser = await program.launch();
  try {
    const tab = await browser.newPage({ viewport: { width, height } });
    await tab.addInitScript(prepare, { key: SETTINGS, quality, salt });
    await tab.goto(`http://127.0.0.1:${server.address().port}/nanommo_client.html?offline=1`);
    await tab.waitForFunction(() => window.shownAt, null, WAITING);
    return await measure(tab, browser);
  } finally {
    await browser.close();
  }
}

const at = (values, share) => values.toSorted((a, b) => a - b)[Math.floor(share * (values.length - 1))];

// When the loading screen shows, and when it begins to clear.
async function arrival(tab) {
  const times = await tab.waitForFunction(() => window.landAt && [window.shownAt, window.landAt], null, WAITING);
  return times.jsonValue();
}

async function arrivals(salted) {
  const visits = [];
  for (let k = 0; k < VISITS; ++k) {
    visits.push(await visit({ salt: salted ? Math.random() : 0 }, arrival));
  }
  return [0, 1].map((k) => `${(at(visits.map((times) => times[k]), 0.5) / 1000).toFixed(2)} s`).join(' | ');
}

async function framesOn(quality) {
  return visit({ quality, width: 1920, height: 1080 }, async (tab) => {
    await arrival(tab);
    for (let k = 0; k < 3; ++k) {
      await tab.keyboard.press('Escape', { delay: 100 });
      await tab.waitForTimeout(700);
    }
    await tab.evaluate(() => window.frames.splice(0));
    await tab.keyboard.down('e');
    await tab.waitForTimeout(FRAMES_MS);
    await tab.keyboard.up('e');
    const frames = await tab.evaluate(() => window.frames);
    if (process.env.SHOT) {
      await tab.screenshot({ path: `${process.env.SHOT}-${quality.toLowerCase()}.png` });
    }
    const gaps = frames.slice(1).map(([start], k) => start - frames[k][0]);
    const work = frames.map(([, took]) => took);
    return {
      rate: (1000 * gaps.length) / gaps.reduce((a, b) => a + b, 0),
      gap: at(gaps, 0.99),
      work: at(work, 0.5),
      slow: at(work, 0.99),
      heap: await tab.evaluate(() => window.HEAPU8.length / 1e6),
    };
  });
}

const version = await visit({}, (_, browser) => browser.version());
console.log(`${program.name} ${version}\n`);
console.log('| After opening the page | The loading screen | The town |\n|---|---|---|');
console.log(`| With shaders the GPU driver doesn't know | ${await arrivals(true)} |`);
console.log(`| With shaders it knows | ${await arrivals(false)} |\n`);

console.log('| Quality | Frames a second | Between frames, p99 | Main thread, p50 | p99 | WebAssembly heap |');
console.log('|---|---|---|---|---|---|');
for (const quality of ['LOW', 'MEDIUM', 'HIGH']) {
  const { rate, gap, work, slow, heap } = await framesOn(quality);
  const name = quality[0] + quality.slice(1).toLowerCase();
  const ms = [gap, work, slow].map((value) => `${value.toFixed(1)} ms`).join(' | ');
  console.log(`| ${name} | ${rate.toFixed(1)} | ${ms} | ${heap.toFixed(0)} MB |`);
}
server.close();

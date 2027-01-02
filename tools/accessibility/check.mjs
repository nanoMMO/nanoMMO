// Checks the docs and the page of the browser client against WCAG 2.2 A and AA with axe.
//
//   mkdocs build --site-dir site
//   npm ci --prefix tools/accessibility
//   node tools/accessibility/check.mjs site
//
// It takes the Chrome of this computer, or the program in CHROME.
import { readFileSync } from 'node:fs';
import { readFile } from 'node:fs/promises';
import { createServer } from 'node:http';
import { createRequire } from 'node:module';
import { extname, join, normalize } from 'node:path';
import { fileURLToPath } from 'node:url';
import { chromium } from 'playwright-core';

const RULES = ['wcag2a', 'wcag2aa', 'wcag21a', 'wcag21aa', 'wcag22aa'];
const SCREENS = { computer: { width: 1280, height: 900 }, phone: { width: 390, height: 844 } };
const DOCS = ['', 'gameplay/', 'interface/', 'accessibility/', 'servers/', 'ai/', 'decisions/', 'api/'];
const TYPES = {
  '.html': 'text/html',
  '.css': 'text/css',
  '.js': 'text/javascript',
  '.json': 'application/json',
  '.svg': 'image/svg+xml',
};
const SHELL = fileURLToPath(new URL('../../client/ports/web/shell.html', import.meta.url));

const site = process.argv[2];
if (!site) {
  console.error('usage: node tools/accessibility/check.mjs FOLDER_OF_THE_DOCS');
  process.exit(2);
}

const server = createServer(async (request, response) => {
  const path = normalize(new URL(request.url, 'http://localhost').pathname);
  try {
    if (path === '/play/') {
      // Emscripten puts the game in place of the mark.
      const page = (await readFile(SHELL, 'utf8')).replace('{{{ SCRIPT }}}', '');
      response.writeHead(200, { 'content-type': 'text/html' }).end(page);
      return;
    }
    const file = join(site, path.endsWith('/') ? `${path}index.html` : path);
    const bytes = await readFile(file);
    response.writeHead(200, { 'content-type': TYPES[extname(file)] ?? 'application/octet-stream' }).end(bytes);
  } catch {
    response.writeHead(404).end();
  }
});
await new Promise((ready) => server.listen(0, '127.0.0.1', ready));
const root = `http://127.0.0.1:${server.address().port}/`;

const axe = readFileSync(createRequire(import.meta.url).resolve('axe-core/axe.min.js'), 'utf8');
const browser = await chromium.launch(
  process.env.CHROME ? { executablePath: process.env.CHROME } : { channel: 'chrome' },
);
const jobs = [];
for (const page of [...DOCS, 'play/']) {
  for (const screen of Object.keys(SCREENS)) {
    for (const colorScheme of page === 'play/' ? ['dark'] : ['light', 'dark']) {
      jobs.push({ page, screen, colorScheme });
    }
  }
}
const checks = jobs.length;
let broken = 0;

async function check({ page, screen, colorScheme }) {
  const tab = await browser.newPage({ viewport: SCREENS[screen], colorScheme, reducedMotion: 'reduce' });
  const answer = await tab.goto(root + page);
  if (!answer.ok()) {
    throw new Error(`/${page} answers ${answer.status()}`);
  }
  // The scripts of the page wrap the tables and draw the diagrams.
  await tab.waitForTimeout(500);
  await tab.evaluate(axe);
  const { violations } = await tab.evaluate((values) => axe.run({ runOnly: values }), RULES);
  await tab.close();
  for (const { id, help, nodes } of violations) {
    broken += nodes.length;
    console.log(`/${page} on a ${screen}, ${colorScheme}: ${help} (${id})`);
    for (const { target, any, all, none } of nodes.slice(0, 5)) {
      console.log(`    ${target.join(' ')}\n        ${[...any, ...all, ...none][0]?.message ?? ''}`);
    }
  }
}

await Promise.all(
  Array.from({ length: 4 }, async () => {
    for (let job = jobs.shift(); job; job = jobs.shift()) {
      await check(job);
    }
  }),
);
await browser.close();
server.close();
console.log(`${checks} checks, ${broken} elements to fix`);
process.exit(broken === 0 ? 0 : 1);

// AC-SC3 check of the production bundle: ui/dist holds no png/jpg/gif/webp/bmp files and no `data:image/` raster
// URIs (§5.1, §9.5: no raster images), and none of the test build's code (SPEC §10: the test doubles exist only
// in test builds).
//
//   node web/check-dist.mjs [dir]     default dir: ui/dist; exit code 1 lists every problem
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const RASTER_FILE = /\.(png|jpe?g|gif|webp|bmp)$/i;
// Any image data URI except SVG (a vector format).
const RASTER_URI = /data:image\/(?!svg\+xml)[a-z0-9.+-]*/gi;
const TEXT_FILE = /\.(html?|js|mjs|css|svg|json|map|txt|webmanifest)$/i;
const TEST_FILE = /^vtx3-test-.*\.js$/;
const TEST_MARKER = '__vtx3Test';

/** @param {string} dir @returns {string[]} */
function files(dir) {
  /** @type {string[]} */
  const out = [];
  for (const e of fs.readdirSync(dir, { withFileTypes: true })) {
    const p = path.join(dir, e.name);
    if (e.isDirectory()) out.push(...files(p));
    else out.push(p);
  }
  return out;
}

/**
 * @param {string} dir
 * @returns {string[]} problems found (empty: the bundle passes)
 */
export function checkDist(dir) {
  if (!fs.existsSync(path.join(dir, 'index.html'))) return [`${dir} has no index.html (run npm run build)`];
  /** @type {string[]} */
  const problems = [];
  for (const f of files(dir)) {
    const rel = path.relative(dir, f);
    if (RASTER_FILE.test(f)) problems.push(`raster file ${rel}`);
    if (TEST_FILE.test(path.basename(f))) problems.push(`test-build file ${rel}`);
    if (!TEXT_FILE.test(f)) continue;
    const text = fs.readFileSync(f, 'utf8');
    for (const m of text.matchAll(RASTER_URI)) problems.push(`raster data URI "${m[0]}" in ${rel}`);
    if (text.includes(TEST_MARKER)) problems.push(`test-build code (${TEST_MARKER}) in ${rel}`);
  }
  return problems;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
  const dir = path.resolve(process.argv[2] ?? path.join(root, 'ui', 'dist'));
  const problems = checkDist(dir);
  if (problems.length > 0) {
    for (const p of problems) console.error(`AC-SC3: ${p}`);
    process.exit(1);
  }
  console.log(`AC-SC3: ${path.relative(root, dir) || dir} has no raster images and no test-build code`);
}

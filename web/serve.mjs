// `npm run web` / `npm run preview` (SPEC §15.2): the Vite dev server for ui/ (or `vite preview` of ui/dist)
// on http://localhost:5173 with a strict port and the cross-origin isolation headers (ui/vite.config.ts).
//
//   node web/serve.mjs              npm run web: dev server; needs the WASM build in ui/public (web/build.sh)
//   node web/serve.mjs --preview    npm run preview: serves ui/dist (npm run build after web/build.sh)
//   node web/serve.mjs --test       test build (SPEC §10): serves web/test/vtx3-web.js in place of the page
//                                   module, adding the Web MIDI double and the AnalyserNode tap
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { createServer, preview } from 'vite';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const args = new Set(process.argv.slice(2));
const isPreview = args.has('--preview');
const isTest = args.has('--test');
const PORT = 5173;
const WASM_BUILD = ['vtx3-core.js', 'vtx3-core.wasm', 'vtx3-web.js', 'vtx3-web-engine.js'];

/** @param {string} message */
function fail(message) {
  console.error(`VTX-3: ${message}`);
  process.exit(1);
}

/** @param {string} dir */
function missingIn(dir) {
  return WASM_BUILD.filter((f) => !fs.existsSync(path.join(dir, f)));
}

if (isPreview) {
  const dist = path.join(root, 'ui', 'dist');
  if (!fs.existsSync(path.join(dist, 'index.html'))) {
    fail('ui/dist does not exist. Run web/build.sh, then npm run build, then npm run preview.');
  }
  const missing = missingIn(dist);
  if (missing.length > 0) {
    fail(`ui/dist has no WASM build (${missing.join(', ')} missing). Run web/build.sh, then npm run build again.`);
  }
} else {
  const missing = missingIn(path.join(root, 'ui', 'public'));
  if (missing.length > 0) {
    fail(`the WASM build is missing in ui/public/ (${missing.join(', ')}). Run web/build.sh first, then npm run web.`);
  }
}

const isolationHeaders = {
  'Cross-Origin-Opener-Policy': 'same-origin',
  'Cross-Origin-Embedder-Policy': 'require-corp',
};

/** Test build: the page module and the test doubles come from web/test/. */
function testBuildPlugin() {
  const testDir = path.join(root, 'web', 'test');
  /** @type {import('vite').Connect.NextHandleFunction} */
  const handler = (req, res, next) => {
    const url = (req.url ?? '').split('?')[0];
    let file = null;
    if (url === '/vtx3-web.js') file = path.join(testDir, 'vtx3-web.js');
    else if (/^\/vtx3-test-[a-z0-9-]+\.js$/.test(url)) file = path.join(testDir, url.slice(1));
    if (file === null || !fs.existsSync(file)) {
      next();
      return;
    }
    res.statusCode = 200;
    res.setHeader('Content-Type', 'text/javascript; charset=utf-8');
    res.setHeader('Cache-Control', 'no-store');
    for (const [k, v] of Object.entries(isolationHeaders)) res.setHeader(k, v);
    res.end(fs.readFileSync(file));
  };
  return {
    name: 'vtx3-web-test-build',
    /** @param {import('vite').ViteDevServer} server */
    configureServer(server) {
      server.middlewares.use(handler);
    },
    /** @param {import('vite').PreviewServer} server */
    configurePreviewServer(server) {
      server.middlewares.use(handler);
    },
  };
}

const inline = {
  configFile: path.join(root, 'ui', 'vite.config.ts'),
  mode: isTest ? 'test' : isPreview ? 'production' : 'development',
  plugins: isTest ? [testBuildPlugin()] : [],
  server: { port: PORT, strictPort: true, headers: isolationHeaders },
  preview: { port: PORT, strictPort: true, headers: isolationHeaders },
};

try {
  if (isPreview) {
    const server = await preview(inline);
    server.printUrls();
  } else {
    const server = await createServer(inline);
    await server.listen();
    server.printUrls();
  }
} catch (e) {
  const message = e instanceof Error ? e.message : String(e);
  if (/already in use|EADDRINUSE/i.test(message)) {
    fail(`port ${PORT} is already in use. Stop the program that uses it (for example another npm run web) and try again.`);
  }
  fail(message);
}

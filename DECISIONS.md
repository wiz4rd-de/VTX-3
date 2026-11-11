# VCX3 decisions

Every choice the spec leaves open (§14), every gap filled under the KICKOFF rule, every conflict between spec parts, and
every retuned (D) constant. Each entry: **what**, **why**, **spec section**. Append to your own section only.

## Toolchain and pinned versions

- Branch: all work is committed on `develop/vcx3`; `main` is left for the owner to merge into (owner git rule: never
  commit on the default branch). Spec: KICKOFF "Setup".
- JUCE 9.0.5 (tag `9.0.5`, commit `d60b7a78030661574a615b586d9325ba7a7fa7dd`), latest 9.x release tag on 2026-11-11, as
  git submodule `third_party/JUCE`, unmodified. Spec: R-L2.
- Catch2 v3.9.1. Spec: §14.
- emsdk / emcc 6.0.13 (the WASM goldens of AC-E1.3 depend on this pin). Spec: §14, §15.2.

## Engine (core/organ)

## Engine output stages (decimator, overdrive, tone, rotary, output)

## Panel model, MIDI, text, files, state

## UI

### Toolchain, bundle, fonts
- **npm pins (exact, no ranges; `package-lock.json` committed):** svelte 5.57.3 (the only runtime dependency, shipped in
  the bundle), vite 8.3.7, @sveltejs/vite-plugin-svelte 7.3.1, vitest 5.1.0, svelte-check 4.7.8, typescript 6.0.3,
  @tsconfig/svelte 5.0.8, @types/node 22.20.5, @playwright/test 1.65.0. Node ≥ 22.12. TypeScript stays on 6.x because
  svelte-check 4.7.8 supports TypeScript 5–6 only; vite 8.3.8 was published on the day of pinning, so 8.3.7 was taken.
  Spec: §14, R-L2.
- **One npm project at the repository root** (`package.json`, lock file); Vite root is `ui/`, output `ui/dist`. Scripts:
  `build` (vite build → `ui/dist`), `test` (Vitest), `check` (svelte-check with `--fail-on-warnings`),
  `test:contrast`, `ui:harness`, `ui:screenshots`. `npm run web` is left to the web-build slice. Spec: §15.1, §15.2.
- **Bundle:** `base: './'` (relative asset paths, so JUCE's resource provider and Vite serve the same files),
  `assetsInlineLimit: 0` (fonts stay files), no module-preload polyfill, one JS and one CSS chunk. No raster files and no
  `data:image/` URIs exist anywhere in `ui/` (AC-SC3). The Vite config already sends COOP/COEP on `vite` and
  `vite preview` with port 5173 strict, ready for `npm run web`. Spec: §9.4, §9.5, §15.2.
- **Fonts:** the latin subsets `barlow-condensed-latin-500-normal.woff2`, `barlow-condensed-latin-600-normal.woff2` and
  `oswald-latin-500-normal.woff2` were copied unmodified from @fontsource/barlow-condensed 5.3.0 and @fontsource/oswald
  5.3.0 (SIL OFL 1.1, the packages' licence files are `ui/src/fonts/OFL-*.txt`). The packages themselves are not
  dependencies. The latin subsets carry no vulgar fractions, so footages (5⅓′, 2⅔′ …) are composed as whole number +
  superscript/subscript with U+2044, and ◀ ▶ are drawn as SVG triangles. Spec: §11, R-L2.
- **Theme:** `ui/src/theme.css` holds exactly the 16 §11 tokens (a Vitest test compares them). Shading (chrome rims, wood
  grain, cap bevels, dimming) uses gradients between tokens and black/white at reduced opacity; no other colours.
  Spec: §11.

### Layout and look (§14 visual latitude)
- Wood end cheeks 16 px wide over the full height, with a deterministic vector grain; the black panel starts at
  y = 58 below the registration bar, which is drawn in `--overlay` with a thin border (the "addition" strip). Thin rules
  separate the sections. Knob rows at y = 172 and 330; two-column sections place columns at 24 % / 76 % of the box width.
  Drawbar slot at y = 96, caps 40 px high; position p moves the cap 30·p px (240 px travel); the shaft shows the numbers
  1…p, p next to the slot. Selector buttons at y = 405, 72 px apart. LEDs are 8 × 4 px inside the top of the button.
  Spec: §5.2, §11.
- **Gap:** §5.2 names no section headers except UPPER/LOWER. A printed `PERCUSSION` header was added to the Percussion box
  because its VOLUME knob is otherwise indistinguishable from the master VOLUME. It is artwork only (no state, no
  control). Spec: §5.2, KICKOFF "When something is unclear".
- Scale: `transform: scale(s)` of the 1400 × 480 canvas, centred with the letterbox in `--body`; desktop
  s = clamp(fit, 0.5, 2); web s = clamp(min(fit, zoom/100 or 2 for Fit), 0.5, 2), and the page scrolls below 50 %.
  Overlays are a second 1400 × 480 layer with the same transform, so the 900 × 420 box sits at (250, 30) logical px over
  a full-window dimmer. Spec: §5.1, §4.4.
- Before the first snapshot only the empty panel artwork renders (no controls, no text), so no value shows before the
  core has sent its state. Spec: R-S3.
- Tooltip: 350 ms hover delay, immediate while dragging, anchored above the control, `--legend` on `--tooltip`, text
  exactly as received from the core. Spec: R-P3, §14.

### Names, roles, Tab order (R-U3)
- **Conflict:** §5.2 calls the speed button "SLOW/FAST button", the R-P3 example shows `SPEED: FAST`. By KICKOFF the
  §5.2 table (a rule) wins over the example, so the button's printed legend and ARIA name are `SLOW/FAST`; its tooltip
  is whatever string the core sends. Likewise the percussion buttons print and are named `4′` and `2⅔′` (§5.2 text,
  U+2032 prime and U+2154). Drawbar and knob ARIA names are the §4.6 display names (`Upper 16'`, `Percussion volume`).
  Bar buttons: `◀`, `▶`, `STORE`, `MANAGER`, `SETTINGS`; the slot button's name is its text (`12 GOSPEL`). Spec: §2
  "Legend", §5.2, R-P3, R-U3.
- Knobs and drawbars are `role="slider"` (value text = the core's tooltip string); toggles are buttons with
  `aria-pressed`; selector buttons are `role="radio"` buttons inside a `radiogroup` named `Upper selector` /
  `Lower selector`, each in the Tab order (every control receives focus once, AC-U3.1). DOM order is generated from the
  same section model as the Tab-order list (`ui/src/tabOrder.ts`), so no positive tabindex exists. Spec: R-U3.
- Every control and overlay element carries a stable `data-testid` (`ctl-<param>`, `ctl-u_sel_2`, `bar-store`,
  `manager-row-9`, `trim-input-trim_law`, …) for the Playwright suites; nothing test-only is in production code.
- Every button, select and checkbox carries an explicit `tabindex="0"`: macOS WebKit (WKWebView of the desktop build,
  and Safari) by default lets Tab reach only text fields and explicitly tabbable elements, which would skip every
  button. Spec: R-U3.
- Overlays: focus moves into the overlay (the manager list first); the overlay handles Tab / Shift+Tab itself, in
  reading order, wrapping at the ends; focus returns to the previously focused element on close. A click (not pointer-down) on the dimmer closes, so
  the whole click lands on the dimmer and reaches no control beneath. Spec: R-U3, §5.4, §5.5.

### Pointer and keyboard details (R-U1, R-U1a, R-K2, R-U2)
- Drags compute `start + trunc(distance / px-per-unit)` from the last base point; pressing or releasing Ctrl/Cmd mid-drag
  re-bases at the current position so the value does not jump. Distances are CSS px ÷ current scale. Spec: R-U1.
- Wheel: a line- or page-mode event is one notch; pixel-mode deltas accumulate per control and give one notch per 100
  CSS px, keeping the remainder; reversing direction restarts the accumulation. The wheel delta is not divided by the
  canvas scale (it is not a pointer distance; one hardware notch stays one notch at every zoom). Shift+wheel delivered
  as horizontal scrolling counts. Ctrl+wheel (trackpad pinch) over a knob or drawbar is consumed but changes nothing.
  Spec: R-U1.
- The store is never written optimistically. Relative changes (wheel, arrow keys, Service Up/Down) that arrive faster
  than the core's echo stack on the last value sent (`ui/src/inflight.ts`); an echo of an unrelated value (e.g. a CC)
  wins. Unchanged values are not sent. Spec: R-S3, R-P2.
- Typed entry: double-click opens a field pre-filled with the core's "v shown and typed" text; Enter or leaving the
  field sends the raw text to the core (which parses, rounds, clamps or ignores it, R-P3); Esc reverts. Service fields
  likewise send raw text; Up/Down send ±1 step; Esc in a Service field closes the overlay without committing.
  Spec: R-U1, §5.5, R-P3 ("parsing is one set of functions in the core").
- With Ctrl, Cmd/Meta or Alt held, no map key acts (including M/F9 and the octave keys); key-ups always release.
  Notes above 96 are held silently so their key-up does nothing. Shortcuts and the overlay-closing Esc are suspended
  while a text field is focused (Option+letter types characters on macOS; Esc there reverts the field). Alt shortcuts act
  on auto-repeat. A focused checkbox (Web MIDI inputs) toggles with Enter, because Space is the footswitch while play is
  on. Spec: R-K2, R-U2.
- Keyboard play off → all held keys released, triggered both by M/F9 and by the store seeing the setting turn off.
  `pagehide` stands in for "the editor closes" (the native side releases computer-keyboard notes as well, F-7).
  Spec: R-K2.

### Manager, notices, files (§5.3, §5.4, F-5)
- The list is `role="grid"` with one row per slot (`aria-selected`, `aria-current` on the current slot) and
  `aria-activedescendant`, so the rename field may sit in a grid cell. Pointer-down selects a row; a move of 4 logical
  px starts a row drag (pointer events with capture, not HTML5 drag and drop, which would mix with file drops); the list
  auto-scrolls near its edges; the drop target is outlined. Spec: §5.4.
- Rename sends the raw text with no `maxlength` (a UTF-16 limit would cut `é😀abcdefghijklm` wrongly); the core
  normalises. Enter, leaving the cell or closing the overlay commits; Esc reverts and keeps the manager open.
- Notices and status messages are shown verbatim as the core sends them (the core shortens file names, `text.h`). One
  notice exists at a time and renders in the manager while it is open, otherwise in the bar; status messages show in the
  bar only when no notice shows, in §5.3 order; the Settings status line shows the "Could not save state" status.
- File drops: only the first file; ignored before the web start gesture; the manager opens first. The file's bytes go to
  the core (`import`, base64); a file over 1 MiB is sent truncated to 1 MiB + 1 byte so the core rejects it with its own
  notice without the UI parsing anything. Web Load file… uses a file input (Cancel fires nothing); web exports arrive as
  a `download` message whose text the UI saves.
- Web MIDI device names longer than 40 characters are shortened in the middle; the full name is the checkbox's ARIA
  name and the label's tooltip. With Web MIDI available but no inputs the section shows its heading and no rows.
  Spec: §5.5, §8.

### Bridge (docs/ARCHITECTURE.md §12)
- `ui/src/bridge.ts` holds the `Transport` interface (`send(json)`, `listen(handler)`), `JuceTransport` (desktop:
  `window.__JUCE__.backend.emitEvent("vcx3", json)` / listener on `"vcx3"`) and `PortTransport` (web:
  `port.postMessage(json)` both ways), and the `Bridge`, which implements every UI action as one §12 message and writes
  the store only from decoded messages. `ui/src/protocol.ts` is the only module that knows message shapes; it accepts
  JSON strings or parsed objects and `{"t":"batch","m":[...]}`, and drops malformed messages. Messages other than
  `snapshot` (and the page's `midi_inputs`) are ignored until the first snapshot. Spec: R-S3, §9.4.
- Web MIDI (`midi_inputs` in, `midi_enable` out) travels over the same transport; the page answers it, so the port the
  page hands to the UI must reach both the page and the worklet (e.g. a MessageChannel the page forwards).
- **Web page seam (not in §12):** `ui/src/main.ts` mounts the desktop UI when `window.__JUCE__` exists; otherwise it runs
  the §5.6 environment checks and then imports the page's engine module `vcx3-web.js` (served next to `index.html`,
  i.e. built into `ui/public/` by the web slice), whose `loadEngine()` resolves to `{ port, services: { start() } }`
  (`start` runs on the dismissing gesture: resume audio, request Web MIDI). A missing module or a rejected
  `loadEngine()` shows the WebAssembly problem screen; a rejection with `WebProblem` shows its own text.
- Bulk releases (blur, play off, text focus, page hide) send one `release_keys` when computer-keyboard keys are held;
  single key-ups send `key … on:false` with the note stored at key-down.
- **Gap:** §12 has no message for a file the page could not read (the bytes never reach the core). The UI then shows
  the notice "Could not read ‹file name›" itself, with the same 40-character middle shortening. Spec: §5.4.
- Type-in fields pre-fill with the core's `typed` text; Service fields show `display` (`0.70 Hz`) and switch to `typed`
  (`0.70`) while focused.

### Web start card and problem screens (§5.6)
- The card covers the window; it is dismissed by a click (the full pointer-down/up/click sequence is swallowed) or by a
  key-down, whose key-up is swallowed too. Esc does not dismiss it: browsers do not count Esc as a user activation, so
  audio could not start from it. LEDs stay dark until the gesture.
- Problem texts (UI replaced): not cross-origin isolated → "VCX3 needs to be opened from http://localhost:5173
  (cross-origin isolation is off). Start it with npm run web."; no AudioWorklet → "VCX3 needs a browser with AudioWorklet
  support. Open it in current Chrome or Edge, or in Safari 17 or later."; engine/WASM load failure → "VCX3 could not load
  its audio engine (WebAssembly). Run web/build.sh, then start the page again with npm run web."

### Tests
- Vitest (`ui/test/*.test.ts`, Node environment): AC-K1.1 and AC-K2.1 against `keyboard.ts`, AC-U2.1 shortcut mapping,
  R-U1 pointer/wheel/key laws incl. the AC-U1.1 numbers, the R-U3 Tab-order model, §5.1 scale rule, §5.2 geometry,
  store/bridge behaviour through a test-only fake core (`ui/test/fake/`), and the AC-U3.1 contrast check.
- `ui/scripts/contrast.mjs` (WCAG 2 relative-luminance ratio, parses `theme.css`): `--legend` on `--overlay` 12.95:1,
  `--legend` on `--tooltip` 15.76:1. Runs as `npm run test:contrast` and inside Vitest.
- `ui/test/harness/` (own Vite config, port 5174) mounts the real UI sources against the fake core for screenshots
  (`npm run ui:screenshots <dir-outside-the-repo>`); it is not part of `ui/dist`.

## Plugin and standalone

## Web build

## CI, licences, benchmarks

## Spec conflicts

## Retuned (D) constants

# VTX-3 — Product Spec

Nov 11, 2026 · Marco Funk · v1.2 (ambiguity-reviewed; every change from v1.1 is listed in `VTX3-REVIEW.md`) · v1.3 Nov 30, 2026: R-E10 overdrive pot law, OD 0 is linear · v1.4 Nov 30, 2026: soft op-amp rails (R-E10) and output knee (R-E12) (`DECISIONS.md`, "Owner changes") · v1.5 Dec 22, 2026: product renamed to VTX-3 (`DECISIONS.md`, "Owner changes") · v1.6 Dec 22, 2026: panel layout and look after the owner's photo of the hardware, and a canvas width that depends on the mode (§4.4, §5.1, §5.2, §7.7, §11, F-6; `DECISIONS.md`, "Owner changes") · v1.7 Dec 22, 2026: build on AudioPluginsCore, whole-band aliasing limit (R-E1, R-L2, AC-E1.5; `DECISIONS.md`, "Owner changes") · v1.8 Dec 22, 2026: "Top filters" setting, a gentler alternative for the top keys of 5⅓′ and 2⅔′, off by default (§4.4, §4.7, §5.5, R-E4a; `DECISIONS.md`, "Owner changes")

This is the single source of truth for building VTX-3. Sections 1–13 and 15 are decided. §14 lists what is deliberately left to the implementer. Anything this spec does not cover is handled by the rule in KICKOFF.md: choose the simplest behaviour consistent with the overview, glossary and existing rules — the one that adds no new state, setting or UI — record it in `DECISIONS.md`, and continue.

## Preface: what the documents give, and what is decided here

The basis was a set of research notes and the instrument's service manual: the harp charts and the main-board schematic were read directly for R-E4 and R-E6. **Those sources are not supplied to the implementer and are not needed.** Every value the build needs is in this spec. Do not search for, download or use any service manual, schematic, owner's manual or other material about the original instrument.

Every engine constant in §7 carries a provenance, and the provenance decides what a test may pin:

- **(R)** the manufacturer's printed words or calibration target;
- **(S)** transcribed from the schematic;
- **(C)** computed from (R)/(S) values by arithmetic, or from (D) values where marked "C from D";
- **(D)** decided in this spec, because the record is silent, illegible or was not transcribed.

| Block | Established (R / S / C) | Decided (D) |
| --- | --- | --- |
| Tone generator | one master oscillator, top-octave divider, ÷2 chains, all tones phase-locked; 97 tones from 32.70 Hz; top octave C♯ 4435 Hz … C 8372 Hz; nothing above 8372 Hz; TUNE ±50 cents | clock 2 000 240 Hz and the divisor set; top-octave duty 50 %; start phases |
| Keying | serial key scan in a 65-bit frame; percussion single trigger; key click multiple trigger | frame length 2.6 ms; hard keying; linear bus sum |
| Harp matrix and buses | the full key → tone → bus table of R-E4: nine footages × five buses, single foldback on 1⅗′, 1⅓′ and 1′, the chip output and fixed filter of every bus | which of the five top-octave buses carries F8′ (2′, from a faint mark on the drawing) |
| Fixed filters | all 45 filters: 39 kΩ, C1, C2, C3, 390 kΩ / 270 kΩ positions | — |
| Footage summers | feedback resistor, coupling capacitor and all 45 input resistors | — |
| Mixer, presets | 100 kΩ mix resistors, 33 kΩ feedback, presets I / II / III, 1 ms switching | drawbar law 3 dB per step; absolute signal level |
| Percussion | 4′ and 2⅔′, added not stolen, 22 µF, 500 kΩ A pot + 4.7 kΩ, ratio 5:1–7:1 | envelope shape, pot law, VCA law |
| Key click | noise burst, 4 ms, 0.5–0.7 V at the output | noise distribution, one-shot not retriggerable, burst amplitude (calibrated, R-E9) |
| Overdrive | one op-amp stage, silicon diodes, 1 MΩ + 1 MΩ B pot, ≈ 500 kΩ input | the feedback topology and diode parameters |
| Tone control | active Baxandall, flat at centre | shelf frequencies and range |
| Rotary effect | two-band BBD chorus with tremolo on the high band; all in/out filter values; fast periods 145 ms / 130 ms; speed-change time constants | clock centres, sweep depth, slow rates, AM depth, mix gains (all exposed as service trims, §4.4) |

What this means for a one-shot build: the dry organ is a structural model (counter chain, lookup table, 45 fixed filters, resistor sums) that is exact where the manual is exact. Every (D) constant is one named value in `core/organ/constants.h`, and the tables of R-E4 and R-E6 live in one data file `core/organ/harp_table.h`, so a later transcription or measurement replaces them without touching logic.

**Precedence when numbers collide.** If an acceptance criterion that asserts an (R), (S) or (C) value cannot be met with the (D) constants as written, that (D) constant is retuned by the smallest change that passes, and the new value and the reason go into `DECISIONS.md` and `constants.h`. (R), (S) and (C) values and the formulas of §7 are never changed to make a test pass. Acceptance criteria that assert a (D) value, or a value computed from (D) values, assert the value computed from `constants.h`, so they follow a retuned constant. The tables of §4.5, §4.6, §5.2 and §7 are rules, not examples.

The target is the 1979 instrument itself, not a tonewheel organ: phase-locked square-wave dividers, octave-banded filters, one high foldback, added percussion, a noise-burst key click, no vibrato scanner, and a BBD chorus standing in for a rotary speaker. Nothing in this spec "corrects" those traits.

## 1. Overview

VTX-3 is a fully polyphonic virtual divide-down organ that reproduces the sound and the front-panel workflow of the Korg CX-3 (1979) and, as a second instrument mode, its two-manual sibling. (The names appear only in this spec; R-L5 keeps them out of the product.) One signal path (tone generator → 45 fixed filters → drawbars or presets, percussion, key click → overdrive → bass/treble → rotary effect → volume) is modelled from the service-manual schematics.

VTX-3 runs in three builds, from one engine and one UI:

- a standalone desktop app;
- a VST3/AU instrument plugin;
- a locally hosted web page.

The core loop is: pick a registration → play it (MIDI, computer keyboard or DAW) → move drawbars and knobs on the panel → store the registration to a slot → load and save banks.

Added to the hardware, and nothing else: MIDI control and host parameters; computer-keyboard play; a registration memory of 64 slots with registration and bank files; an optional stereo output of the rotary effect; an optional gentler filtering of the top keys of 5⅓′ and 2⅔′ (R-E4a); Dual mode (a second manual with its own drawbars); the Settings and Service overlays of §5.5.

## 2. Glossary

Every term below is used with exactly this meaning in the rest of the spec.

| Term | Definition |
| --- | --- |
| **Mode** | The instrument variant: **Single** (one manual) or **Dual** (upper and lower manual). Also "instrument mode". |
| **Manual** | One 61-key keyboard with its own tone-generator board: **upper** (both modes) and **lower** (Dual only). |
| **Key** | One of the 61 keys of a manual, numbered 1–61. Key *k* is MIDI note 35 + *k* (key 1 = note 36, key 61 = note 96). |
| **Source** | Something that can hold a key down: each of the 16 MIDI channels (all MIDI inputs merged; in the plugin, the host's MIDI), and the computer keyboard. 17 sources in total. |
| **Footage** | One of the nine pitch registers: 16′, 5⅓′, 8′, 4′, 2⅔′, 2′, 1⅗′, 1⅓′, 1′ (panel order, left to right). |
| **Tone** | One of the 97 square waves of the tone generator, numbered t = 0 (C1) … 96 (C9). Tone t has the pitch of MIDI note 24 + t. |
| **Bus** | One of the 45 summing lines of a manual, identified by (footage, bus number 1–5). Each bus carries the keyed tones of one footage in one frequency band (R-E4). |
| **Fixed filter** | The filter that follows one bus (R-E5). |
| **(P) output** | The output of a footage summer before the drawbar (R-E6). |
| **Drawbar** | A nine-position slider, positions 0–8, one per footage and manual. |
| **Selector** | The four-way choice per manual of what feeds the mixer: DRAWBAR, I, II or III (the last three are the fixed presets). |
| **Registration** | The 30 fields of §4.1: everything on the panel except TUNE and VOLUME. |
| **Registration name** | 0–12 characters, ASCII 0x20–0x7E (§4.3). |
| **Panel state** | The registration currently sounding and being edited, plus its name. |
| **Slot** | One of the 64 memory positions, numbered 1–64. |
| **Current slot** | The slot the panel state was last selected from or stored to. |
| **EDITED / CLEAN** | EDITED: a registration field changed, or a `.vtx3` file was loaded, since the last slot selection or store. Otherwise CLEAN (R-P2). |
| **Bank** | All 64 registrations with names. |
| **Free slot** | A slot whose registration equals the INIT registration (R-P4) and whose name is `INIT`. |
| **Performance setting** | A value that is not part of a registration (§4.2). |
| **Setting** | An option of §4.4. |
| **Service trim** | One of the six (D) constants exposed in the Service overlay (§4.4). |
| **Frame** | The key-scan period of 2.6 ms (R-E3). A **frame boundary** is the start of a frame, at the host sample given by R-E1. |
| **Voice path** | Everything from the tone generator to the tone-control output; it runs at 4× the host rate (R-E1). |
| **Rotary effect** | The two-band modulated-delay effect of R-E11. "Rotor" names one of its two bands: **low rotor**, **high rotor**. |
| **Front panel** | The UI reproducing the hardware (§5). |
| **Overlay** | The registration manager, Settings or Service modal. At most one overlay is open at a time. |
| **Notice** | A one-line message shown for 4 s (§5.3). |
| **Status message** | A one-line message that stays while its condition lasts (§5.3). |
| **Legend** | For a knob or drawbar: its host display name of §4.6 (`Upper 8'`, `Percussion volume`, `Volume`). For a button: its name `4′`, `2⅔′`, `ROTARY ON`, `SLOW/FAST`, `DRAWBAR`, `I`, `II` or `III` (the panel prints it with a group legend, §5.2). |
| **Core** | The C++ library `vtx3_core` that owns all organ and panel state (§9.4). |
| **Host** | The DAW running the plugin. |
| **Volt** | The engine's signal unit. All levels in §7 are volts at the named circuit node. |
| **Character** | One Unicode code point. No Unicode normalisation is applied. |
| **round(x)** | Round to the nearest integer, halves away from zero. Used everywhere this spec says "round". |

## 3. Actors & access

- **One local user.** No accounts, no sign-in, no network features; VTX-3 never makes a network request at runtime. The web build loads its files from localhost only; the desktop builds load the UI from resources embedded in the binary (§9.4).
- **Host (plugin build).** Automates the host parameters (§4.6), saves and restores state per instance, and sends MIDI.
- **External MIDI devices.** Send notes, controllers and program changes. VTX-3 never transmits MIDI.
- **Several instances.** Plugin instances are independent. Two standalone processes or two browser tabs run independently and share saved state; the last writer wins.

## 4. Data model

### 4.1 Registration

| Field | Parameter | Range | INIT |
| --- | --- | --- | --- |
| U1–U9 | Upper drawbars 16′, 5⅓′, 8′, 4′, 2⅔′, 2′, 1⅗′, 1⅓′, 1′ | 0–8 each | 8 8 8 0 0 0 0 0 0 |
| US | Upper selector | 0 DRAWBAR, 1 I, 2 II, 3 III | 0 |
| L1–L9 | Lower drawbars, same order | 0–8 each | 0 0 8 8 0 0 0 0 0 |
| LS | Lower selector | 0–3 as US | 0 |
| P4 | Percussion 4′ on | 0–1 | 0 |
| P3 | Percussion 2⅔′ on | 0–1 | 0 |
| PV | Percussion volume | 0–127 | 100 |
| PD | Percussion decay | 0–127 | 40 |
| KC | Key click | 0–127 | 40 |
| OD | Overdrive | 0–127 | 0 |
| BA | Bass | 0–127, 64 = centre | 64 |
| TR | Treble | 0–127, 64 = centre | 64 |
| RO | Rotary on | 0–1 | 0 |
| RF | Rotary fast | 0 SLOW, 1 FAST | 0 |

That is 9 + 1 + 9 + 1 + 2 + 2 + 4 + 2 = **30** fields. All fields are stored as written. When a state blob (§4.7) holds a value outside its range, that field is read as its INIT value; files (§4.5) with such a value are rejected instead. In Single mode L1–L9 and LS are kept, have no effect and are not shown; switching Single → Dual → Single is lossless.

### 4.2 Performance settings (not in a registration)

| Setting | Range | Default |
| --- | --- | --- |
| Volume | 0–127 | 100 |
| Tune | 0–127, 64 = 0; cents = (v − 64) × 50/64 | 64 |
| Expression | 0–127 (CC11 only; no panel control) | 127 |
| Upper receive channel | ALL, 1–16 | ALL |
| Lower receive channel (Dual) | 1–16 | 2 |

Volume, Tune and the two channels are saved in state. Expression is not saved and is 127 at every start and after `prepare`.

### 4.3 Bank, panel state and names

- One bank of 64 slots always exists. On first run it holds the default bank (§15.3).
- On first run the panel state is slot 1, CLEAN.
- **Names.** Each slot and the panel state carry a registration name of 0–12 characters (ASCII 0x20–0x7E), stored without trailing spaces. Every name entering VTX-3 (typing, pasting, files) is normalised in this order: decode UTF-8 (each byte of an invalid sequence counts as one character); each character outside 0x20–0x7E becomes one `?`; truncate to 12 characters; remove trailing spaces. An empty name is allowed and shown blank. Normalisation is one function in the core; the UI sends raw text and shows the result.
- Selecting a slot copies the slot's name to the panel state. Storing copies the panel-state name to the slot. Loading a `.vtx3` file sets the panel-state name from the file.
- Renaming a row in the registration manager changes that slot's name; if that slot is the current slot, the panel-state name changes too. Renaming never sets EDITED. There is no other way to change the panel-state name.

### 4.4 Settings and service trims

| Setting | Values | Default | Saved in |
| --- | --- | --- | --- |
| Mode | Single / Dual | Single | state |
| Rotary output | Mono / Stereo (R-E11) | Mono | state |
| Top filters | Original / Gentle (R-E4a) | Original | state |
| Computer keyboard play | on/off | on (standalone, web), off (plugin) | state |
| Zoom | Fit, 50–200 % in steps of 10 | Fit | state (with the last desktop window scale) |
| Audio/MIDI devices | standalone: JUCE's standard device selector (output device, sample rate, buffer size, MIDI inputs); web: Web MIDI inputs (checkboxes) | standalone: system default output, all MIDI inputs; web: all inputs. A MIDI input seen for the first time is enabled. | standalone: the JUCE standalone properties file; web: IndexedDB key `devices` (the IDs of the inputs the user unchecked) |

**Service trims** (Service overlay, §5.5; saved in state; global, not part of a registration):

| Trim | Range, step | Default | Shown as | Constant |
| --- | --- | --- | --- | --- |
| Low rotor slow rate | 0.20–2.00 Hz, 0.01 | 0.70 Hz | `0.70 Hz` | `ROT_SLOW_LOW_HZ` |
| High rotor slow rate | 0.20–2.00 Hz, 0.01 | 0.83 Hz | `0.83 Hz` | `ROT_SLOW_HIGH_HZ` |
| Low rotor depth | 0–200 %, 1 | 100 % | `100 %` | scales m_low of R-E11 |
| High rotor depth | 0–200 %, 1 | 100 % | `100 %` | scales m_high of R-E11 |
| High rotor AM depth | 0–100 %, 1 | 35 % | `35 %` | `ROT_AM_DEPTH` |
| Drawbar law | 2.0–4.0 dB per step, 0.1 | 3.0 | `3.0 dB/step` | `DRAWBAR_DB_PER_STEP` |

Each trim has a "Reset" control that restores its default, and the overlay has "Reset all". A trim change takes effect at the next frame boundary. Trims are stored as integer multiples of their step.

**Zoom.** Desktop (plugin and standalone): a percentage sets the window size (percentage × the canvas of the mode, §5.1) immediately. Fit: on the first open, the window opens at 100 % if that fits the screen, otherwise at the largest 10 % step that fits; resizing the window by hand sets the scale directly and selects Fit. The window always reopens at its last scale, which is saved in state. A mode change keeps the scale and changes the width (F-6). Web: a percentage caps the scale and the canvas fits the viewport up to that cap; Fit fits the viewport. On the web Single is scaled as if it were as wide as Dual, so its controls keep their size and the panel gets narrower; only below 100 % does it use the width it saves.

### 4.5 Files

| File | Content |
| --- | --- |
| `.vtx3` registration | JSON: `{"vtx3":1, "name", "upper":[9], "upper_sel", "lower":[9], "lower_sel", "perc_4", "perc_223", "perc_vol", "perc_decay", "click", "overdrive", "bass", "treble", "rotary_on", "rotary_fast"}`, integer values as §4.1. |
| `.vtx3bank` | JSON: `{"vtx3":1, "registrations":[64 × registration]}`, each as in a `.vtx3` file without the `"vtx3"` key (so each includes `"name"`). |

**File type** is decided by the extension, case-insensitive: `.vtx3` must hold a registration, `.vtx3bank` a bank. Any other extension is malformed.

**Reading.** Accepted only if: the file is at most 1 MiB; it is UTF-8 (an initial byte-order mark is ignored); the top level is an object; `"vtx3"` is the integer 1; all keys are present and none appears twice in one object; `"name"` is a string; the arrays have exactly the stated length; every other value is an integer inside its §4.1 range. An integer is a JSON number token without `.`, `e` or `E`; `true`, `false`, `null`, strings and fractions are not integers. Names are normalised (§4.3). Unknown keys are ignored at every level. Anything else is malformed and is rejected with the notice "Not a VTX-3 file: ‹file name›". A file that cannot be opened or read is "Could not read ‹file name›".

**Canonical form** (what VTX-3 writes): UTF-8 without byte-order mark, keys in the order above, LF line ends, a final newline, `"` and `\` in names escaped as `\"` and `\\` (no other escapes occur), names without trailing spaces. Layout, exactly:

```json
{
  "vtx3": 1,
  "name": "GOSPEL",
  "upper": [8, 8, 8, 0, 0, 0, 0, 0, 0],
  "upper_sel": 0,
  "lower": [0, 0, 8, 8, 0, 0, 0, 0, 0],
  "lower_sel": 0,
  "perc_4": 0,
  "perc_223": 0,
  "perc_vol": 100,
  "perc_decay": 40,
  "click": 40,
  "overdrive": 0,
  "bass": 64,
  "treble": 64,
  "rotary_on": 0,
  "rotary_fast": 0
}
```

A bank is `{`, `  "vtx3": 1,`, `  "registrations": [`, then the 64 registrations in the layout above indented by 4 more spaces and separated by `,` after their closing brace, then `  ]`, `}`. A file VTX-3 wrote, imported then exported, is byte-identical.

**Export names.** Bank: `VTX-3 bank.vtx3bank`. Registration: the panel-state name with characters outside `A–Z a–z 0–9 - _ space` replaced by `_`; empty or only `_` → `registration`; a Windows reserved name (CON, PRN, AUX, NUL, COM1–9, LPT1–9, any case) gets `_` appended; then `.vtx3`. The same rule applies on every platform.

### 4.6 Host parameters (plugin)

| Group | Parameters | Type | IDs |
| --- | --- | --- | --- |
| Upper drawbars | 9 | `AudioParameterInt` 0–8 | `u_16`, `u_513`, `u_8`, `u_4`, `u_223`, `u_2`, `u_135`, `u_113`, `u_1` |
| Upper selector | 1 | `AudioParameterChoice` `DRAWBAR`, `I`, `II`, `III` | `u_sel` |
| Lower drawbars | 9 | `AudioParameterInt` 0–8 | `l_16`, `l_513`, `l_8`, `l_4`, `l_223`, `l_2`, `l_135`, `l_113`, `l_1` |
| Lower selector | 1 | Choice as above | `l_sel` |
| Percussion | 4 | Bool, Bool, Int 0–127, Int 0–127 | `perc_4`, `perc_223`, `perc_vol`, `perc_decay` |
| Tone | 4 | Int 0–127 | `click`, `overdrive`, `bass`, `treble` |
| Rotary | 2 | Bool; Choice `SLOW`, `FAST` | `rot_on`, `rot_fast` |
| Global | 2 | Int 0–127 | `g_volume`, `g_tune` |

That is **32** host parameters, in the order of this table. Display names: `Upper 16'`, `Upper 5 1/3'`, `Upper 8'`, `Upper 4'`, `Upper 2 2/3'`, `Upper 2'`, `Upper 1 3/5'`, `Upper 1 1/3'`, `Upper 1'`, `Upper selector`, the same with `Lower`, `Percussion 4'`, `Percussion 2 2/3'`, `Percussion volume`, `Percussion decay`, `Key click`, `Overdrive`, `Bass`, `Treble`, `Rotary on`, `Rotary speed`, `Volume`, `Tune`. Value strings follow R-P3; host text entry accepts the same input as typed entry on the panel (R-U1). Lower parameters are exposed in both modes. A host write of an unchanged value has no effect. Names, the bank, receive channels, expression, settings and service trims live only in state.

The 32 are the processor's own parameters. Parameters the JUCE VST3 wrapper adds by itself (program list, MIDI-CC emulation, which VST3 hosts need to deliver CCs) are left at JUCE's defaults and are not counted.

**Host programs:** 64, one per slot, named after the slot name; renames and imports update the host's program names. Selecting program *i* selects slot *i* + 1 (F-3). Selecting the program that equals the current slot does nothing. The current program is the current slot − 1.

### 4.7 State

State contains the bank with names, the panel state with its name and EDITED flag, the current slot, the saved performance settings (§4.2), the §4.4 settings marked "state" (including the last desktop window scale) and the six service trims. Notices, status messages, held keys and UI-only state (which overlay is open, the manager's selected row and scroll position, hover, typed text not yet committed) are not saved; the UI always starts with no overlay open.

The blob is little-endian. It begins with the ASCII magic `VTX3` and a u16 version (2), and ends with a CRC32 (IEEE 802.3, little-endian) of everything before it. The field layout is latitude (§14) and documented in `docs/STATE.md`; it must let a reader find the end of the version-1 fields without knowing later versions. The version-1 fields form a prefix that later versions only append to; version 2 appends the Top filters setting. A version-1 blob loads completely, with Top filters on Original. The CRC is checked over the whole blob first. Newer version: load the fields known here (at least the version-1 prefix), ignore the rest, no notice. Bad magic, CRC, truncation or version 0: discard, first-run state, notice "State was reset." Zero-length blob (a new plugin instance): first-run state, no notice.

## 5. Screens

### 5.1 Canvas and scaling

One fixed layout per mode, **852 × 480 logical px** in Single and **1400 × 480** in Dual, drawn entirely as SVG/HTML vectors; no raster images. The layout is scaled uniformly to fit the window, keeping its aspect ratio and letterboxing the remainder in `--body`; the scale is clamped to 50–200 %, and the layout never reflows. Desktop windows have a fixed-aspect constrainer, minimum 50 %, maximum 200 % of the mode's canvas; on the web the scale stops at 50 % and the page scrolls. Overlays are **900 × 420 logical px** (820 × 420 in Single), scaled with the canvas and centred, over a dimmed panel. All pointer distances in R-U1 are logical px.

### 5.2 Panel layout

The panel follows the hardware: a walnut body with a lid above, end cheeks left and right and a rail below, around two charcoal plates. The **upper plate** (y 66–326) carries the small knobs and the drawbars, the **lower plate** (y 326–466) the large knobs and the switches. The plates reach from cheek to cheek: x 40–812 in Single, x 40–1360 in Dual. The wordmark `VTX-3` stands small in the lower right corner of the upper plate.

Boxes (x, y, w, h); inside each box the controls appear in the order listed. "+548" is the offset of the lower manual.

| Section | Box | Contents |
| --- | --- | --- |
| Registration bar (on the lid) | 52, 10, 748 (Dual 1296), 40 | ◀ and ▶ buttons; slot number and name (`12 GOSPEL`; an empty name shows `12`), followed by a dot while EDITED; STORE button; MANAGER button; SETTINGS button; notice area (right-aligned) |
| Tone (upper plate) | 48, 66, 218, 256 | Small knobs in three rows of two: TUNE, OVERDRIVE; BASS, TREBLE; PERCUS VOL, PERCUS DECAY |
| Upper (upper plate) | 272, 66, 476, 256 | nine drawbars |
| Lower (upper plate) | 820, 66, 476, 256 | Dual only: nine drawbars |
| Master (lower plate) | 48, 330, 218, 130 | Large knobs VOLUME, KEY CLICK |
| Percussion (lower plate) | 290, 330, 110, 130 | Ivory buttons `4′`, `2⅔′`; group legend PERCUSSION |
| Upper selector (lower plate) | 424, 330, 228, 130 | Grey buttons `I`, `II`, `III` under a bracket PRESET, then DRAWBARS |
| Lower selector (lower plate) | 972, 330, 228, 130 | Dual only: as Upper selector |
| Rotary (lower plate) | 660 (Dual +548), 330, 114, 130 | Ivory buttons `ON` (ROTARY ON) and `FAST` (SLOW/FAST); group legend ROTARY EFFECT |

- **Drawbars** are 45 px wide with a 160 px travel (20 px per position), pulled downwards from under the lid: position 0 is fully up, 8 fully down. The black shaft shows white numbers as it is pulled out, 1 next to the cap; the footage is printed on the cap's front face. Cap colours: `--cap-grey` for 16′, 5⅓′, 2⅔′, 1⅗′, 1⅓′; `--cap-ivory` for 8′, 4′, 2′, 1′.
- **Knobs** are black rotaries with a white pointer line, 44 px (small, fluted) or 62 px (large, smooth) wide, 300° of travel, with eleven scale ticks and no numbers. Position = value/127.
- **Buttons** are 38 × 64 rocker-style switches with a round red LED at the top. 4′, 2⅔′ and ROTARY ON are toggles, LED lit while on. SLOW/FAST is a toggle, LED lit while FAST. Selector buttons are radio buttons, LED on the selected one; clicking the selected one changes nothing.
- In Dual mode a bracket with the legend `UPPER` or `LOWER` stands below each set of drawbars; in Single mode there is none.
- Every knob and drawbar shows its value on hover and accepts typed entry (R-U1, R-P3).

### 5.3 Registration bar, notices and status messages

- ◀ / ▶ select the previous / next slot (F-3), wrapping 1 ↔ 64.
- A click on the slot number and name opens the registration manager.
- STORE stores to the current slot (F-4). MANAGER opens the registration manager; SETTINGS opens Settings. Opening an overlay closes any other open overlay.
- **Notices** show one at a time for 4 s; a new notice replaces the current one. While the registration manager is open, every notice shows in its inline notice area; otherwise in the registration bar's notice area. Registration-bar notices: "Stored to ‹slot›", "State was reset.", "Could not save state: ‹reason›" (‹reason› is the operating system's or browser's error text).
- **Status messages** show in the registration bar's notice area whenever no notice is showing, for as long as their condition lasts: "Changes will not be saved in this browser." (F-7), "No audio output available." (§5.6), "Could not save state: ‹reason›" (F-7, standalone). If several apply, the first in this list shows.
- A notice raised while no UI is connected (plugin editor closed, standalone window not yet open) is shown for 4 s when the UI next connects; only the latest such notice is kept.

### 5.4 Registration manager (overlay)

- **List:** 64 rows: slot number, registration name. The current slot's row is highlighted; one row is the **selected row** (initially the current slot; a single click selects). The list scrolls; on opening it is scrolled so the selected row is visible. With the list focused, Up / Down move the selected row, Home / End select row 1 / 64, Enter is "Load selected".
- **Buttons:** Load selected (same as a double-click on the slot-number cell); Store here (stores the panel state to the selected row, F-4); Rename (edits the selected row's name); Load file… (`.vtx3`, `.vtx3bank`); Export bank; Export registration; Close.
- **Renaming:** Rename or a double-click on the name cell edits it; Enter or leaving the cell commits (normalised, §4.3); Esc reverts; closing the overlay commits.
- **Rows:** a double-click on the slot-number cell selects the slot (F-3). Dragging a row onto another row copies registration and name over the target without confirmation; the panel state and current slot are unchanged; the target becomes the selected row. Dropping a row onto itself does nothing.
- **Notices** (inline, 4 s; file names longer than 40 characters are shortened in the middle with `…`): "Not a VTX-3 file: ‹file name›"; "Could not read ‹file name›"; "Loaded ‹file name›"; "Bank loaded from ‹file name›"; "Stored to ‹slot›"; "Could not write ‹path›" (standalone export failure). ‹file name› is the name without its directory.
- **File dialogs:** the OS open/save dialog, opened by the native side on desktop (web: the browser's file picker; exports are downloads). The save dialog proposes the export name of §4.5. Cancel changes nothing. Esc, Close, or a click outside the overlay closes it.

### 5.5 Settings and Service (overlays)

- **Settings:** Mode as a two-button choice at the top (changing it redraws the panel immediately, F-6); Rotary output (Mono / Stereo); Top filters 5⅓′ and 2⅔′ (Original / Gentle); Computer keyboard play (on/off); Zoom (Fit, 50 %, 60 % … 200 %); Upper receive channel (ALL, 1–16); Lower receive channel (1–16, shown in Dual mode only); the device section; a "Service…" button that opens the Service overlay in place of Settings; Close.
- **Device section, standalone:** an "Audio/MIDI devices…" button that opens JUCE's standard device selector in its own window.
- **Device section, plugin:** absent (the host owns devices).
- **Device section, web:** checkboxes for the Web MIDI inputs. No Web MIDI (unsupported or permission denied): the section reads "MIDI not available — use the computer keyboard." Unplugged devices disappear from the list without an error.
- **Service:** the six trims of §4.4 as number fields shown in the "Shown as" format, each with Reset; Reset all; Back (returns to Settings). A typed value is rounded to the nearest step, then clamped to the range; a non-number reverts. Up / Down in a field change it by one step.
- A one-line status area in Settings shows "Could not save state: ‹reason›" while saving fails (F-7). Settings changes apply immediately.
- Esc, Close or a click outside closes Settings or Service entirely.

### 5.6 Web page and fallback states

| State | What is shown |
| --- | --- |
| Before the first user gesture | The full panel showing the saved state, with all LEDs off. A centred card reads "Click or press any key to start VTX-3". The click or key that dismisses the card is not passed on to any control or to the keyboard. Files dropped before the gesture are ignored. Then audio starts, Web MIDI is requested, and the panel lights. |
| Not cross-origin isolated, no AudioWorklet, or WASM failed to load | The UI is replaced by a centred message naming the problem and how to fix it, for example: "VTX-3 needs to be opened from http://localhost:5173 (cross-origin isolation is off)." |
| No audio output possible (the context fails to start) | The status message "No audio output available." Everything else stays usable. |
| Desktop without WebView2 / WebKitGTK | The editor shows a plain JUCE label: "VTX-3 needs Microsoft Edge WebView2 / WebKitGTK to show its panel." The engine, MIDI, automation and state keep working. |

## 6. Flows

### F-1 Start

1. **Standalone:** load `state.bin` (R-D2); if it is unreadable or fails §4.7, rename it to `state.bad` (replacing an older one) and start from first-run state with the notice "State was reset." Open the window (§4.4 Zoom). MIDI and notes work from the first render.
2. **Plugin:** first-run state, or the host's saved state. The editor shows the current state when opened.
3. **Web:** load state from IndexedDB (R-D3); show the start card (§5.6); on the first click or key, start audio and request Web MIDI; then the panel lights.

### F-2 Panel edits

1. Any drawbar, knob or button change that changes a registration field writes it and sets EDITED. TUNE and VOLUME change their performance setting and never set EDITED.
2. Edits never change the current slot.
3. The sound follows at the next frame boundary (R-E1).

### F-3 Selecting a slot

A slot is selected by ◀ / ▶, a MIDI program change, a host program, or the registration manager.

1. Load the slot's registration and name into the panel state.
2. CLEAN; current slot = that slot.
3. Held keys keep sounding and take the new registration at the next frame boundary. The percussion envelope is not retriggered.

Selecting discards an EDITED panel state without confirmation. Selecting the current slot by MIDI program change or the registration manager reloads it (discarding edits); only a host program selection of the current slot does nothing (§4.6).

### F-4 Storing

1. STORE (registration bar) writes the panel state and its name to the current slot. "Store here" (manager) writes them to the selected row and makes that row the current slot.
2. CLEAN; notice "Stored to ‹slot›".

There is no confirmation and no undo.

### F-5 Registration manager

- **Load file…** (or a file dropped anywhere on the window: only the first file of a drop is used; the manager opens, replacing any other overlay, to show the result): `.vtx3` → panel state with its name, EDITED, current slot unchanged, notice "Loaded ‹file›". `.vtx3bank` → replaces all 64 slots and names, notice "Bank loaded from ‹file›"; the panel state, current slot and EDITED flag are unchanged.
- **Export bank** writes the 64 slots; **Export registration** writes the panel state.
- A bank load or row drop that overwrites the current slot does not change the panel state.

### F-6 Changing mode

1. At the next frame boundary the engine switches. Single → Dual: the lower manual starts with no keys down. Dual → Single: all lower-manual keys are released at once.
2. The panel redraws, wider in Dual and narrower in Single, at the same scale. Desktop windows change their width with it; if the Dual window does not fit on the screen, it opens at the largest 10 % step below the current scale that fits, which becomes the saved scale, with Zoom Fit. The standalone window moves as far as needed to stay on its screen. If a plugin host does not grant the new size, the whole panel is scaled into the area the host gives, and the saved scale is unchanged. The panel state, bank, current slot, EDITED flag and performance settings are unchanged.
3. Upper-manual keys that are down keep sounding.

### F-7 Close, reload, relaunch

- **Standalone:** state is saved 1 s after the last change, at least every 5 s during continuous changes, and on quit, by writing a temporary file and renaming it over `state.bin`. A "change" is any change to a value saved in state (§4.7). If the directory cannot be created or written, the notice "Could not save state: ‹reason›" shows once when saving starts failing, the status message and the Settings status line show while it keeps failing, saving is retried on the same schedule, and VTX-3 keeps running.
- **Plugin:** state is saved whenever the host asks. Closing the editor releases computer-keyboard notes and leaves the engine running.
- **Web:** the same timing as the standalone, plus a final save on `visibilitychange` (hidden) and `pagehide`, into IndexedDB (R-D3). Without IndexedDB, or when a write fails, VTX-3 keeps running in memory and shows the status message "Changes will not be saved in this browser."
- An action interrupted by a close or reload is lost, with any edits after the last save.

### F-8 Service trims

Open Settings → Service…, change a trim (typed or with Up/Down in steps of the trim's step). The change applies at the next frame boundary, is saved in state and does not set EDITED. Reset restores one default; Reset all restores all six.

## 7. Rules

The engine rules define what VTX-3 sounds like; the tests in §13.1 check them numerically. All levels are volts at the named node. All (D) constants live in `core/organ/constants.h`, one named value each, with the tag in a comment.

### 7.1 Sound engine

**R-E1 Rates, timing, smoothing.**

- The engine runs at the host sample rate f_s, rounded to an integer number of Hz; supported and tested host rates are 44.1–192 kHz. The voice path runs at **4 f_s** (D) and is decimated to f_s by a filter that is flat within ± 0.1 dB from 0 to f_pass = min(20 kHz, 0.4535 f_s) and attenuates ≥ 90 dB from f_s / 2 upwards; the rotary effect, volume and output run at f_s.
- An absolute host-sample counter starts at 0 at `prepare()`. **Frame boundary** j (j = 0, 1, 2, …) is host sample `B_j = ceil(j × 13 × f_s / 5000)`, computed in 64-bit integer arithmetic (2.6 ms = 13/5000 s); the voice path applies it at voice-path sample 4 B_j. Frames are independent of host block boundaries.
- All incoming events take effect at the first frame boundary at or after their absolute sample position, so results do not depend on host block size. The position of a MIDI event is its block's start plus its sample offset. Commands and host parameter changes are stamped with the start of the block in which the audio thread first reads them; test builds may stamp commands with an explicit absolute position.
- Knob-driven gains (PV, KC, BA, TR, volume, expression) and drawbar gains move from their current value to a new target linearly over **5 ms** (D): round(0.005 × rate) samples at the rate of the stage that applies them, starting at the frame boundary, ending exactly on the target. A new target during a ramp starts a new ramp from the current value. For BA and TR the shelf gain in dB ramps. OD moves its pot resistance R_p the same way. Selector and ROTARY ON changes use the 1 ms laws of R-E7 and R-E11. PD, the percussion switches, RF, tune and the trims step at the frame boundary.
- **Snapping.** Every 1-pole smoother (selector gates, ROTARY ON mix r, rotor rates v) is set exactly to its target once it is within 1e−6 of it (relative to 1 for gates and r; in Hz for v).
- Latency is the decimator's group delay in host samples, rounded; `latencySamples()` reports it and the plugin calls `setLatencySamples`.
- Web: an AudioWorklet runs the same `vtx3_core` compiled to WASM at the context's rate; no resampler in VTX-3. If the browser's default context rate is outside 44.1–192 kHz, the context is created at 48 kHz.

**R-E2 Tone generator.** One per instrument, shared by both manuals in Dual mode (D: both boards are driven from one master oscillator).

- **Master clock:** `f_clk = 2 000 240 × 2^(c/1200)` Hz, c = tune cents (§4.2) (R: ±50 cents; D: 2 000 240 Hz). No drift, no jitter, no vibrato input (S).
- **Top octave:** twelve tones at `f_clk / N` with N = 451, 426, 402, 379, 358, 338, 319, 301, 284, 268, 253, 239 for C♯, D, D♯, E, F, F♯, G, G♯, A, A♯, B, C (D: the usual set of this divider family). These are tones t = 85 … 96. At tune 0 they deviate from equal temperament (A4 = 440 Hz) by +0.08, −1.19, −0.80, +1.19, −0.12, −0.60, −0.44, +0.11, +0.76, +1.15, +0.87, −0.58 cents (C).
- **Lower octaves:** each top-octave tone feeds a chain of ÷2 stages; tone t − 12 toggles on each falling edge of tone t. The C chain has 8 stages (down to t = 0, C1, 32.69 Hz), the other eleven have 7 (down to t = 1 … 11) (R: the harp chart starts at 32.70 Hz). All 97 tones run continuously, whether keyed or not.
- **Waveform:** a tone is +1 or −1. Divided tones have 50 % duty by construction. Top-octave tones have duty `TOS_DUTY` = 0.50 (D); for any other duty value the waveform is offset to zero mean.
- **Start state:** at `prepare()` every top-octave counter is at the start of its high phase and every divider stage is high (D). A tune change scales all frequencies at the frame boundary and keeps all phases.
- **Band-limiting:** each tone is band-limited so that, captured at the voice-path rate, its alias components are ≤ −70 dB relative to its fundamental between 20 Hz and 20 kHz.

**R-E3 Key scan and keying.**

- Each manual holds 61 key states. A key is **down** while at least one source (§2) holds it. Each source holds a given key at most once: a repeated note-on from the same source is ignored. A source's note-off releases only that source's hold, on whichever manual it holds that key.
- The key states are latched once per frame, at the frame boundary; a **frame is 2.6 ms** (65 bits at 25 kHz) (R: 65-bit frame; D: clock). Both manuals latch on the same frame boundaries.
- A latched key-down connects that key's nine tones to their buses instantly, at whatever phase the tones have; a latched key-up disconnects them instantly. There is no attack or release shaping.
- **Any-key trigger (percussion):** fires at a frame boundary where the upper manual goes from no key latched down to at least one (R: single trigger).
- **Key-down trigger (click):** fires at every frame boundary where at least one key of either manual is newly latched down (R: multiple trigger).

**R-E4 Harp table: key → tone → bus** (R/S). For key k (1–61) and a footage with offset o:

`t = k + 11 + o; if t > 96 then t = t − 12.`

| Footage | 16′ | 5⅓′ | 8′ | 4′ | 2⅔′ | 2′ | 1⅗′ | 1⅓′ | 1′ |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Offset o | −12 | +7 | 0 | +12 | +19 | +24 | +28 | +31 | +36 |
| Keys that fold | — | — | — | — | — | — | 58–61 | 55–61 | 50–61 |

Nothing above tone 96 (8372 Hz) is ever keyed. Every footage has exactly five buses. A keyed tone goes to the bus of its footage whose tone range in the table below contains it (on 1′, buses 4 and 5 are told apart by key, as stated). The ranges of the table are authoritative; as a reading aid only, most bands run from C to B and the top bus of each footage takes its remaining highest tones. The table gives, per bus: chip output (a schematic label, not unique across footages and not used by the engine), tones, fixed filter (R-E5), input resistor R_in (R-E6).

| Footage | Bus 1 | Bus 2 | Bus 3 | Bus 4 | Bus 5 |
| --- | --- | --- | --- | --- | --- |
| 16′ | S1: 0–11, F1, 220 k | S2: 12–23, F2\*, 220 k | S3: 24–35, F3\*, 220 k | S4: 36–47, F4\*, 180 k | S5: 48–60, F5\*, 150 k |
| 5⅓′ | S17: 19–23, F2\*, 220 k | S18: 24–35, F3\*, 220 k | S19: 36–47, F4\*, 220 k | S20: 48–59, F5\*, 220 k | S21′: 60–79, F9\*, 100 k |
| 8′ | S12: 12–23, F2\*, 220 k | S13: 24–35, F3\*, 220 k | S14: 36–47, F4\*, 220 k | S15: 48–59, F5\*, 180 k | S16: 60–72, F6\*, 150 k |
| 4′ | S1: 24–35, F3, 220 k | S2: 36–47, F4, 220 k | S3: 48–59, F5, 220 k | S4: 60–71, F6, 220 k | S5: 72–84, F7, 220 k |
| 2⅔′ | S6: 31–35, F3, 220 k | S7: 36–47, F4, 220 k | S8: 48–59, F5, 220 k | S9: 60–71, F6, 180 k | S10′: 72–91, F10, 200 k |
| 2′ | S12: 36–47, F4, 220 k | S13: 48–59, F5, 220 k | S14: 60–71, F6, 220 k | S15: 72–84, F7, 220 k | S16: 85–96, F8′, 220 k |
| 1⅗′ | S25: 40–47, F4, 220 k | S26: 48–59, F5, 270 k | S27: 60–71, F6, 220 k | S28: 72–84, F7, 220 k | S29′: 85–96, F8, 180 k |
| 1⅓′ | S17: 43–47, F4, 220 k | S18: 48–59, F5, 220 k | S19: 60–71, F6, 220 k | S20: 72–84, F7, 220 k | S21′: 85–96, F8, 220 k |
| 1′ | S31: 48–59, F5, 220 k | S32: 60–71, F6, 220 k | S33: 72–84, F7, 220 k | S34: 85–96 from keys 38–49, F8, 220 k | S35: 85–96 from keys 50–61, F8, 200 k |

- Folded keys of 1⅗′ and 1⅓′ share bus 5 with the unfolded keys (the chip's S29′ and S21′ are merged outputs). On 1′ the folded keys have their own bus 5.
- That is **45 buses**, using F1 ×1, F2 ×3, F3 ×5, F4 ×8, F5 ×9, F6 ×7, F7 ×5, F8 ×4, F8′ ×1, F9 ×1, F10 ×1 — the quantities of the parts list. The 14 buses marked \* use the 270 kΩ second resistor.
- The drawing labels all five top-octave buses "F8"; the parts table has four F8 and one F8′. F8′ is placed on 2′ (D: its box alone carries a faint mark).

**Bus signal:** `bus = A_S × Σ tone(t)` over the latched-down keys of the manual that map to this bus, with **A_S = 0.25 V** (D). The sum is linear (D). Where a folded key and an unfolded key select the same tone on the same bus (for example 1⅗′ on keys 46 and 58, both tone 85), the tone is counted twice. The bus is an ideal voltage source.

**R-E4a Top filters** (D; the owner's choice, not the hardware). In the table above bus 5 of 5⅓′ (S21′) and of 2⅔′ (S10′) joins two tone groups of the chip and spans 20 tones, so its filter is wide and the tone gets audibly brighter from key 42 up. That is the setting **Original**, the default. **Gentle** keeps the two groups apart, each with its own fixed filter (R-E5) and input resistor:

| Footage | Keys 42–54 | Keys 55–61 |
| --- | --- | --- |
| 5⅓′ | tones 60–72, F6\*, 200 k | tones 73–79, F7\*, 200 k |
| 2⅔′ | tones 72–84, F7, 220 k | tones 85–91, F8′, 220 k |

- The two bands replace the filtered bus 5 at the input of the footage summer, on both manuals. They therefore also reach the presets and the 2⅔′ percussion. The coupling corner of the summer (R-E6) is unchanged. All other keys and footages are unchanged.
- A change crossfades linearly over 5 ms from the frame boundary at which it is applied. With the setting on Original and no crossfade running, the output is bit-identical to an engine without this rule.

**R-E5 Fixed filters.** One per bus (S for every component value).

- **Filter A** (all except F8): the bus drives node *a* through 39 kΩ; C1 from *a* to ground; R1 = 390 kΩ from *a* to node *b*; R2 from *b* to node *c* (390 kΩ, or 270 kΩ on the buses marked \* in R-E4); C2 from *b* to the output; C3 from *c* to ground; the output is a unity-gain follower of node *c*. The filter is the exact third-order transfer function of this network, including the loading of node *a* by R1.
- **Filter B** (F8): the bus drives the output through 39 kΩ with 560 pF to ground: one pole at 7287 Hz.

| Filter | C1 | C2 | C3 |
| --- | --- | --- | --- |
| F1 | 0.16 µF | 0.033 µF | 1200 pF |
| F2 | 0.082 µF | 0.022 µF | 680 pF |
| F3 | 0.047 µF | 0.012 µF | 330 pF |
| F4 | 0.022 µF | 6800 pF | 150 pF |
| F5 | 0.01 µF | 3300 pF | 82 pF |
| F6 | 4700 pF | 1500 pF | 39 pF |
| F7 | 2700 pF | 680 pF | 22 pF |
| F8′ | 1200 pF | 390 pF | 10 pF |
| F9 | 0.01 µF | 1200 pF | 27 pF |
| F10 | 1500 pF | 680 pF | 12 pF |

The discrete filter matches the analytic response of the network within ± 0.5 dB from 20 Hz to 16 kHz, at every frequency where the analytic response is no more than 60 dB below its maximum, at every supported host rate. No component tolerance is modelled: the two manuals of Dual mode and every instance are identical.

**R-E6 Footage summers** (S). The five fixed-filter outputs of a footage join through their input resistors R_in (R-E4) at one node, which feeds the inverting summer through a coupling capacitor C_c. With G = Σ 1/R_in over the five buses:

`P_f(s) = −R_f × Σ (filter_out_b / R_in,b) × s / (s + G / C_c)`

| Footage | 16′ | 5⅓′ | 8′ | 4′ | 2⅔′ | 2′ | 1⅗′ | 1⅓′ | 1′ |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| R_f | 180 kΩ | 160 kΩ | 120 kΩ | 120 kΩ | 100 kΩ | 120 kΩ | 82 kΩ | 120 kΩ | 91 kΩ |
| C_c | 0.15 µF | 0.056 µF | 0.082 µF | 0.039 µF | 0.033 µF | 0.022 µF | 0.015 µF | 0.015 µF | 0.01 µF |
| High-pass corner (C) | 27.4 Hz | 80.1 Hz | 50.2 Hz | 92.7 Hz | 117 Hz | 164 Hz | 243 Hz | 241 Hz | 369 Hz |

The 10 µF output capacitors into the 10 kΩ drawbars (1.6 Hz) are not modelled (D).

**R-E7 Drawbars, presets, mixer.** Per manual:

- **Drawbar gain:** g(0) = 0; g(p) = 10^(−L × (8 − p)/20) for p = 1…8, L = the drawbar-law trim (default 3.0 dB per step) (D). g(8) = 1 exactly.
- **DRAWBAR mix:** `D = Σ g(p_f) × P_f`, summed in panel order 16′ … 1′. **Preset mixes** (R): I = P16 + P5⅓ + P8; II = P16 + P8 + P4 + P2 + P1; III = the sum of all nine, each summed in panel order. A preset therefore equals the drawbar mix with its footages at 8 and the others at 0.
- **Selector:** each of the four mixes has a gate whose gain is 1 when selected and 0 otherwise, moving with a 1-pole response of τ = 1 ms (S: 100 kΩ, 0.01 µF), snapping per R-E1. The manual's output is `M = −0.33 × Σ gate_i × mix_i` (S: 33 kΩ / 100 kΩ).
- **Mixer output:** `X = M_upper + M_lower + PERC + CLICK` (M_lower = 0 in Single mode; PERC from R-E8, CLICK from R-E9).

**R-E8 Percussion** (upper manual only).

- **Source:** `S_p = P4 × P_4′ + P3 × P_2⅔′` (the switch fields times the upper (P) outputs), so it follows every key held, not only the newest (S).
- **Envelope:** e = 0 at `prepare()`; e = 1 at each any-key trigger (R-E3); otherwise `e' = −e/τ`, `τ = 22 µF × (4.7 kΩ + 500 kΩ × a)`, `a = (10^(2x) − 1)/99`, x = PD/127 (S: parts; D: law). So τ = 0.103 s at PD 0, 1.12 s at PD 64 (x = 0.504), 11.1 s at PD 127. The envelope runs whether or not a percussion switch is on.
- **Level:** `PERC = −0.33 × 5 × (PV/127) × e × S_p` (R: with PV at maximum, percussion 4′ plus drawbar 4′ at 8 is 6 times drawbar 4′ alone, inside the printed 5:1–7:1; D: 6, linear pot and VCA).
- Percussion is added; no drawbar is muted and no footage is removed while it sounds (R).

**R-E9 Key click.**

- A key-down trigger (R-E3) opens the click gate for **4 ms** (R): round(0.004 × 4 f_s) voice-path samples from the frame boundary. Triggers that arrive while the gate is open are ignored (D).
- While the gate is open, `CLICK = CLICK_AMP_V × (KC/127) × n`, where n is white noise, uniform in [−1, +1), one new value per voice-path sample (D). Otherwise CLICK = 0. The gate opens and closes instantly.
- **Calibration** (R target, D value): with KC 127, OD 0, tone flat, rotary off, volume 127 and 48 kHz, the burst at the output node of R-E12 measures 0.5–0.7 V peak to peak (R). `CLICK_AMP_V` starts at 0.15 V and is set, by the precedence rule, so that the mean peak-to-peak over the first 200 bursts after `prepare()` is 0.60 V ± 0.02 V. It is expected to need this retune, because decimation and the overdrive stage change the peak-to-peak.

**R-E10 Overdrive and tone control.**

- **Overdrive stage** (S: parts; D: topology): an inverting stage with input resistor R_i = 500 kΩ and a feedback network of 1 MΩ in parallel with two anti-parallel diodes. The diodes are fed from the wiper of the 1 MΩ B pot, which is wired as a voltage divider from the stage output Y to ground. `R_p = 1 MΩ × (1 − OD/127)` is the resistance between Y and the wiper and `α = 1 − R_p / 1 MΩ` (= OD/127) the wiper position, so the wiper is a source α Y behind α R_p. For input X the output Y solves

  `X / R_i = −( Y / 1 MΩ + i_d )`, `α Y = i_d × α R_p + v_d`, `i_d = 2 × I_s × sinh( v_d / (n × V_T) )`

  with I_s = 2.52 nA, n = 1.752, V_T = 25.85 mV (D). At OD 0 (α = 0) no current flows through the diodes: Y = −2 X exactly, a clean stage. At OD 127 (R_p = 0) the diodes sit directly across the 1 MΩ. The stage is memoryless. Its output then passes the op-amp rail (below).
- **Small-signal gain** (C from D): as X → 0 the diodes act as r_d = n V_T / (2 I_s) ≈ 8.99 MΩ and the diode branch draws α Y / (α R_p + r_d), so the gain is `−(1 MΩ ∥ ((α R_p + r_d) / α)) / R_i`: −2.000 at OD 0, −1.897 at OD 64, −1.800 at OD 127.
- **Op-amp rail** (D, v1.4): the overdrive output and the tone-control output each pass `S(v)`: `v` for |v| ≤ 3.5 V; `sign(v) × (|v| − (|v| − 3.5 V)² / 4 V)` for 3.5 V < |v| < 5.5 V; ± 4.5 V beyond. The op-amps' swing on the 12 V supply is ± 4.5 V and they approach it softly over the last volt: S has a continuous slope, falling from 1 at 3.5 V to 0 at 5.5 V. Both stages run on the same rails, so a signal already near 4.5 V is rounded again by the tone-control stage, as in two cascaded op-amps. S runs at the voice-path rate, before the decimator.
- **Tone control** (R: flat at centre; D: the rest): a first-order low shelf and a first-order high shelf in series, each the bilinear transform (with pre-warping at its midpoint) of

  `H_bass(s) = (s + ω_b √k_b) / (s + ω_b / √k_b)`, `H_treble(s) = k_t (s + ω_t / √k_t) / (s + ω_t √k_t)`

  with ω_b = 2π × 250 Hz, ω_t = 2π × 3 kHz, k = 10^(gain/20), bass gain `12 dB × clamp((BA − 64)/63, −1, 1)`, treble gain `12 dB × clamp((TR − 64)/63, −1, 1)`. Each shelf has exactly half its dB gain at its midpoint. At 64 each shelf is exactly unity (bypassed). For reference: at full boost bass is +11.90 dB at 20 Hz, treble +11.47 dB at 16 kHz.
- The tone-control output is decimated to the host rate and is the rotary input.

**R-E11 Rotary effect** (host rate). The effect runs at all times; ROTARY ON only chooses what reaches the volume control.

- **Rate.** Each rotor has a rate state v (Hz) that follows its target with a 1-pole response: `v' = (target − v)/τ`, τ_low = 4.84 s, τ_high = 1.0 s (S/C: 220 kΩ × 22 µF; 100 kΩ × 10 µF). Targets: RF = FAST → low 6.897 Hz, high 7.692 Hz (R: periods 145 ms and 130 ms); RF = SLOW → the two slow-rate trims (D: 0.70 Hz, 0.83 Hz). At `prepare()` v equals its target and both phases are 0.
- **LFO.** Each rotor has a phase φ ∈ [0, 1) advancing by v per second and a triangle `tri = 1 − 4 × |φ − 0.5|` (S: triangle; D: no clamp modelled).
- **Delay.** Each rotor has a 512-stage BBD whose delay is `d = 256 / f_bbd`, `f_bbd = f_c × (1 + m × depth × tri)`, with depth = the rotor's depth trim / 100 (S: MN3004, 4046 VCO; D: f_c and m).

| Rotor | f_c | m | Delay at tri = 0 | Delay range at depth 100 % |
| --- | --- | --- | --- | --- |
| Low | 43.0 kHz | 0.13 | 5.95 ms | 5.27–6.84 ms |
| High | 64.0 kHz | 0.125 | 4.00 ms | 3.56–4.57 ms |

- **Low path:** input → 2-pole low-pass 4867 Hz, Q 0.91 (C: 180 kΩ ×2, 330 pF, 100 pF) → low BBD → 2-pole low-pass 658 Hz, Q 0.81 (C: 100 kΩ ×2, 3900 pF, 1500 pF) → `wet_low`.
- **High path:** input → 1-pole high-pass 800 Hz (D) → 2-pole low-pass 4867 Hz, Q 0.91 (D: same as the low path) → high BBD → two cascaded 2-pole low-passes 4522 Hz, Q 0.88 (C: 91 kΩ ×2, 680 pF, 220 pF) → amplitude modulation `× (1 − A × (1 − tri_high)/2)`, A = the AM-depth trim / 100 → `wet_high`.
- **Mix:** `rot = 0.5 × input + 0.7 × wet_low + 0.7 × wet_high` (D).
- **BBD model:** the delay lines add no noise, no distortion and no clock bleed (D). Any delay-line method that meets AC-E11.2 and AC-E11.3 is allowed (§14).
- **Stereo setting:** the left channel is the path above. The right channel is a second pair of delay lines fed from the same input filters, with `tri` replaced by `−tri` in the delay and AM formulas of both rotors (D). The right delay lines run at all times, whatever the setting. With the Mono setting both output channels carry the left-channel signal.
- **ROTARY ON:** `out = (1 − r) × input + r × rot`, where r follows RO (0 or 1) with a 1-pole response of τ = 1 ms (D), snapping per R-E1. With RO off and r settled, both channels carry the input exactly.

**R-E12 Volume and output.** Output node (the hardware's high-level output) = `out × (volume/127) × (expression/127)²` (S: linear volume pot; D: expression law). The engine output is the output node × **0.25 per volt** (D; v1.4, was 0.5) through the output knee (D, v1.4): with v = node × 0.25, `v` for |v| ≤ 0.85; `sign(v) × (|v| − (|v| − 0.85)² / 0.6)` for 0.85 < |v| < 1.15; ± 1.0 beyond (continuous slope, never above ± 1.0). At 0.25 per volt the rail-limited 4.5 V maps to 1.125, so with the rotary off the op-amp rails, not the digital ceiling, limit the level; the knee is a safety net for rotary peaks. The hardware's low-level output, SEND/RETURN jacks and footswitch jack are not reproduced; CC64 stands in for the footswitch (R-M1).

**R-E13 Dual mode.** The lower manual is a second set of key states, harp table, 45 buses, fixed filters, footage summers, drawbars, presets and selector, identical in every constant to the upper, fed by the same 97 tones. It has no percussion. Its key-downs fire the key click. Its output joins the mixer (R-E7). In Single mode the lower manual is not rendered; on Single → Dual its filter and summer states start at zero.

**R-E14 Determinism and real-time safety.**

- The click noise generator is xorshift32 (`x ^= x << 13; x ^= x >> 17; x ^= x << 5`, on uint32), seeded 0x56435833 at `prepare()`; each value first advances the generator, then `n = (x >> 8) / 2^23 − 1`. It advances only while the gate is open.
- The same MIDI, commands and settings render bit-identically on all platforms and in WASM. To make that hold: compile with `-ffp-contract=off` (MSVC: `/fp:precise`, no `/fp:fast`, no `/fp:contract`), no fast-math, no `-mrelaxed-simd`, no `long double`; and nothing that affects rendered output (including filter-coefficient computation in `prepare()`) calls a platform math function other than the correctly rounded ones (`sqrt`, `fabs`, `floor`, `ceil`, `trunc`, `fmod`). `sin`, `cos`, `tan`, `exp`, `log`, `pow`, `sinh`, `tanh` and the like are the engine's own implementations, identical in native and WASM builds.
- No allocation, locks, logging or exceptions inside `render()` or `midi()`. Every recursive float path adds a 1e−20 DC offset to its state update, + on even and − on odd frames, which keeps values out of the subnormal range. Host block sizes 1–8192 are accepted; n = 0 is a no-op; blocks larger than the prepared maximum are processed in chunks.
- `prepare()` keeps the registration and settings and releases all keys. It resets every signal-path state (tone generator, filters, summers, decimator, delay lines, rotor rates and phases, envelope, click gate, noise generator, the CC64 state of R-M1), and sets every smoother to its target; afterwards the instrument renders bit-identically to a newly constructed one with the same registration and settings.

### 7.2 MIDI

**R-M1 Receive.** VTX-3 transmits nothing.

- **Routing.** In Dual mode a channel message on the lower receive channel goes to the lower manual (notes) or is handled as below (everything else). Any other channel message is accepted if the upper receive channel is ALL or equals its channel; its notes go to the upper manual. In Single mode only the upper rule applies. Messages on no accepted channel are ignored.
- **Notes.** Notes 36–96 press and release keys 1–61; other notes are ignored, including their note-off. Velocity is ignored; note-on with velocity 0 is a note-off. A note-off releases its channel's hold of that key on whichever manual holds it (R-E3), regardless of the current routing.

| Message | Behaviour |
| --- | --- |
| CC16–24 | Upper drawbars U1–U9: position = round(v × 8/127) |
| CC70–78 | Lower drawbars L1–L9, same law |
| CC80 / CC81 | Upper / lower selector: 0–31 DRAWBAR, 32–63 I, 64–95 II, 96–127 III |
| CC82, CC83 | Percussion 4′, 2⅔′: ≥ 64 on |
| CC84, CC85 | Percussion volume, decay |
| CC86, CC87 | Key click, overdrive |
| CC88, CC89 | Bass, treble |
| CC90 | Rotary on: ≥ 64 on |
| CC1 | Rotary speed: ≥ 64 FAST, < 64 SLOW |
| CC64 | Footswitch: each change from < 64 to ≥ 64 toggles SLOW/FAST. One last-CC64 value is kept for all channels, 0 at `prepare()`. |
| CC7 | Volume |
| CC11 | Expression |
| CC120, CC123 | All keys held by MIDI sources on the manual the message routes to are released at the next frame boundary |
| Program change 0–63 | Slot pc + 1 (F-3); 64–127 ignored |
| Pitch bend, aftertouch, other CCs, SysEx, clock | Ignored |

A CC that changes a registration field (including RF by CC1 or CC64) is an external change (R-S2). Changing a receive channel, or a MIDI input disappearing, releases all keys held by MIDI sources on both manuals at the next frame boundary; computer-keyboard holds stay.

**R-M2 Stream robustness.** Running status is supported. SysEx of any length is skipped. Realtime bytes inside other messages are ignored without corrupting them.

### 7.3 Front panel

**R-P1 Control map.** Every control is bound to its §4.1 field or §4.2 setting. There are no hidden pages.

**R-P2 EDITED.** Set by any change to a registration field from any source (panel, host automation, CC, computer-keyboard footswitch) and by loading a `.vtx3` file. A write of an unchanged value is not a change. Cleared only by slot selection (F-3) and storing (F-4).

**R-P3 Display values.** Every knob and drawbar shows `<legend> <v> = <engine value>` in its tooltip, with the legend of §2; the same strings are the host value strings. Formatting and parsing are one set of functions in the core; the UI shows the strings it receives and never formats values itself. Numbers are rounded (§2) to the stated decimals; a value that rounds to zero is shown `0.0` without sign; other signed values carry `+` or `-`.

| Control | v shown and typed | Engine value |
| --- | --- | --- |
| Drawbar | 0–8 | `off`, or dB with one decimal and sign per the current drawbar law (`-9.0 dB`, `0.0 dB`) |
| VOLUME, KEY CLICK, PERCUSSION VOLUME | value/12.7, one decimal, 0.0–10.0 | dB re maximum, one decimal (`-2.1 dB`; `-inf dB` at 0) |
| OVERDRIVE | 0.0–10.0 | R_p in kΩ, integer (`1000 kOhm`) |
| BASS, TREBLE | 0.0–10.0 | shelf gain in dB, one decimal and sign |
| PERCUSSION DECAY | 0.0–10.0 | τ: under 1 s in ms without decimals (`103 ms`), else s with two decimals (`1.12 s`) |
| TUNE | cents, one decimal and sign, −50.0…+49.2 | cents (`+10.2 cents`) |

Examples: `Upper 8' 4 = -12.0 dB`, `Volume 7.9 = -2.1 dB`, `Tune +10.2 = +10.2 cents`. Buttons show `<legend>: <state>` (`ROTARY ON: off`, `SPEED: FAST`, `4': on`, `II: selected`). Host strings for Bool parameters are `OFF` / `ON`; Choice parameters show their choice names.

**R-P4 INIT registration.** The §4.1 INIT column, name `INIT`.

### 7.4 Synchronisation

**R-S1** Panel, host automation and MIDI CC change the same core state and produce identical results for the same field and value, with one parameter-changed event per actual change.

**R-S2** External changes (host automation, CC) never change the current slot; they set EDITED when a registration value changes.

**R-S3 Host round trip, UI snapshot, update rate.**

- Changes that do not come from the host (panel, CC, program change, slot selection, file loads) are reported to the host as parameter changes, one notification per changed host parameter; these reports are not applied back to the core a second time. Panel drags report begin/end gestures to the host.
- Whenever the UI connects (editor opens, page loads or reloads), it first receives the complete current state and only then shows values.
- The UI receives state changes at up to 60 Hz; a change from any source is visible within 100 ms.

### 7.5 Files and persistence

**R-D1** State as §4.7; one plugin instance = one blob.

**R-D2** Standalone files live in `~/Library/Application Support/VTX-3/` (macOS), `%APPDATA%\VTX-3\` (Windows) or `~/.config/VTX-3/` (Linux), created if missing: `state.bin` and `state.bad` (if any). Test builds read the directory from the environment variable `VTX3_STATE_DIR` when it is set; release builds ignore it.

**R-D3** Web storage: IndexedDB database `vtx3`, store `state`, keys `current` (the state blob) and `devices` (§4.4). Two tabs each save on their own; the last write wins.

**R-D4** First run (and state reset): the default bank (§15.3), slot 1, CLEAN, the defaults of §4.2 and §4.4.

**R-D5** File reading, canonical writing and export names as §4.5.

### 7.6 Computer keyboard (`ui/src/keyboard.ts`)

**R-K1 Map.** Keys are matched by `KeyboardEvent.code` (physical position), never by character. The computer keyboard always plays the upper manual and is one source.

| Keys (QWERTY positions) | Function |
| --- | --- |
| A S D F G H J K L ; ' | White keys C D E F G A B C D E F; the base is MIDI 60 |
| W E T Y U O P | Black keys C♯ D♯ F♯ G♯ A♯ C♯ D♯ |
| Z / X | Octave down / up: the base moves in 12s within 36…84; notes above 96 are not played |
| Space | Footswitch: each press toggles SLOW/FAST |
| M or F9 | Toggle keyboard play |

The base octave starts at 60 at every start and is not saved.

**R-K2 Behaviour.**

- A key acts only if it is not already held and `event.repeat` is false (this applies to every mapped key, including Z, X and Space). The note-off uses the note stored at key-down, even after an octave change.
- Events with Ctrl, Cmd, Alt/Option or Meta held, and events with `isComposing`, never play; with Alt held, only the R-U2 shortcut acts. Shift does not change the map.
- All keys are released on window blur, on toggling play off, when a text field gains focus, and when the editor closes.
- While play is on, mapped keys are captured with `preventDefault`. Tab is never captured. Focused buttons are activated with Enter while play is on; with play off, Space activates focused buttons as usual.
- A focused text field suspends the map entirely.
- M or F9 toggles play whenever the UI has keyboard focus and no text field is focused.

### 7.7 UI interaction

**R-U1 Pointer.** Distances are logical px (§5.1). During a drag the value is `start value + trunc(distance / px per unit)`, clamped.

- Knobs: drag vertically, upwards increases (1 unit per 2 px, Ctrl/Cmd 1 unit per 8 px); wheel: one notch up +1, down −1 (Shift ±10); a pixel-mode wheel or trackpad counts one notch per 100 px of accumulated delta. Double-click to type (R-P3 scale; Enter commits as round(v × 12.7), or for TUNE as round(cents × 64/50) + 64; Esc reverts; out-of-range clamps; non-numbers revert).
- Drawbars: drag vertically, one position per 20 px (the drawn travel), downwards increases; wheel: one notch down +1 position, up −1; double-click to type 0–8.
- Buttons: click. Hover shows the tooltip and never changes a value.
- A wheel event over a knob or drawbar is consumed (`preventDefault`); elsewhere it scrolls the page as usual.

**R-U1a Keyboard on focused controls** (when keyboard play is off or the key is not in the §7.6 map): knobs Up/Right +1, Down/Left −1, with Shift ±10, Home/End min/max; drawbars Down/Right +1 position, Up/Left −1, Home 0, End 8; buttons Enter.

**R-U2 Shortcuts** (Alt = Option on macOS; matched by `KeyboardEvent.code`, with `preventDefault`): Alt+B registration manager, Alt+, settings, Alt+S STORE, Alt+Left / Alt+Right previous / next slot, Esc closes an overlay. Shortcuts never play notes.

**R-U3 Accessibility and contrast.**

- Every control is reachable with Tab in visual order: registration bar, then the sections of the upper plate and those of the lower plate, each left to right, inside each section in the order of §5.2; overlays in reading order. Focus stays inside an open overlay.
- Every control has an ARIA name equal to its legend (drawbars: `Upper 16'` …). The visible focus ring is 2 px `--legend`.
- Overlay text (`--legend` on `--overlay`) and tooltip text (`--legend` on `--tooltip`) reach at least 4.5:1. Panel legends and drawbar numbers are exempt as a hardware replica and keep their ARIA names.

### 7.8 Licensing and branding

**R-L1 JUCE licence.** JUCE 9 Starter applies only while the licensee's revenue or funding over the previous 12 months is at most $20,000. VTX-3 is a personal project owned by Marco Funk. Nothing GPL or AGPL is ever linked or shipped.

**R-L2 Sources.**

| Source | Licence | Rule |
| --- | --- | --- |
| JUCE 9.x (the release AudioPluginsCore pins) | Starter EULA | Fetched by the build, unmodified; includes lunasvg (MIT), listed in `docs/LICENSES.md` |
| AudioPluginsCore (own shared build and test code, pinned release tag) | MIT | Build and test only, fetched by the build; pins JUCE, Catch2 and pluginval |
| VST3 SDK | MIT | Via JUCE |
| Microsoft WebView2 SDK | Microsoft's WebView2 SDK licence (BSD-style) | Windows only, fetched by the build, statically linked loader |
| Svelte | MIT | Shipped in the UI bundle |
| Vite, Vitest, Playwright, Catch2, axe-core | MIT / Apache-2.0 / BSL-1.0 / MPL-2.0 | Build and test only |
| Arimo, Oswald | SIL OFL 1.1 | Bundled as woff2 |
| pluginval | GPL-3 | Downloaded by CI as a separate tool; never in the repo, never linked |
| Service and owner's manuals | manufacturer's copyright | Numbers only; no scans, images or text in the repo |

Other third-party components are allowed only under MIT, BSD, ISC, zlib, Apache-2.0, BSL-1.0 or OFL (MPL-2.0 for build and test tools only), each recorded in `docs/LICENSES.md` and `DECISIONS.md`.

**R-L3 Licence check (CI).** The build fails if any git-tracked first-party file contains the full title of the GNU GPL or of the GNU AGPL. Excluded: submodules, `docs/`, `SPEC.md` and `KICKOFF.md`. The check script assembles the titles from fragments so it does not contain them itself.

**R-L4 `docs/LICENSES.md`** lists every shipped component with its licence, and the build and test tools separately.

**R-L5 Branding.** "Korg", "CX-3", "BX-3", "Hammond" and "Leslie" (any case) never appear in `ui/src`, `plugin/` or the built plugin metadata. The modes are named **Single** and **Dual**; the effect is named **ROTARY**.

## 8. Edge cases

| Case | Behaviour |
| --- | --- |
| All drawbars at 0, selector DRAWBAR, percussion off, key click 0 | Silence. |
| All drawbars at 0 with percussion on | Only the percussion sounds. |
| Percussion switches both off | The envelope still runs; turning a switch on mid-decay sounds at the current envelope level. |
| Legato playing | No new percussion until every upper key has been up at a frame boundary. |
| Key pressed and released within one frame | Never latched: no sound, no click, no percussion trigger. |
| Several keys down inside one frame | They latch together; one click burst. |
| A key-down 3 ms after another | Its frame boundary falls inside the open click gate or after it; inside → no second burst. |
| Same key from MIDI and the computer keyboard | One key; it is released when both sources have released it. No retrigger, no second click, while it stays down. |
| Same key twice from one MIDI channel (two note-ons, or two devices on one channel) | One hold; the first note-off releases it. |
| Note outside 36–96 | Ignored, including its note-off. |
| 61 keys down, all drawbars at 8, both manuals | Rendered in full (no voice limit); the overdrive stage and the output clip. Volume is the remedy. |
| Keys 50–61 with only the 1′ drawbar | Sound the same tones as keys 38–49 (foldback). |
| Keys 38 and 50 together, 1′ only | Tone 85 through two buses (220 kΩ and 200 kΩ), summed. |
| Keys 46 and 58 together, 1⅗′ only | Tone 85 twice on one bus: twice the level. |
| Selector change with keys held | 1 ms crossfade; no click burst, no percussion trigger. |
| Preset selected, then a drawbar moved | The field changes and sets EDITED; the sound does not change until DRAWBAR is selected. |
| SLOW → FAST → SLOW within 1 s | Each rotor rate follows its own time constant from wherever it is; the low rotor barely moves. |
| Top filters changed while sounding | Crossfades over 5 ms (R-E4a); no retrigger. |
| Rotary output changed between Mono and Stereo while sounding | Takes effect at the next frame boundary; delay lines are not cleared. |
| Mode Dual → Single with lower keys held | Lower keys are released; lower registration fields are kept. |
| Mode Single → Dual with keys held from the lower receive channel | They stay on the upper manual until their note-offs, which release them there (R-M1). |
| Upper and lower receive channel equal (Dual) | Notes on that channel go to the lower manual; the upper manual receives no MIDI notes unless its channel is ALL (then it gets all other channels). |
| Program change 64–127 | Ignored. |
| Slot selected while EDITED | The edits are discarded without confirmation. |
| Several files dropped at once | Only the first is used. |
| `.vtx3bank` loaded while a rename is being typed | The rename commits afterwards on the new bank (last write wins). |
| Host calls `prepare` again | State kept, all keys released, signal path restarts (R-E14). |
| Corrupt or foreign state | Reset with the notice; standalone keeps the old file as `state.bad`. |
| Disk or IndexedDB unavailable | VTX-3 keeps running with the F-7 notice and status message. |
| Long MIDI device names | One line, shortened in the middle with `…`, full name in a tooltip. |
| Name with non-ASCII, emoji or RTL text | Each such code point becomes one `?` (§4.3). |
| Service trim typed out of range or as text | Rounded to the step and clamped / reverted (§5.5). |

## 9. Non-functional requirements

### 9.1 Performance

- **Native benchmark** (`tools/bench`): Dual mode, 20 keys held on each manual, all drawbars at 8, percussion on, OD 127, rotary on, Stereo, 48 kHz, 10 s, on a GitHub `ubuntu-24.04` runner: render time < 15 % of real time, median of 5 runs.
- **WASM benchmark:** the same benchmark compiled with emcc, run in Node 22 on the same runner: < 50 % of real time.
- **UI:** a change from any source is visible within 100 ms.

### 9.2 Platforms and formats

- **Desktop:** macOS 13+ (universal binary): Standalone, VST3, AU. Windows 10 22H2+ / 11 x64: Standalone, VST3. Ubuntu 24.04 x64 with webkit2gtk-4.1: Standalone, VST3.
- **Web:** current Chrome and Edge, with Web MIDI; Safari 17+ with the computer keyboard only; Firefox is not tested.

### 9.3 Plugin identity

```cmake
juce_add_plugin(VTX3
    PRODUCT_NAME "VTX-3"  PLUGIN_NAME "VTX-3"  VERSION 0.1.0
    COMPANY_NAME "Marco Funk"  COMPANY_COPYRIGHT "© 2026 Marco Funk"
    BUNDLE_ID com.marcofunk.vtx3
    PLUGIN_MANUFACTURER_CODE Mfnk  PLUGIN_CODE Vtx3
    DESCRIPTION "Virtual divide-down drawbar organ"
    FORMATS Standalone VST3 AU  IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE  NEEDS_MIDI_OUTPUT FALSE  IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Instrument Synth  AU_MAIN_TYPE kAudioUnitType_MusicDevice
    NEEDS_WEBVIEW2 TRUE  NEEDS_WEB_BROWSER TRUE
    MICROPHONE_PERMISSION_ENABLED FALSE  HARDENED_RUNTIME_ENABLED TRUE
    COPY_PLUGIN_AFTER_BUILD TRUE)
```

AU is built on macOS only. Never change the codes or bundle ID after the first saved DAW project. Buses: no audio input; stereo output (mono if the host asks: the left channel).

### 9.4 Binding technical constraints

- **Stack:** one C++17 static library `vtx3_core` with no JUCE dependency, used unchanged by the plugin and by the Emscripten web build; JUCE 9 `AudioProcessor` with a `WebBrowserComponent` editor; UI in Svelte 5 + TypeScript, one bundle for all builds.
- **Desktop UI loading:** the UI bundle is embedded in the binary and served to the `WebBrowserComponent` through JUCE's resource provider; no HTTP server, no file paths outside the binary.
- **Standalone window:** a custom standalone app (`JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP`) whose window shows only the editor: no JUCE "Options" button or menu, and JUCE's own standalone state saving is off (VTX-3 saves `state.bin` itself, F-7). JUCE's device settings are kept in its standalone properties file.
- **Threading:** `vtx3_core` owns all state; only the audio thread touches it; other threads talk to it through fixed-size, lock-free, allocation-free queues (commands in, events out), applied in order.
- **Public API** (signatures binding; `Command`, `Event`, `StateBlob` contents are latitude; the computer keyboard's notes arrive as commands):

```cpp
namespace vtx3 {
enum class Mode { Single, Dual };
class Instrument {
public:
  explicit Instrument(double hostSampleRate, int maxBlock);   // allocates everything here
  void prepare(double hostSampleRate, int maxBlock);          // may allocate; not on the audio thread
  bool post(const Command&);                                  // one producer thread
  bool pollEvent(Event&);                                     // one consumer thread
  void midi(const uint8_t* bytes, int len, int sampleOffset); // audio thread
  void render(float* L, float* R, int n);                     // audio thread, no alloc/lock/log
  int  latencySamples() const;
  void saveState(StateBlob&) const;  bool loadState(const StateBlob&);
};
}
```

- **Core-side text:** display-value formatting and parsing (R-P3), name normalisation (§4.3), file parsing and canonical writing (§4.5) and export names live in the core, so the plugin, standalone and web give identical results.
- **Determinism:** as R-E14.
- **Test builds** expose, through a test-only interface: capture of every tone, every bus, every fixed-filter output, every (P) output, the mixer output X, the overdrive output, the tone-control output, the rotary input, `wet_low`, `wet_high` and the output node; signal injection at any bus, at any fixed-filter output, at the overdrive input, at the tone-control input and at the rotary input; reading the percussion envelope, the click gate, both rotor rates and phases, both BBD delays and the smoothed gains; forcing key states at a given frame; posting commands at an absolute sample position.

### 9.5 Other

English only; no network access or telemetry; no raster assets in the UI; fonts bundled, nothing loads from a CDN.

## 10. External services

None. VTX-3 uses no APIs, accounts or keys. Local platform services have defined fallbacks:

| Service | Fallback |
| --- | --- |
| Audio devices (standalone) | JUCE device selector; no device → silent, everything else works |
| Web Audio, WebView2 / WebKitGTK | §5.6 |
| Web MIDI | §5.5 |
| IndexedDB / file system | F-7 |

**For tests:** Web MIDI is mocked by a test double for `navigator.requestMIDIAccess` that can inject messages; audio is checked with an `AnalyserNode` tap exposed only in test builds.

## 11. Visual direction

**Look.** The hardware panel in the owner's photo: satin charcoal plates in a walnut body (vector grain, no raster texture), white grotesque capitals with thin bracket lines, black knobs with a white pointer line, black drawbar shafts with white numbers, grey and ivory two-step caps, tall grey and ivory switches in black cut-outs with round red LEDs. The registration bar is visibly an addition: dark plates let into the walnut lid. No manufacturer's logo or model lettering (R-L5).

**Tokens**, frozen in `ui/src/theme.css`:

```css
:root {
  --body: #141110;  --panel: #2F2B29;  --wood: #5E3220;
  --overlay: #262220;  --tooltip: #0E0D0D;
  --legend: #ECE9E1;  --legend-dim: #ABA69E;
  --cap-grey: #64605E;  --cap-ivory: #E4E1D4;  --shaft: #1D1C20;
  --knob: #151416;  --pointer: #F2EFE8;
  --led-on: #FF2A3F;  --led-off: #35100F;
}
```

**Fonts.** Arimo 500/600 for legends and numbers (`font-variant-numeric: tabular-nums`); Oswald 500 for the wordmark. Both bundled as woff2.

## 12. Out of scope

- CLAP, AUv3, iOS; signed or notarised installers; public web hosting
- MIDI output of any kind; MIDI learn; SysEx
- Velocity, aftertouch, pitch bend, sustain pedal, transpose, keyboard split, more than two manuals, bass pedals
- A modelled rotary speaker cabinet, or any effect other than the BBD rotary effect, overdrive and tone control
- BBD noise, distortion and clock bleed; hum; oscillator drift and jitter; component tolerances; any "age" control
- The hardware's low-level output, SEND/RETURN jacks and a separate pre-rotary plugin output (ROTARY ON off gives the dry signal)
- Tonewheel-organ traits the original lacks: vibrato/chorus scanner, key-click from contact bounce, tonewheel leakage, percussion that mutes a drawbar
- Undo/redo; memory protect; confirmations before overwriting slots
- Command-line options; a separate keyboard-only alternative to row dragging
- The 2000 digital model of the same name
- Localisation; touch layouts; layouts below 700 × 240; microtuning

## 13. Acceptance criteria

Every criterion is an automated test whose name contains its AC ID. Core criteria (Catch2) run natively and under WASM (Node 22, the same test binary compiled with emcc) with identical expectations, except AC-E14.1 and AC-E14.2, which run natively only. UI criteria run with Playwright against the web build in Chromium and WebKit on Linux; keyboard criteria run in Vitest. Standalone-specific parts of AC-F1.1 and AC-F7.1 run as native tests of the standalone's state-file logic with `VTX3_STATE_DIR`; the UI behaviour they share with the web build is tested there.

**Test registration.** Every §13.1 criterion starts from the test registration unless its Given says otherwise: Single mode, all drawbars 0, selectors DRAWBAR, percussion switches off, PV 127, PD 64, KC 0, OD 0, BA 64, TR 64, rotary off, volume 127, expression 127, tune 64, default trims, Mono, 48 kHz, set before `prepare()` so no ramp is running. Spectral measurements use a 2^16-point FFT of steady state after a 1 s pre-roll. "Analytic response" means the response computed in the test from the component values and formulas of §7, independently of the engine code.

### 13.1 Sound engine

| ID | Given | When | Then |
| --- | --- | --- | --- |
| AC-E1.1 | Host rates 44.1, 48, 96 kHz | An impulse is injected at the tone-control input | The output peak arrives `latencySamples()` ± 1 sample later; L = R |
| AC-E1.2 | The same MIDI stream (notes, CCs, program changes at fixed absolute positions) | Rendered with host block sizes 1, 7, 64, 513, 8192, 0 | Bit-identical to the block-64 render; 0 renders nothing |
| AC-E1.3 (goldens) | 16 renders: default-bank slots 2–9 × rotary as stored / RO on with RF FAST, each set before `prepare()`, 48 kHz; note-ons for keys 13, 25, 29, 32 at sample 0, note-offs at 48 000, 72 000 samples rendered | Rendered on all three OSes and WASM | SHA-256 of the interleaved little-endian float32 output equals the committed golden hash |
| AC-E1.4 | KC 0 → 127 and U3 0 → 8 written at one frame boundary | Gains observed | Each reaches its target linearly in 5 ms ± 1 sample |
| AC-E1.5 | Plugin at 44.1 and 48 kHz; one drawbar at 8, percussion, click and rotary off, volume 127; OD 0, 64, 127, and OD, BA, TR 127 | Single notes on every footage, fundamentals from 100 Hz, output measured with AudioPluginsCore's aliasing meter | Everything from 0 Hz to f_s / 2 that is not DC or a harmonic of the note sums to < −90 dB relative to the fundamental (`TEMPLATE_ALIASING_THRESHOLD_DB`) |
| AC-E2.1 | Tune 64 | Tones 85–96 captured | Frequencies 2 000 240 / N for the twelve N of R-E2 ± 0.01 cent; each within ± 2 cents of 4434.92 … 8372.02 Hz (R); deviations from equal temperament equal the R-E2 list ± 0.02 cent |
| AC-E2.2 | Tune 64 | Tones 0, 12, 24, 48, 84 and tones 1–11 captured | Tone t − 12k = tone t / 2^k exactly; tone 0 = 32.69 Hz; no tone above tone 96 exists; every divided tone has duty 50 % ± 0.1 %; each edge of tone t − 12 coincides with a falling edge of tone t within one voice-path sample |
| AC-E2.3 | Tune 0, 64, 127 | Tone 57 (A5 divider) measured | −50.0, 0, +49.2 cents ± 0.05 cent relative to tune 64; phases continuous across the change |
| AC-E2.4 | Tones 36 and 96 | Spectrum 20 Hz–20 kHz of the voice-path capture | All alias components ≤ −70 dB relative to the fundamental |
| AC-E3.1 | Note-ons at sample offsets spread over 10 ms | Bus capture | Each key's tones appear at the first frame boundary at or after its offset; frame boundaries follow R-E1 (2.6 ms apart ± 1 sample, no drift over 60 s); onset and release are instantaneous |
| AC-E3.2 | A note-on and its note-off inside one frame | Rendered | No bus signal, no click, no percussion trigger |
| AC-E3.3 | The same key from two sources | One note-off; then the other | The key stays down after the first and is released after the second |
| AC-E4.1 | Each of the 61 keys, each footage alone | Bus captures | The tone and the bus of the R-E4 formula and table (a committed 61 × 9 golden table written out in the test data independently of `harp_table.h`); amplitude 0.25 V |
| AC-E4.2 | 1′ only; then 1⅗′ only | 1′: keys 38 and 50; keys 49 and 61. 1⅗′: keys 46 and 58 separately, then together | 1′: tone 85 on bus 4 / tone 85 on bus 5; tone 96 on bus 4 / bus 5. 1⅗′: tone 85 on bus 5 each; twice the amplitude together |
| AC-E4.3 | The harp table | Buses counted per fixed filter | 1, 3, 5, 8, 9, 7, 5, 4, 1, 1, 1 for F1 … F8, F8′, F9, F10; 45 in total, five per footage; 14 buses with 270 kΩ |
| AC-E4.4 | Top filters Gentle; 5⅓′ alone, then 2⅔′ alone; each key 42–61 | Mixer output X measured against the tone | Fundamental and third harmonic up to 16 kHz equal the analytic chain of the R-E4a band ± 0.2 dB; at key 42 the third harmonic, relative to the fundamental, is at least 9 dB below Original |
| AC-E4.5 | A chord on 5⅓′ and 2⅔′ held | Top filters switched to Gentle and back | Largest sample-to-sample step of X at most 1.25 × that without switching; after switching back X equals an unswitched render within 1e−12 V |
| AC-E4.6 | Dual, Top filters Gentle against Original | (P) outputs captured for keys below 42 and for keys 42–61 | Below key 42 no footage changes (1e−15 V); from key 42 only 5⅓′ and 2⅔′ change; lower equals upper bit for bit |
| AC-E5.1 | White noise or swept sines injected at each of the 45 buses, host rates 44.1, 48, 96 kHz | Response at the filter output | Within ± 0.5 dB of the analytic response of the R-E5 network from 20 Hz to 16 kHz, wherever the analytic response is within 60 dB of its maximum |
| AC-E5.2 | 8′ only, drawbar 8, keys 13 … 24 one at a time | Level of the fundamental and of the third harmonic at the (P) output | Equal to the analytic value (square spectrum × filter × summer) ± 0.3 dB for every key |
| AC-E6.1 | A 1 V sine injected at the fixed-filter output of each bus of each footage | (P) output | Gain R_f / R_in ± 0.1 dB at 10 kHz, inverted; first-order high-pass with −3 dB at the R-E6 corner of the footage ± 3 % |
| AC-E7.1 | 8′ drawbar at 0 … 8, key 25 | Level at the mixer output X relative to position 8 | −∞, −21, −18, −15, −12, −9, −6, −3, 0 dB ± 0.1 dB; with the drawbar-law trim at 2.0: −14 … 0 dB in 2 dB steps |
| AC-E7.2 | Keys 13, 25, 32 held | Selector I, II, III vs DRAWBAR with drawbars 888000000, 808808008, 888888888 | Each pair is bit-identical after the 1 ms crossfade has settled (20 ms) |
| AC-E7.3 | Key 25 held, 8′ at 8 | Selector DRAWBAR → I → DRAWBAR | The DRAWBAR gate follows a 1 ms time constant ± 5 %; no click burst; no percussion trigger |
| AC-E7.4 | 8′ at 8, key 25 | Mixer output X measured | Equals the analytic chain (0.25 V square × filter × summer of R-E6 × 0.33) ± 0.2 dB |
| AC-E8.1 | P4 on, PD 0, 64, 127 | Envelope read after an any-key trigger | e = 1 at the trigger frame; time to 1/e = 0.103 s, 1.12 s, 11.1 s ± 2 % |
| AC-E8.2 | P4 on, PV 127, 4′ drawbar 8, key 25 | Level of the 4′ fundamental at the mixer output X in the first 5 ms vs the same with P4 off | Ratio 6.0 ± 2 % (inside the printed 5–7) |
| AC-E8.3 | P4 and P3 on, drawbars 0 | Key 25 held, key 29 added after 300 ms; then all released and key 25 again | The second key sounds percussion at the decayed level, no re-trigger; after release the trigger fires again; the upper drawbar sound is unchanged by percussion (difference of renders = PERC term only) |
| AC-E8.4 | Dual, P4 on | A lower key alone | No percussion trigger, no percussion sound |
| AC-E9.1 | KC 127, drawbars 0 | Key-downs, one per 100 ms | The click gate, and the burst at X, last round(0.004 × 4 f_s) voice-path samples; at the output node the mean peak-to-peak over the first 200 bursts is 0.60 V ± 0.02 V (inside the printed 0.5–0.7 V) and the averaged spectrum is flat ± 3 dB from 500 Hz to 15 kHz |
| AC-E9.2 | KC 127 | Three key-downs in one frame; a key-down 2 ms after another; one 6 ms after | One burst; no second burst; a second burst. Lower-manual key-downs (Dual) also fire |
| AC-E9.3 | KC 64 | Level at X of the first burst after `prepare()` | 64/127 of the KC 127 level ± 1 % |
| AC-E10.1 | OD 0, 64, 127; sine at the overdrive input, 20 amplitudes from 1 mV to 5 V | Static transfer curve | Matches an independent Newton solution of the R-E10 equations within 1 % of Y or 1 mV; small-signal gain (1 mV) equals −(1 MΩ ∥ ((α R_p + r_d) / α)) / R_i ± 1 % (−2.000, −1.897, −1.800); output never exceeds ± 4.5 V |
| AC-E10.2 | OD 127, 1 kHz sine at 0.5 V at the overdrive input | Spectrum after decimation | Alias components ≤ −60 dB relative to the fundamental |
| AC-E10.3 | BA and TR at 0, 64, 127; white noise or swept sines at the tone-control input, 96 kHz host rate | Response | 64: flat ± 0.01 dB; 0 / 127: the analytic shelves of R-E10 ± 0.3 dB from 20 Hz to 16 kHz, so half the dB gain at 250 Hz / 3 kHz, −11.90 / +11.90 dB at 20 Hz (bass) and −11.47 / +11.47 dB at 16 kHz (treble) |
| AC-E11.1 | RF SLOW ↔ FAST | Rotor rates read | FAST settles to 6.897 Hz and 7.692 Hz ± 0.1 % (periods 145 ms / 130 ms); SLOW to the trims; after a switch the low rotor covers 63.2 % of the change in 4.84 s ± 2 %, the high rotor in 1.0 s ± 2 % |
| AC-E11.2 | FAST, settled; impulse train at the rotary input | Delay of each BBD alone | Low 5.27–6.84 ms, high 3.56–4.57 ms ± 0.05 ms, following `256 / (f_c (1 + m·tri))`; with a depth trim at 0 the delay is constant at 5.95 / 4.00 ms; at 200 % the range follows the formula |
| AC-E11.3 | Depth trims 0, AM trim 0; white noise at the rotary input | Response of `wet_low` and `wet_high` | Within ± 1.5 dB of the analytic filter cascades of R-E11 from 50 Hz to 2 kHz (low) and 300 Hz to 6 kHz (high) |
| AC-E11.4 | FAST, AM trim 35 and 0; 2 kHz sine at the rotary input | Envelope of `wet_high` | Modulated at 7.692 Hz between 1.0 and 0.65 of its maximum ± 0.01; unmodulated at 0 |
| AC-E11.5 | 200 Hz sine at the rotary input, depth trims 0 | RO off vs on, measured at `out` (the volume input) | Off: `out` = input bit for bit after 20 ms; on: `0.5·in + 0.7·wet_low + 0.7·wet_high` ± 0.1 dB; the RO change follows a 1 ms time constant ± 5 % |
| AC-E11.6 | Mono vs Stereo, FAST | L and R compared | Mono: L = R bit-identical; Stereo: L bit-identical to the Mono render, R delays and AM are those of `−tri` |
| AC-E12.1 | Expression 127: volume 0, 64, 127; then volume 127, expression 64 | Gain from rotary output to engine output | 0; 64/127 × 0.25; 0.25 (± 0.01 dB); 0.25 × (64/127)²; engine output never exceeds ± 1.0 (a 10 V sine at volume 127 reaches exactly ± 1.0) |
| AC-E13.1 | Dual; the same key and drawbars on upper and lower | (P) outputs captured | Lower equals upper bit for bit; M_lower joins the mixer; Single mode renders no lower signal even with lower fields set |
| AC-E14.1 | Native build with subnormal checks | 60 s of silence after a chord, 44.1/48/96 kHz | No subnormal in any state variable |
| AC-E14.2 | Native build; allocation hook (replaced `operator new`/`malloc`) and a test-build mutex/log wrapper used by all project code | 10 s of notes, CCs, commands, mode switches | Zero allocations, locks or logs in `render()`/`midi()` |
| AC-E14.3 | A chord held | `prepare()` called again | All keys released; registration and settings kept; rotor phases 0; the following render is bit-identical to a new instance's; the next click burst repeats the first burst of the session bit for bit |

### 13.2 MIDI

| ID | Given | When | Then |
| --- | --- | --- | --- |
| AC-M1.1 | Single; upper channel ALL / 3 | Notes on channels 1 and 3 | Both / only 3 sound |
| AC-M1.2 | Dual; upper ALL, lower 2; then upper 2, lower 2 | Notes on channels 1 and 2 | 1 → upper, 2 → lower; then 2 → lower and 1 → nothing |
| AC-M1.3 | Each R-M1 row | Sent | The stated effect; CC16 = 127 → U1 = 8; CC18 = 64 → U3 = 4; CC80 = 70 → II; notes 35 and 97 ignored; velocity 1 and 127 render identically; an unlisted CC, pitch bend and a 30-byte SysEx change nothing |
| AC-M1.4 | RF SLOW | CC64 0, 127, 0, 127; then CC1 100; CC1 10 | After each: SLOW, FAST, FAST, SLOW; FAST; SLOW |
| AC-M1.5 | Keys held from MIDI and from the computer keyboard | CC123; a receive-channel change | MIDI-held keys released at the next frame boundary; computer-keyboard keys stay |
| AC-M1.6 | — | Program change 5; 64 | Slot 6 selected; ignored |
| AC-M1.7 | Single, upper ALL, lower 2; key held by a channel-2 note-on | Mode → Dual; the channel-2 note-off | The key is released on the upper manual |
| AC-M2.1 | Running-status notes with interleaved F8 | Received | All notes play |

### 13.3 Panel, flows, files

| ID | Given | When | Then |
| --- | --- | --- | --- |
| AC-P1.1 | Every control, both modes | Moved | Its §4.1 / §4.2 value changes; the lower manual has controls only in Dual; the wordmark shows in both |
| AC-P2.1 | CLEAN | Each edit source; an unchanged-value host write (tested first); TUNE and VOLUME; a rename of the current slot | EDITED; still CLEAN; still CLEAN; still CLEAN |
| AC-P3.1 | Every knob at 0, 64, 127 and every drawbar at 0, 4, 8 | Tooltip and host strings | Identical and formatted per R-P3 (`Upper 8' 4 = -12.0 dB`; drawbar 0 = `off`) |
| AC-P4.1 | — | A free slot of the default bank is read | Fields and name equal R-P4 |
| AC-F1.1 | Standalone with saved state on slot 5; a corrupt `state.bin`; web | Start | Slot 5 shown; reset notice and `state.bad` exists; the start card shows first and its dismissing click activates nothing |
| AC-F3.1 | EDITED on slot 3, a chord held with percussion on | ▶; ◀ on slot 1 | Slot 4 loads with its name, CLEAN, the chord keeps sounding with the new registration, no percussion trigger; slot 64 |
| AC-F4.1 | EDITED on slot 3 | STORE; "Store here" on row 9 | Slot 3 written with name, CLEAN, notice "Stored to 3"; slot 9 written and current |
| AC-F5.1 | Registration manager | Load `.vtx3`; load `.vtx3bank`; rename a row to `é😀abcdefghijklm`; drag row 2 → 9; export bank and registration; a `.wav`; two files dropped; Cancel in the file dialog | Each as F-5 / §4.3 / §5.4 with the stated notices; the name becomes `??abcdefghij`; Cancel changes nothing |
| AC-F6.1 | Dual with keys held on both manuals | Mode → Single → Dual | Lower keys released, upper keep sounding; panel redraws; lower fields unchanged after the round trip |
| AC-F6.2 | Desktop editor and web page, Single, one scale | Mode → Dual → Single; the same in a host that keeps its window size | Width 852 → 1400 → 852 × scale, height and saved scale unchanged; in that host the editor stays inside the area it has, saved scale unchanged |
| AC-F7.1 | Standalone (`VTX3_STATE_DIR`) and web | A drawbar edit and a STORE, quit within 1 s / reload; a failed standalone write; IndexedDB disabled | The same state returns; the previous `state.bin` stays intact and the status line and status message show; the status message "Changes will not be saved in this browser." shows |
| AC-F8.1 | Service overlay | High rotor slow rate typed 1.50, 9, abc; Reset; a trim change while CLEAN | 1.50; 2.00; reverted; 0.83; still CLEAN; values survive a restart |
| AC-D1.1 | Every §4.7 field set to non-default values | `saveState` → `loadState` | All fields equal; expression is 127 |
| AC-D1.2 | Blobs with bad CRC, bad magic, truncated, version 0; a newer-version blob; a version-1 blob; a zero-length blob | Loaded | First-run state and the notice; the known fields loaded, no notice; every field loaded and Top filters on Original; first-run state, no notice |
| AC-D4.1 | Empty storage | Start | The R-D4 state including the §4.2 and §4.4 defaults and default trims |
| AC-D5.1 | A `.vtx3` and a `.vtx3bank` written by VTX-3; files with `"vtx3": 2`, a missing key, 8 drawbars, a float, a drawbar value 9, a 20-character name, an extra key; a file of 1 MiB + 1 | Import then export; import | Byte-identical and in the §4.5 layout; rejected ×5 with the notice, name truncated to 12, extra key ignored; rejected |
| AC-D5.2 | Panel-state names `GOSPEL 1`, empty, `___`, `con` | Export registration | `GOSPEL 1.vtx3`, `registration.vtx3`, `registration.vtx3`, `con_.vtx3` |
| AC-D6.1 | The default bank | Slots 1–9 play key 25 | Peak > −60 dBFS; names as §15.3 |

### 13.4 Plugin, UI, keyboard, licensing, build, performance

| ID | Given | When | Then |
| --- | --- | --- | --- |
| AC-PL1 | VST3 on macOS, Windows, Linux (xvfb); AU on macOS | pluginval at strictness 5 | Pass |
| AC-PL2 | Plugin | The processor's parameters and programs enumerated; a slot renamed | 32 parameters with the §4.6 IDs, order, names and strings; 64 programs named after the slots; the rename updates the program name |
| AC-PL3 | `getStateInformation` during playback → `setStateInformation` into a new instance; then `setCurrentProgram` with the current slot while EDITED | Compared | Identical state; the EDITED panel state is kept |
| AC-S1.1 | Every registration field at random values (seed 1) | Set via command, panel (the bridge message the UI sends), CC, host (plugin-side native test with the real `AudioProcessor`) | Identical core state, one event per change |
| AC-S2.1 | Current slot 3, CLEAN | Host automation; a CC | Slot still 3; EDITED |
| AC-S3.1 | Plugin test host | A slot selection | Each changed host parameter is notified once; within the next 2 s nothing more is notified or re-applied |
| AC-S3.2 | A UI showing a non-default state | Page reload / editor reopen | Every displayed value and LED equals the state before |
| AC-S3.3 | Web with mocked MIDI | CC18 = 127 injected | The upper 8′ drawbar shows 8 within 100 ms |
| AC-K1.1 | Play on | Each mapped key | The R-K1 note, octave or footswitch effect occurs on the upper manual |
| AC-K2.1 | Play on | Key repeat; octave change while held; blur; text focus; play toggled off; Ctrl+A; `isComposing`; Tab | No repeat note-on; the original note is released; all released ×3; no note ×2; focus moves |
| AC-K2.2 | The plugin build | First open | Play is off; M turns it on |
| AC-U1.1 | Knobs, drawbars, TUNE | Knob drag 20 px up, Ctrl-drag 20 px up, one wheel notch up, Shift + one notch up, typing 12 / abc; TUNE typed 10; drawbar drag 60 px down, typed 5, typed 9; a focused drawbar with Down, End | +10, +2, +1, +10, clamp 127 / revert; tune 77 (+10.2 cents); +3 positions, 5, 8; +1, 8 |
| AC-U2.1 | — | Each R-U2 shortcut | Its action occurs and no note sounds |
| AC-U3.1 | Both modes | Tab from the first control to the last; axe-core; contrast script over `theme.css` | Every control receives focus once in R-U3 order with a visible ring; no missing names; R-U3 pairs ≥ 4.5:1 |
| AC-SC1 | Chromium on Linux | Screenshots at 50/100/200 % in both modes, the manager, Settings, Service | ≤ 0.1 % pixel difference from committed baselines (generated by the implementer) |
| AC-SC2 | Web | Before the gesture; served without COOP/COEP; `requestMIDIAccess` rejected | The start card shows; the isolation message shows; Settings shows "MIDI not available — use the computer keyboard." |
| AC-SC3 | `ui/dist` | Inspected | No png/jpg/gif/webp/bmp files and no `data:image/` raster URIs |
| AC-L1.1 | The repo | The licence check runs; then a test plants the GNU GPL title in a first-party file of a temporary copy of the repo | Passes; fails |
| AC-L4.1 / L5.1 | Repo | `docs/LICENSES.md` inspected; case-insensitive grep for the R-L5 words in `ui/src`, `plugin/`, built metadata | Contains every shipped component; no hits |
| AC-B1 | A clean checkout | The README commands run on macOS, Windows and Ubuntu, and the emcc build on Ubuntu | All targets build and all tests pass |
| AC-B2 | `npm run web` from the repository root | The page is opened (Chromium, WebKit), the start card dismissed, then key A pressed | Served on `http://localhost:5173` with COOP/COEP; analyser RMS > −60 dBFS |
| AC-N1.1 | §9.1 benchmarks | Run in CI | Native < 15 %, WASM < 50 % of real time; µs per 128-sample block reported in the CI log |

### 13.5 Traceability

| Rules / flows | Covered by |
| --- | --- |
| R-E1 – R-E14 | AC-E1.x – AC-E14.x (matching numbers) |
| R-M1, R-M2 | AC-M1.x, AC-M2.1 |
| R-P1 – R-P4 | AC-P1.1 – AC-P4.1 |
| R-S1 – R-S3 | AC-S1.1 – AC-S3.3, AC-PL3 |
| R-D1 – R-D5 | AC-D1.x, AC-F7.1 (R-D2, R-D3), AC-D4.1, AC-D5.x |
| R-K1, R-K2 | AC-K1.1, AC-K2.x |
| R-U1 – R-U3 | AC-U1.1 – AC-U3.1 |
| R-L1 – R-L5 | AC-L1.1, AC-L4.1, AC-L5.1 |
| F-1 – F-8 | AC-F1.1, AC-P2.1 (F-2), AC-F3.1, AC-F4.1, AC-F5.1, AC-F6.1, AC-F6.2, AC-F7.1, AC-F8.1 |
| §4.6, §5, §9, §15 | AC-PL1–PL3, AC-SC1–SC3, AC-N1.1, AC-B1/B2, AC-D6.1 |

## 14. Implementer's latitude

These are yours to decide. Record every such choice in `DECISIONS.md`.

- **Tone generation method** (integer counters at a high internal rate, phase accumulators with rational increments, polyBLEP, minBLEP, …) as long as AC-E2.x pass.
- **Filter discretisation** for R-E5, R-E10 and R-E11 as long as the response criteria pass at every tested host rate (the tone-control shelves are fixed as bilinear with pre-warping, R-E10).
- **Decimator design** as long as R-E1's passband and stop band and AC-E1.1 hold.
- **Overdrive solver** (Newton per sample, a precomputed table per pot value with interpolation, …) as long as AC-E10.1 and AC-E10.2 pass; extra oversampling inside the stage is allowed.
- **BBD model:** a variable-rate sampled line with zero-order hold, or a fractional delay line, as long as AC-E11.2 and AC-E11.3 pass.
- **Float precision** (float or double per stage), identical in all builds.
- **Retuning (D) constants** under the precedence rule of the preface.
- **Internal architecture beyond §9.4:** queue sizes and overflow policy, `Command` / `Event` / `StateBlob` structures, how state is snapshotted for a host save, the UI bridge (recommended: JUCE `WebBrowserComponent` native integration on desktop, `AudioWorkletNode.port` on the web), how the web page shows the saved state before the first gesture, coefficient-update granularity during BA/TR ramps.
- **State blob field layout** (documented in `docs/STATE.md`, self-delimiting per §4.7).
- **Build system details and CI structure,** including the pinned versions of JUCE 9.x, emsdk, Catch2 and the npm packages (each pinned and recorded in `DECISIONS.md`; the WASM goldens depend on the emsdk pin). A small in-repo JSON reader/writer or a permissive library (R-L2).
- **Repository layout.** Recommended:

  ```
  vtx3/
    SPEC.md  KICKOFF.md  CMakeLists.txt  package.json
    core/include/vtx3/  core/organ/ (tonegen.cpp keyscan.cpp harp_table.h filters.cpp mixer.cpp
                                     percussion.cpp click.cpp overdrive.cpp tone.cpp rotary.cpp constants.h)
    core/panel/
    tests/ (engine/ panel/ golden/)  plugin/  web/ (worklet.cpp, build.sh)
    ui/src/ (panel/ manager/ settings/ bridge.ts keyboard.ts theme.css fonts/)
    banks/ (vtx3-default.vtx3bank, default/*.json)  tools/ (make_default_bank.py, bench/, capture/)
    docs/  .github/workflows/
  ```
- **Order of work.** Recommended, with gates: 1 tone generator and key scan (AC-E2, E3) → 2 harp table, filters, summers, mixer (AC-E4–E7) → 3 percussion, click, overdrive, tone (AC-E8–E10) → 4 rotary (AC-E11) → 5 state, panel logic, files → 6 WASM goldens → 7 plugin (pluginval) → 8 UI → 9 web and performance.
- **Visual details** not fixed in §5 and §11: exact spacing inside boxes, knob and cap shapes, wood texture, the EDITED dot, tooltip layout and delay, hover styles, the widgets used for the choices in Settings (as long as R-U3 holds), the type-in field's look, the drag feedback in the manager.
- **The eight default-bank registrations' programming** (sound quality is not gated).
- **Default folder** of the open/save dialogs.
- **`tools/capture/`:** a script that renders the §15.4 measurement protocol as a MIDI file and a results template. Not a gate.

## 15. Delivery

### 15.1 How it is run

The README documents configure, build and test for desktop with CMake ≥ 3.25 (options `VTX3_BUILD_PLUGIN`, `VTX3_BUILD_WEB`, `VTX3_BUILD_TESTS`) and the system packages each OS needs, the WASM build (`web/build.sh`, on macOS and Linux) and `npm run web` (from the repository root). `npm run web` needs the WASM build in `ui/public/`; if it is missing, it stops with a message naming `web/build.sh`.

**CI** (GitHub Actions): the matrix covers macOS (universal), Windows (MSVC), Ubuntu 24.04 (webkit2gtk-4.1) and wasm (on Ubuntu); it runs every §13 criterion, the licence check and the benchmarks; signing steps are present but skipped unless their secrets exist.

### 15.2 Web (local hosting)

`web/build.sh` compiles `vtx3_core` plus `web/worklet.cpp` with the pinned emcc (`-O3 -msimd128 -sAUDIO_WORKLET -sWASM_WORKERS`) into `ui/public/`. `npm run web` starts the Vite dev server on `http://localhost:5173` (strict port: if it is taken, it exits with a message) with `Cross-Origin-Opener-Policy: same-origin` and `Cross-Origin-Embedder-Policy: require-corp`, also for `vite preview`. The page title is `VTX-3`. Page states as §5.6.

### 15.3 Default bank

`banks/vtx3-default.vtx3bank` is generated by `tools/make_default_bank.py` (Python 3.10+, standard library only) from readable JSON in `banks/default/*.json`, and is committed. The build embeds the committed file into the core; building needs no Python.

| Slot | Content |
| --- | --- |
| 1 | `INIT` (R-P4) |
| 2–9 | Eight original registrations: `JAZZ`, `GOSPEL`, `ROCK`, `BALLAD`, `PERC`, `FULL`, `FLUTES`, `REGGAE` |
| 10–64 | `INIT` |

### 15.4 Human follow-ups (not agent acceptance)

Each row is a (D) value a document check or a hardware measurement can replace, or a check only a person can do.

| Item | Constant(s) | How to close it |
| --- | --- | --- |
| Which top-octave bus has F8′ | `harp_table.h` (2′) | Board inspection: find the one Sallen-Key stage among the five top-octave filters |
| Top-octave divisors and duty | N set, `TOS_DUTY` 0.50 | Divider data sheet (some listings give this part a 30 % duty) |
| Bus summing law, edge phase | linear, falling-edge | Tone-LSI data sheet, or scope one bus with 1, 2, 3 keys |
| Scan clock | 2.6 ms frame | Scope the scan clock; record single-key attacks with KEY CLICK at 0 |
| Signal level | A_S 0.25 V, 0.25 per volt | Output voltage of one 8′ key at full volume |
| Drawbar law | 3 dB per step | Nine level readings on one drawbar |
| Percussion | decay law, 6:1 ratio, linear VCA | Scope the envelope at decay min / max |
| Key click | uniform noise, not retriggerable, instant gate edges, `CLICK_AMP_V` (the one-shot parts 270 kΩ / 0.022 µF compute to 6.5 ms against the printed 4 ms; its output is smoothed by 1 MΩ / 1000 pF) | Record bursts for single keys and fast repeats |
| Overdrive | topology (v1.3: the pot divides Y to the diodes, so OD 0 is clean; the earlier series topology distorted 4–8 % at OD 0), diode parameters, ± 4.5 V and the soft rail's 1 V knee (v1.4) (the chosen diodes give a small-signal gain of −1.8 at OD 127) | Re-read the stage on a cleaner scan; sine sweep at three knob positions |
| Tone control | ± 12 dB, 250 Hz, 3 kHz | Derive from the Baxandall values, or sweep at min / centre / max |
| Rotary effect | f_c, m, slow rates, AM depth and phase, mix gains, 800 Hz high-pass, pre-filter of the high path, 1.0 s high-rotor time constant | Sine sweeps and impulses into RETURN, recorded at the output on slow, fast and during switching; frequency-count both BBD clocks |
| Dual mode | shared master oscillator, percussion on upper only | Two-manual service manual |
| Panel artwork, cap colours, control positions | §5.2, §11 | The owner's photo of a hardware panel (left block of a one-manual instrument) |
| Real devices and browsers | — | Play the standalone and plugin with a real MIDI keyboard on each OS, in at least one DAW per format; the web build in Chrome, Edge and Safari |
| Distribution | — | Signed and notarised installers; public hosting; a name and trade-dress check before any release |

### 15.5 Sources

The research notes and manuals behind §7 are kept outside this project (see the preface). The implementer does not need them.

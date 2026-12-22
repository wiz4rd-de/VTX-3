// Core-side text (§9.4 "Core-side text", R-P3, §4.3, §5.3, §5.5): the one set of formatting and parsing
// functions used by the UI bridge, the plugin's host strings and the core itself. Implemented in
// core/panel/text.cpp. The `...To` variants write into caller buffers and never allocate (the bridge's
// event path and the audio thread use them); the std::string functions wrap them.
//
// Every display value is computed with integer arithmetic or the engine's deterministic math
// (core/organ/dmath.h), so all builds (native, WASM) format identically. round() is SPEC §2 rounding
// (halves away from zero).
#pragma once

#include <cstddef>
#include <string>
#include <string_view>

#include "vtx3/event.h"
#include "vtx3/params.h"

namespace vtx3::text {

// Every string produced by the `...To` display functions fits in this many bytes (including the NUL).
constexpr std::size_t kMaxDisplayBytes = 64;

// §4.3: decode UTF-8 (each byte of an invalid sequence counts as one character); each character outside
// 0x20..0x7E becomes one '?'; truncate to 12 characters; remove trailing spaces. Writes 0..12 bytes to
// `out` and returns the length. Allocation-free. The first 48 input bytes always determine the result.
int normaliseName(const char* bytes, std::size_t len, char out[kNameMaxChars]);

// Number of characters (§2: Unicode code points; each byte of an invalid UTF-8 sequence counts as one).
std::size_t characterCount(std::string_view utf8);

// R-P3 tooltip string of a knob or drawbar: "<legend> <v> = <engine value>" (`Upper 8' 4 = -12.0 dB`,
// `Volume 7.9 = -2.1 dB`, `Tune +10.2 = +10.2 cents`); for buttons "<legend>: <state>" (`ROTARY ON: off`,
// `SLOW/FAST: FAST`, `4': on`, `2 2/3': off`). For the selectors (US, LS) it is the selected choice name
// (`II`); the per-button tooltips come from selectorButtonTooltip(). Drawbar strings depend on the
// drawbar-law trim (tenths of a dB per step). Other params: their setting / trim display.
std::string tooltip(Param p, int value, int drawbarLawTenths);
// Tooltip of selector button `button` (0 DRAWBAR, 1 I, 2 II, 3 III) when the selector holds `value`
// (`II: selected`, `I: off`).
std::string selectorButtonTooltip(Param selector, int button, int value);
// The "v shown and typed" part of R-P3 (`4`, `7.9`, `+10.2`), the initial text of a type-in field; for
// trims the number of the "Shown as" text (`0.70`). Empty where typing is not offered.
std::string shownValue(Param p, int value);
// Host value string (§4.6, R-P3): equal to tooltip() for knobs and drawbars (and Volume, Tune); `OFF` /
// `ON` for Bool parameters; the choice name (`DRAWBAR`, `I`, `II`, `III`, `SLOW`, `FAST`) for Choice
// parameters.
std::string hostValue(Param p, int value, int drawbarLawTenths);
// Service trims (§4.4 "Shown as"): `0.70 Hz`, `100 %`, `3.0 dB/step`.
std::string trimDisplay(Param trim, int value);
// Settings values for the UI: Mode `Single`/`Dual`, RotaryOutput `Mono`/`Stereo`, TopFilters `Original`/`Gentle`, KeyboardPlay `on`/`off`,
// Zoom `Fit`/`50 %`..`200 %`, channels `ALL`/`1`..`16`. Empty for params without a display.
std::string settingDisplay(Param p, int value);

// Allocation-free variants: write at most cap - 1 bytes plus a NUL and return the length written.
std::size_t tooltipTo(Param p, int value, int drawbarLawTenths, char* out, std::size_t cap);
std::size_t selectorButtonTooltipTo(Param selector, int button, int value, char* out, std::size_t cap);
std::size_t shownValueTo(Param p, int value, char* out, std::size_t cap);
std::size_t hostValueTo(Param p, int value, int drawbarLawTenths, char* out, std::size_t cap);
std::size_t trimDisplayTo(Param trim, int value, char* out, std::size_t cap);
std::size_t settingDisplayTo(Param p, int value, char* out, std::size_t cap);
std::size_t noticeTextTo(NoticeKind kind, int slot, char* out, std::size_t cap);

// Typed entry (R-U1 knobs and drawbars, §5.5 trims) and host text entry (§4.6). Returns false for a
// non-number (the caller reverts); otherwise the clamped result in `out`:
//   knobs (PV PD KC OD BA TR, Volume): typed on the 0.0-10.0 scale, round(v * 12.7);
//   TUNE: typed in cents, round(cents * 64 / 50) + 64;  drawbars: round(v), 0..8;
//   trims: typed in the "Shown as" unit, rounded to the step, then clamped;
//   Bool (P4 P3 RO): `ON` / `OFF` (any case) or a number;  Choice (US LS RF): a choice name (any case) or
//   its index.
// A number is optional surrounding blanks, an optional sign and decimal digits with an optional point
// (`7.9`, `-3`, `.5`, `+10.`); the computation is exact on the typed decimal (digits after the ninth
// decimal place are ignored). Settings, Expression and WindowScale have no typed entry (false).
bool parseTyped(Param p, std::string_view typed, int& out);

// Notice texts (§5.3, §5.4). The file-name notices take a name or path: the directory is removed and a
// name longer than 40 characters is shortened in the middle with `…` (§5.4).
std::string noticeText(NoticeKind kind, int slot);       // "Stored to 3", "State was reset."
std::string shortenFileName(std::string_view fileName);  // > 40 characters: first 20 + "…" + last 19
std::string_view baseName(std::string_view path);        // the part after the last '/' or '\'
std::string notVtx3File(std::string_view fileName);      // "Not a VTX-3 file: <file name>"
std::string couldNotRead(std::string_view fileName);     // "Could not read <file name>"
std::string loadedFile(std::string_view fileName);       // "Loaded <file name>"
std::string bankLoadedFrom(std::string_view fileName);   // "Bank loaded from <file name>"
std::string storedTo(int slot);                          // "Stored to <slot>"
std::string couldNotWrite(std::string_view path);        // "Could not write <path>"
std::string couldNotSaveState(std::string_view reason);  // "Could not save state: <reason>"

}  // namespace vtx3::text

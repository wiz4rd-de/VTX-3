// Core-side text (§9.4 "Core-side text", R-P3, §4.3, §5.3, §5.5): the one set of formatting and parsing
// functions used by the UI bridge, the plugin's host strings and the core itself. Implemented in
// core/panel/text.cpp (slice S6). Only normaliseName() is used on the audio thread and never allocates.
#pragma once

#include <cstddef>
#include <string>
#include <string_view>

#include "vcx3/event.h"
#include "vcx3/params.h"

namespace vcx3::text {

// §4.3: decode UTF-8 (each byte of an invalid sequence counts as one character); each character outside
// 0x20..0x7E becomes one '?'; truncate to 12 characters; remove trailing spaces. Writes 0..12 bytes to
// `out` and returns the length. Allocation-free. The first 48 input bytes always determine the result.
int normaliseName(const char* bytes, std::size_t len, char out[kNameMaxChars]);

// R-P3 tooltip string of a knob or drawbar: "<legend> <v> = <engine value>" (`Upper 8' 4 = -12.0 dB`,
// `Volume 7.9 = -2.1 dB`, `Tune +10.2 = +10.2 cents`); for buttons "<legend>: <state>" (`ROTARY ON: off`,
// `SPEED: FAST`, `4': on`). For the selectors (US, LS) use selectorButtonTooltip(). Drawbar strings depend
// on the drawbar-law trim (tenths of a dB per step).
std::string tooltip(Param p, int value, int drawbarLawTenths);
// Tooltip of selector button `button` (0 DRAWBAR, 1 I, 2 II, 3 III) when the selector holds `value`
// (`II: selected`).
std::string selectorButtonTooltip(Param selector, int button, int value);
// The "v shown and typed" part of R-P3 (`4`, `7.9`, `+10.2`), the initial text of a type-in field.
std::string shownValue(Param p, int value);
// Host value string (§4.6, R-P3): equal to tooltip() for knobs and drawbars; `OFF` / `ON` for Bool
// parameters; the choice name (`DRAWBAR`, `I`, `II`, `III`, `SLOW`, `FAST`) for Choice parameters.
std::string hostValue(Param p, int value, int drawbarLawTenths);
// Service trims (§4.4 "Shown as"): `0.70 Hz`, `100 %`, `3.0 dB/step`.
std::string trimDisplay(Param trim, int value);
// Settings values for the UI: Mode `Single`/`Dual`, RotaryOutput `Mono`/`Stereo`, KeyboardPlay `on`/`off`,
// Zoom `Fit`/`50 %`..`200 %`, channels `ALL`/`1`..`16`. Empty for params without a display.
std::string settingDisplay(Param p, int value);

// Typed entry (R-U1 knobs and drawbars, §5.5 trims, host text entry of §4.6). Returns false for a
// non-number (the caller reverts); otherwise the clamped result in `out` (knobs: round(v * 12.7); TUNE:
// round(cents * 64 / 50) + 64; drawbars 0..8; trims rounded to the step, then clamped).
bool parseTyped(Param p, std::string_view typed, int& out);

// Notice texts (§5.3, §5.4).
std::string noticeText(NoticeKind kind, int slot);       // "Stored to 3", "State was reset."
std::string shortenFileName(std::string_view fileName);  // > 40 characters: shortened in the middle with …
std::string notVcx3File(std::string_view fileName);      // "Not a VCX3 file: <file name>"
std::string couldNotRead(std::string_view fileName);     // "Could not read <file name>"
std::string loadedFile(std::string_view fileName);       // "Loaded <file name>"
std::string bankLoadedFrom(std::string_view fileName);   // "Bank loaded from <file name>"
std::string couldNotWrite(std::string_view path);        // "Could not write <path>"
std::string couldNotSaveState(std::string_view reason);  // "Could not save state: <reason>"

}  // namespace vcx3::text

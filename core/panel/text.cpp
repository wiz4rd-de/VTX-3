// Core-side text (R-P3, §4.3, §4.4, §5.3, §5.4, R-U1, §5.5). See vtx3/text.h.
#include "vtx3/text.h"

#include <cstdint>
#include <cstring>

#include "organ/dmath.h"
#include "panel/utf8.h"

namespace vtx3::text {

namespace {

// Bounded writer into a caller buffer (always NUL-terminated when cap > 0).
class Buf {
public:
  Buf(char* out, std::size_t cap) : p_(out), cap_(cap) {
    if (cap_ > 0) p_[0] = '\0';
  }
  void put(char c) {
    if (n_ + 1 < cap_) {
      p_[n_++] = c;
      p_[n_] = '\0';
    }
  }
  void put(const char* s) {
    while (*s != '\0') put(*s++);
  }
  void put(std::string_view s) {
    for (char c : s) put(c);
  }
  void putInt(int64_t v) {
    if (v < 0) {
      put('-');
      v = -v;
    }
    char d[24];
    int k = 0;
    do {
      d[k++] = static_cast<char>('0' + v % 10);
      v /= 10;
    } while (v > 0);
    while (k > 0) put(d[--k]);
  }
  // Unsigned fixed point: v / 10^decimals with exactly `decimals` digits after the point.
  void putFixed(int64_t v, int decimals) {
    if (v < 0) {
      put('-');
      v = -v;
    }
    int64_t scale = 1;
    for (int i = 0; i < decimals; ++i) scale *= 10;
    putInt(v / scale);
    if (decimals > 0) {
      put('.');
      int64_t frac = v % scale;
      for (int64_t s = scale / 10; s > 0; s /= 10) {
        put(static_cast<char>('0' + frac / s));
        frac %= s;
      }
    }
  }
  // R-P3: one decimal; 0.0 without sign, other values with + or -.
  void putSigned1(int64_t tenths) {
    if (tenths == 0) {
      put("0.0");
      return;
    }
    put(tenths > 0 ? '+' : '-');
    putFixed(tenths > 0 ? tenths : -tenths, 1);
  }
  std::size_t size() const { return n_; }

private:
  char* p_;
  std::size_t cap_;
  std::size_t n_ = 0;
};

// round(num / den) for den > 0, halves away from zero (SPEC §2), exact.
int64_t roundDiv(int64_t num, int64_t den) {
  const int64_t a = num < 0 ? -num : num;
  const int64_t q = (2 * a + den) / (2 * den);
  return num < 0 ? -q : q;
}

int clampInt(int64_t v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : static_cast<int>(v)); }

bool isDrawbar(Param p) {
  return (p >= Param::U1 && p <= Param::U9) || (p >= Param::L1 && p <= Param::L9);
}
bool isKnob(Param p) {
  switch (p) {
    case Param::PV: case Param::PD: case Param::KC: case Param::OD: case Param::BA: case Param::TR:
    case Param::Volume:
      return true;
    default:
      return false;
  }
}
bool isBool(Param p) { return p == Param::P4 || p == Param::P3 || p == Param::RO; }
bool isSelector(Param p) { return p == Param::US || p == Param::LS; }

const char* const kSelectorNames[4] = {"DRAWBAR", "I", "II", "III"};

// Knob position on the 0.0-10.0 scale in tenths: round(v / 12.7 * 10) = round(100 v / 127).
int64_t knobTenths(int v) { return roundDiv(100 * static_cast<int64_t>(v), 127); }
// Tune in tenths of a cent: round((v - 64) * 50 / 64 * 10) = round((v - 64) * 125 / 16).
int64_t tuneTenths(int v) { return roundDiv(static_cast<int64_t>(v - 64) * 125, 16); }

// Engine value of R-P3 for knobs (and the volume-type dB of VOLUME, KEY CLICK, PERCUSSION VOLUME).
void putEngineValue(Buf& b, Param p, int v) {
  switch (p) {
    case Param::Volume:
    case Param::KC:
    case Param::PV:
      if (v <= 0) {
        b.put("-inf dB");
      } else {
        b.putSigned1(dmath::lround(dmath::gainToDb(static_cast<double>(v) / 127.0) * 10.0));
        b.put(" dB");
      }
      break;
    case Param::OD:   // R_p = 1 MOhm x (1 - OD/127), in kOhm (R-E10)
      b.putInt(roundDiv(1000 * static_cast<int64_t>(127 - v), 127));
      b.put(" kOhm");
      break;
    case Param::BA:
    case Param::TR: {   // shelf gain 12 dB x clamp((v - 64)/63, -1, 1) (R-E10)
      const int d = v - 64 < -63 ? -63 : (v - 64 > 63 ? 63 : v - 64);
      b.putSigned1(roundDiv(120 * static_cast<int64_t>(d), 63));
      b.put(" dB");
      break;
    }
    case Param::PD: {   // tau = 22 uF x (4.7 kOhm + 500 kOhm x a), a = (10^(2x) - 1)/99, x = PD/127 (R-E8)
      const double x = static_cast<double>(v) / 127.0;
      const double a = (dmath::pow10(2.0 * x) - 1.0) / 99.0;
      const double tau = 22e-6 * (4700.0 + 500000.0 * a);
      const int64_t ms = dmath::lround(tau * 1000.0);
      if (ms < 1000) {
        b.putInt(ms);
        b.put(" ms");
      } else {
        b.putFixed(dmath::lround(tau * 100.0), 2);
        b.put(" s");
      }
      break;
    }
    default:
      break;
  }
}

// --- typed-number parsing (exact decimal) ---

struct Decimal {
  bool negative = false;
  bool huge = false;       // magnitude >= 10^6: saturates every range
  int64_t mantissa = 0;    // value = mantissa / 10^digits
  int digits = 0;          // decimal places kept (<= 9)
  int64_t scale() const {
    int64_t s = 1;
    for (int i = 0; i < digits; ++i) s *= 10;
    return s;
  }
};

bool isBlank(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'; }

std::string_view trim(std::string_view s) {
  while (!s.empty() && isBlank(s.front())) s.remove_prefix(1);
  while (!s.empty() && isBlank(s.back())) s.remove_suffix(1);
  return s;
}

bool parseDecimal(std::string_view s, Decimal& d) {
  s = trim(s);
  std::size_t i = 0;
  if (i < s.size() && (s[i] == '+' || s[i] == '-')) {
    d.negative = s[i] == '-';
    ++i;
  }
  bool any = false;
  int intDigits = 0;
  while (i < s.size() && s[i] >= '0' && s[i] <= '9') {
    any = true;
    if (d.mantissa != 0 || s[i] != '0') ++intDigits;
    if (intDigits > 6) d.huge = true;
    if (!d.huge) d.mantissa = d.mantissa * 10 + (s[i] - '0');
    ++i;
  }
  if (i < s.size() && s[i] == '.') {
    ++i;
    while (i < s.size() && s[i] >= '0' && s[i] <= '9') {
      any = true;
      if (!d.huge && d.digits < 9) {
        d.mantissa = d.mantissa * 10 + (s[i] - '0');
        ++d.digits;
      }
      ++i;
    }
  }
  return any && i == s.size();
}

bool equalsIgnoreCase(std::string_view a, const char* b) {
  const std::size_t n = std::strlen(b);
  if (a.size() != n) return false;
  for (std::size_t i = 0; i < n; ++i) {
    char x = a[i], y = b[i];
    if (x >= 'a' && x <= 'z') x = static_cast<char>(x - 32);
    if (y >= 'a' && y <= 'z') y = static_cast<char>(y - 32);
    if (x != y) return false;
  }
  return true;
}

// round(value * num / den), saturating.
int64_t scaled(const Decimal& d, int64_t num, int64_t den, int lo, int hi) {
  if (d.huge) return d.negative ? lo : hi;
  const int64_t m = d.negative ? -d.mantissa : d.mantissa;
  return roundDiv(m * num, d.scale() * den);
}

std::string withFile(const char* prefix, std::string_view fileName) {
  std::string s(prefix);
  s += shortenFileName(baseName(fileName));
  return s;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------
// Names (§4.3)

int normaliseName(const char* bytes, std::size_t len, char out[kNameMaxChars]) {
  int n = 0;
  std::size_t i = 0;
  const auto* u = reinterpret_cast<const unsigned char*>(bytes);
  while (i < len && n < kNameMaxChars) {
    uint32_t cp = 0;
    const std::size_t used = utf8::decode(u + i, len - i, cp);
    out[n++] = (used > 0 && cp >= 0x20 && cp <= 0x7E) ? static_cast<char>(cp) : '?';
    i += used > 0 ? used : 1;
  }
  while (n > 0 && out[n - 1] == ' ') --n;
  for (int k = n; k < kNameMaxChars; ++k) out[k] = '\0';
  return n;
}

std::size_t characterCount(std::string_view s) {
  std::size_t count = 0;
  std::size_t i = 0;
  const auto* u = reinterpret_cast<const unsigned char*>(s.data());
  while (i < s.size()) {
    uint32_t cp = 0;
    const std::size_t used = utf8::decode(u + i, s.size() - i, cp);
    i += used > 0 ? used : 1;
    ++count;
  }
  return count;
}

// ---------------------------------------------------------------------------------------------------------
// Display strings (R-P3, §4.4)

std::size_t tooltipTo(Param p, int v, int law, char* out, std::size_t cap) {
  Buf b(out, cap);
  if (isDrawbar(p)) {
    b.put(paramInfo(p).name);
    b.put(' ');
    b.putInt(v);
    b.put(" = ");
    if (v <= 0) {
      b.put("off");
    } else {   // g(p) = 10^(-L (8 - p)/20): -L x (8 - p) dB, exact in tenths
      b.putSigned1(-static_cast<int64_t>(law) * (8 - v));
      b.put(" dB");
    }
    return b.size();
  }
  if (isKnob(p)) {
    b.put(paramInfo(p).name);
    b.put(' ');
    b.putFixed(knobTenths(v), 1);
    b.put(" = ");
    putEngineValue(b, p, v);
    return b.size();
  }
  switch (p) {
    case Param::Tune:
      b.put("Tune ");
      b.putSigned1(tuneTenths(v));
      b.put(" = ");
      b.putSigned1(tuneTenths(v));
      b.put(" cents");
      return b.size();
    case Param::P4:
      b.put(v ? "4': on" : "4': off");
      return b.size();
    case Param::P3:
      b.put(v ? "2 2/3': on" : "2 2/3': off");
      return b.size();
    case Param::RO:
      b.put(v ? "ROTARY ON: on" : "ROTARY ON: off");
      return b.size();
    case Param::RF:   // legend = the printed text of the SLOW/FAST button (§2, §5.2; DECISIONS.md)
      b.put(v ? "SLOW/FAST: FAST" : "SLOW/FAST: SLOW");
      return b.size();
    case Param::US:
    case Param::LS:
      b.put(kSelectorNames[clampInt(v, 0, 3)]);
      return b.size();
    default:
      break;
  }
  if (isTrim(p)) return trimDisplayTo(p, v, out, cap);
  return settingDisplayTo(p, v, out, cap);
}

std::size_t selectorButtonTooltipTo(Param, int button, int value, char* out, std::size_t cap) {
  Buf b(out, cap);
  b.put(kSelectorNames[clampInt(button, 0, 3)]);
  b.put(button == value ? ": selected" : ": off");
  return b.size();
}

std::size_t shownValueTo(Param p, int v, char* out, std::size_t cap) {
  Buf b(out, cap);
  if (isDrawbar(p)) {
    b.putInt(v);
  } else if (isKnob(p)) {
    b.putFixed(knobTenths(v), 1);
  } else if (p == Param::Tune) {
    b.putSigned1(tuneTenths(v));
  } else if (p == Param::TrimSlowLow || p == Param::TrimSlowHigh) {
    b.putFixed(v, 2);
  } else if (p == Param::TrimDrawbarLaw) {
    b.putFixed(v, 1);
  } else if (p == Param::TrimDepthLow || p == Param::TrimDepthHigh || p == Param::TrimAmDepth) {
    b.putInt(v);
  }
  return b.size();
}

std::size_t hostValueTo(Param p, int v, int law, char* out, std::size_t cap) {
  Buf b(out, cap);
  if (isBool(p)) {
    b.put(v ? "ON" : "OFF");
    return b.size();
  }
  if (isSelector(p)) {
    b.put(kSelectorNames[clampInt(v, 0, 3)]);
    return b.size();
  }
  if (p == Param::RF) {
    b.put(v ? "FAST" : "SLOW");
    return b.size();
  }
  return tooltipTo(p, v, law, out, cap);
}

std::size_t trimDisplayTo(Param p, int v, char* out, std::size_t cap) {
  Buf b(out, cap);
  switch (p) {
    case Param::TrimSlowLow:
    case Param::TrimSlowHigh:
      b.putFixed(v, 2);
      b.put(" Hz");
      break;
    case Param::TrimDepthLow:
    case Param::TrimDepthHigh:
    case Param::TrimAmDepth:
      b.putInt(v);
      b.put(" %");
      break;
    case Param::TrimDrawbarLaw:
      b.putFixed(v, 1);
      b.put(" dB/step");
      break;
    default:
      break;
  }
  return b.size();
}

std::size_t settingDisplayTo(Param p, int v, char* out, std::size_t cap) {
  Buf b(out, cap);
  switch (p) {
    case Param::Mode:
      b.put(v ? "Dual" : "Single");
      break;
    case Param::RotaryOutput:
      b.put(v ? "Stereo" : "Mono");
      break;
    case Param::TopFilters:
      b.put(v ? "Gentle" : "Original");
      break;
    case Param::KeyboardPlay:
      b.put(v ? "on" : "off");
      break;
    case Param::Zoom:
      if (v == kZoomFit) {
        b.put("Fit");
      } else {
        b.putInt(v);
        b.put(" %");
      }
      break;
    case Param::UpperChannel:
      if (v == kChannelAll) b.put("ALL");
      else b.putInt(v);
      break;
    case Param::LowerChannel:
      b.putInt(v);
      break;
    default:
      break;
  }
  return b.size();
}

std::size_t noticeTextTo(NoticeKind kind, int slot, char* out, std::size_t cap) {
  Buf b(out, cap);
  switch (kind) {
    case NoticeKind::StoredTo:
      b.put("Stored to ");
      b.putInt(slot);
      break;
    case NoticeKind::StateReset:
      b.put("State was reset.");
      break;
    case NoticeKind::None:
      break;
  }
  return b.size();
}

std::string tooltip(Param p, int value, int law) {
  char buf[kMaxDisplayBytes];
  return std::string(buf, tooltipTo(p, value, law, buf, sizeof buf));
}

std::string selectorButtonTooltip(Param selector, int button, int value) {
  char buf[kMaxDisplayBytes];
  return std::string(buf, selectorButtonTooltipTo(selector, button, value, buf, sizeof buf));
}

std::string shownValue(Param p, int value) {
  char buf[kMaxDisplayBytes];
  return std::string(buf, shownValueTo(p, value, buf, sizeof buf));
}

std::string hostValue(Param p, int value, int law) {
  char buf[kMaxDisplayBytes];
  return std::string(buf, hostValueTo(p, value, law, buf, sizeof buf));
}

std::string trimDisplay(Param trim, int value) {
  char buf[kMaxDisplayBytes];
  return std::string(buf, trimDisplayTo(trim, value, buf, sizeof buf));
}

std::string settingDisplay(Param p, int value) {
  char buf[kMaxDisplayBytes];
  return std::string(buf, settingDisplayTo(p, value, buf, sizeof buf));
}

std::string noticeText(NoticeKind kind, int slot) {
  char buf[kMaxDisplayBytes];
  return std::string(buf, noticeTextTo(kind, slot, buf, sizeof buf));
}

// ---------------------------------------------------------------------------------------------------------
// Typed entry (R-U1, §5.5, §4.6)

bool parseTyped(Param p, std::string_view typed, int& out) {
  if (index(p) >= kNumParams) return false;
  const ParamInfo& info = paramInfo(p);
  const std::string_view t = trim(typed);
  if (isBool(p)) {
    if (equalsIgnoreCase(t, "ON")) { out = 1; return true; }
    if (equalsIgnoreCase(t, "OFF")) { out = 0; return true; }
  } else if (isSelector(p)) {
    for (int i = 0; i < 4; ++i)
      if (equalsIgnoreCase(t, kSelectorNames[i])) { out = i; return true; }
  } else if (p == Param::RF) {
    if (equalsIgnoreCase(t, "FAST")) { out = 1; return true; }
    if (equalsIgnoreCase(t, "SLOW")) { out = 0; return true; }
  }
  Decimal d;
  if (!parseDecimal(t, d)) return false;
  int64_t v;
  if (isKnob(p)) {
    v = scaled(d, 127, 10, info.min, info.max);              // round(v x 12.7)
  } else if (p == Param::Tune) {
    if (d.huge) v = d.negative ? info.min : info.max;
    else v = scaled(d, 64, 50, info.min, info.max) + 64;    // round(cents x 64/50) + 64
  } else if (isDrawbar(p) || isBool(p) || isSelector(p) || p == Param::RF) {
    v = scaled(d, 1, 1, info.min, info.max);
  } else if (p == Param::TrimSlowLow || p == Param::TrimSlowHigh) {
    v = scaled(d, 100, 1, info.min, info.max);              // step 0.01 Hz
  } else if (p == Param::TrimDrawbarLaw) {
    v = scaled(d, 10, 1, info.min, info.max);               // step 0.1 dB
  } else if (p == Param::TrimDepthLow || p == Param::TrimDepthHigh || p == Param::TrimAmDepth) {
    v = scaled(d, 1, 1, info.min, info.max);                // step 1 %
  } else {
    return false;                                           // settings: no typed entry
  }
  out = clampInt(v, info.min, info.max);
  return true;
}

// ---------------------------------------------------------------------------------------------------------
// Notices (§5.3, §5.4)

std::string_view baseName(std::string_view path) {
  const std::size_t k = path.find_last_of("/\\");
  return k == std::string_view::npos ? path : path.substr(k + 1);
}

std::string shortenFileName(std::string_view name) {
  constexpr std::size_t kMax = 40, kHead = 20, kTail = 19;
  const std::size_t count = characterCount(name);
  if (count <= kMax) return std::string(name);
  // Byte offsets of the character boundaries we keep.
  const auto* u = reinterpret_cast<const unsigned char*>(name.data());
  std::size_t i = 0, chars = 0, headEnd = 0, tailStart = 0;
  while (i < name.size()) {
    if (chars == kHead) headEnd = i;
    if (chars == count - kTail) tailStart = i;
    uint32_t cp = 0;
    const std::size_t used = utf8::decode(u + i, name.size() - i, cp);
    i += used > 0 ? used : 1;
    ++chars;
  }
  std::string s(name.substr(0, headEnd));
  s += "\xE2\x80\xA6";   // U+2026
  s += name.substr(tailStart);
  return s;
}

std::string notVtx3File(std::string_view fileName) { return withFile("Not a VTX-3 file: ", fileName); }
std::string couldNotRead(std::string_view fileName) { return withFile("Could not read ", fileName); }
std::string loadedFile(std::string_view fileName) { return withFile("Loaded ", fileName); }
std::string bankLoadedFrom(std::string_view fileName) { return withFile("Bank loaded from ", fileName); }
std::string storedTo(int slot) { return noticeText(NoticeKind::StoredTo, slot); }
std::string couldNotWrite(std::string_view path) { return "Could not write " + std::string(path); }
std::string couldNotSaveState(std::string_view reason) { return "Could not save state: " + std::string(reason); }

}  // namespace vtx3::text

// State blob codec (§4.7, R-D1), the first-run state (R-D4) and the embedded default bank (§15.3).
// The byte layout is documented in docs/STATE.md.
#include "vcx3/state_codec.h"

#include <array>
#include <cstring>

#include "vcx3/files.h"
#include "vcx3/text.h"

#if VCX3_HAVE_DEFAULT_BANK
extern const char vcx3_default_bank_text[];
extern const unsigned long vcx3_default_bank_text_size;
#endif

namespace vcx3 {

namespace {

constexpr uint8_t kMagic[4] = {'V', 'C', 'X', '3'};
constexpr uint16_t kVersion = 1;
constexpr uint32_t kHeaderBytes = 4 + 2 + 4;                     // magic, version, prefix length
constexpr uint32_t kRegistrationBytes = kNumRegistrationFields + 1 + kNameMaxChars;   // 43
constexpr int kNumSavedGlobals = kNumGlobalParams - 1;           // everything except Expression
constexpr uint32_t kPrefixBytes = 1 + 1 + kRegistrationBytes * (1 + kNumSlots) + 2 * kNumSavedGlobals;
constexpr uint32_t kCrcBytes = 4;

// The saved global params in blob order (docs/STATE.md).
constexpr std::array<Param, kNumSavedGlobals> kSavedGlobals = {
    Param::Volume,      Param::Tune,         Param::UpperChannel, Param::LowerChannel,  Param::Mode,
    Param::RotaryOutput, Param::KeyboardPlay, Param::Zoom,        Param::WindowScale,   Param::TrimSlowLow,
    Param::TrimSlowHigh, Param::TrimDepthLow, Param::TrimDepthHigh, Param::TrimAmDepth, Param::TrimDrawbarLaw,
};

constexpr std::array<uint32_t, 256> makeCrcTable() {
  std::array<uint32_t, 256> t{};
  for (uint32_t i = 0; i < 256; ++i) {
    uint32_t c = i;
    for (int k = 0; k < 8; ++k) c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
    t[i] = c;
  }
  return t;
}
constexpr std::array<uint32_t, 256> kCrcTable = makeCrcTable();

class Writer {
public:
  explicit Writer(StateBlob& b) : b_(b) { b_.size = 0; }
  void u8(uint32_t v) {
    if (b_.size < StateBlob::kCapacity) b_.data[b_.size++] = static_cast<uint8_t>(v);
  }
  void u16(uint32_t v) {
    u8(v & 0xFF);
    u8((v >> 8) & 0xFF);
  }
  void u32(uint32_t v) {
    u16(v & 0xFFFF);
    u16(v >> 16);
  }
  void registration(const NamedRegistration& r) {
    for (int i = 0; i < kNumRegistrationFields; ++i) u8(r.reg.field[i]);
    const int len = r.nameLen <= kNameMaxChars ? r.nameLen : kNameMaxChars;
    u8(static_cast<uint32_t>(len));
    for (int i = 0; i < kNameMaxChars; ++i) u8(i < len ? static_cast<uint8_t>(r.name[i]) : 0u);
  }

private:
  StateBlob& b_;
};

class Reader {
public:
  Reader(const uint8_t* p, uint32_t n) : p_(p), n_(n) {}
  uint32_t u8() { return pos_ < n_ ? p_[pos_++] : 0u; }
  uint32_t u16() {
    const uint32_t lo = u8();
    return lo | (u8() << 8);
  }
  uint32_t u32() {
    const uint32_t lo = u16();
    return lo | (u16() << 16);
  }
  // A registration; out-of-range fields read as their INIT value, the name is normalised (§4.3) and an
  // impossible name length reads as the INIT name.
  void registration(NamedRegistration& r) {
    const NamedRegistration init = initRegistration();
    for (int i = 0; i < kNumRegistrationFields; ++i) {
      const int v = static_cast<int>(u8());
      r.reg.field[i] = isValidValue(paramAt(i), v) ? static_cast<uint8_t>(v) : init.reg.field[i];
    }
    const uint32_t len = u8();
    char raw[kNameMaxChars];
    for (int i = 0; i < kNameMaxChars; ++i) raw[i] = static_cast<char>(u8());
    if (len > static_cast<uint32_t>(kNameMaxChars)) {
      r.nameLen = init.nameLen;
      std::memcpy(r.name, init.name, kNameMaxChars);
    } else {
      r.nameLen = static_cast<uint8_t>(text::normaliseName(raw, len, r.name));
    }
  }

private:
  const uint8_t* p_;
  uint32_t n_;
  uint32_t pos_ = 0;
};

struct DefaultBank {
  NamedRegistration slots[kNumSlots];
  bool embedded = false;
};

DefaultBank makeDefaultBank() {
  DefaultBank b;
  const NamedRegistration init = initRegistration();
  for (NamedRegistration& s : b.slots) s = init;
#if VCX3_HAVE_DEFAULT_BANK
  const files::ParseResult r =
      files::parse("vcx3-default.vcx3bank", reinterpret_cast<const uint8_t*>(vcx3_default_bank_text),
                   static_cast<std::size_t>(vcx3_default_bank_text_size));
  if (r.ok && r.kind == files::FileKind::Bank) {
    for (int i = 0; i < kNumSlots; ++i) b.slots[i] = r.bank[i];
    b.embedded = true;
  }
#endif
  return b;
}

const DefaultBank& theDefaultBank() {
  // Parsed once, on first use (the Instrument constructor, through PanelModel): later calls never allocate.
  static const DefaultBank bank = makeDefaultBank();
  return bank;
}

}  // namespace

uint32_t crc32(const uint8_t* data, std::size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  for (std::size_t i = 0; i < n; ++i) c = kCrcTable[(c ^ data[i]) & 0xFFu] ^ (c >> 8);
  return c ^ 0xFFFFFFFFu;
}

NamedRegistration initRegistration() {
  NamedRegistration r{};
  for (int i = 0; i < kNumRegistrationFields; ++i) r.reg.field[i] = static_cast<uint8_t>(paramInfo(paramAt(i)).def);
  r.nameLen = 4;
  std::memcpy(r.name, "INIT", 4);
  return r;
}

const NamedRegistration* defaultBank() { return theDefaultBank().slots; }

bool defaultBankEmbedded() { return theDefaultBank().embedded; }

void firstRunState(CoreState& out, bool keyboardPlayDefault) {
  std::memset(&out, 0, sizeof out);
  const NamedRegistration* bank = defaultBank();
  for (int s = 0; s < kNumSlots; ++s) out.bank[s] = bank[s];
  out.panel = out.bank[0];
  out.currentSlot = 1;
  out.edited = 0;
  for (int i = kNumRegistrationFields; i < kNumParams; ++i) out.set(paramAt(i), paramInfo(paramAt(i)).def);
  out.set(Param::KeyboardPlay, keyboardPlayDefault ? 1 : 0);
}

LoadResult decodeState(const StateBlob& blob, CoreState& out) {
  if (blob.size == 0) return LoadResult::Empty;
  if (blob.size > StateBlob::kCapacity || blob.size < kHeaderBytes + kCrcBytes) return LoadResult::Corrupt;
  const uint32_t body = blob.size - kCrcBytes;
  const uint32_t stored = static_cast<uint32_t>(blob.data[body]) | (static_cast<uint32_t>(blob.data[body + 1]) << 8) |
                          (static_cast<uint32_t>(blob.data[body + 2]) << 16) |
                          (static_cast<uint32_t>(blob.data[body + 3]) << 24);
  if (crc32(blob.data, body) != stored) return LoadResult::Corrupt;   // checked over the whole blob first
  if (std::memcmp(blob.data, kMagic, 4) != 0) return LoadResult::Corrupt;
  Reader r(blob.data + 4, body - 4);
  const uint32_t version = r.u16();
  if (version == 0) return LoadResult::Corrupt;
  const uint32_t prefix = r.u32();
  if (prefix != kPrefixBytes || kHeaderBytes + prefix > body) return LoadResult::Corrupt;   // truncated
  if (version == kVersion && kHeaderBytes + prefix != body) return LoadResult::Corrupt;

  CoreState s;
  firstRunState(s, paramInfo(Param::KeyboardPlay).def != 0);
  const uint32_t slot = r.u8();
  const uint32_t edited = r.u8();
  s.currentSlot = (slot >= 1 && slot <= static_cast<uint32_t>(kNumSlots)) ? static_cast<uint8_t>(slot) : 1;
  s.edited = edited <= 1 ? static_cast<uint8_t>(edited) : 0;
  r.registration(s.panel);
  for (NamedRegistration& b : s.bank) r.registration(b);
  for (Param p : kSavedGlobals) {
    const int v = static_cast<int16_t>(r.u16());
    s.set(p, isValidValue(p, v) ? v : paramInfo(p).def);
  }
  s.set(Param::Expression, paramInfo(Param::Expression).def);
  out = s;
  return version == kVersion ? LoadResult::Ok : LoadResult::OkNewerVersion;
}

void encodeState(const CoreState& s, StateBlob& blob) {
  Writer w(blob);
  for (uint8_t m : kMagic) w.u8(m);
  w.u16(kVersion);
  w.u32(kPrefixBytes);
  w.u8(s.currentSlot);
  w.u8(s.edited);
  w.registration(s.panel);
  for (const NamedRegistration& b : s.bank) w.registration(b);
  for (Param p : kSavedGlobals) w.u16(static_cast<uint16_t>(static_cast<int16_t>(s.get(p))));
  const uint32_t crc = crc32(blob.data, blob.size);
  w.u32(crc);
}

}  // namespace vcx3

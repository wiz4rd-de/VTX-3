// Registration and bank files (§4.5, R-D5): strict reading, canonical writing and export names.
#include "vcx3/files.h"

#include <cstring>

#include "panel/json.h"
#include "panel/utf8.h"
#include "vcx3/text.h"

namespace vcx3::files {

namespace {

// The §4.5 keys of a registration in canonical order, with the field each integer key maps to.
struct ScalarKey {
  const char* key;
  Param param;
};
constexpr ScalarKey kScalars[] = {
    {"perc_4", Param::P4},       {"perc_223", Param::P3},  {"perc_vol", Param::PV}, {"perc_decay", Param::PD},
    {"click", Param::KC},        {"overdrive", Param::OD}, {"bass", Param::BA},     {"treble", Param::TR},
    {"rotary_on", Param::RO},    {"rotary_fast", Param::RF},
};

bool equalsIgnoreCase(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  for (std::size_t i = 0; i < a.size(); ++i) {
    char x = a[i], y = b[i];
    if (x >= 'A' && x <= 'Z') x = static_cast<char>(x + 32);
    if (y >= 'A' && y <= 'Z') y = static_cast<char>(y + 32);
    if (x != y) return false;
  }
  return true;
}

bool readInt(const json::Document& d, const json::Node* n, int lo, int hi, uint8_t& out) {
  int64_t v = 0;
  if (n == nullptr || !d.toInt(*n, v) || v < lo || v > hi) return false;
  out = static_cast<uint8_t>(v);
  return true;
}

bool readField(const json::Document& d, const json::Node& obj, const char* key, Param p, Registration& r) {
  const ParamInfo& info = paramInfo(p);
  return readInt(d, d.member(obj, key), info.min, info.max, r.field[index(p)]);
}

bool readDrawbars(const json::Document& d, const json::Node& obj, const char* key, Param first, Registration& r) {
  const json::Node* a = d.member(obj, key);
  if (a == nullptr || a->type != json::Type::Array || a->count != kNumDrawbars) return false;
  int f = 0;
  for (uint32_t i = a->first; i != 0; i = d.nextSibling(i), ++f)
    if (!readInt(d, &d.node(i), 0, 8, r.field[index(first) + f])) return false;
  return true;
}

// One registration object (the "vcx3" key is the caller's business; unknown keys are ignored).
bool readRegistration(const json::Document& d, const json::Node& obj, NamedRegistration& out) {
  if (obj.type != json::Type::Object) return false;
  NamedRegistration r{};
  const json::Node* name = d.member(obj, "name");
  if (name == nullptr || name->type != json::Type::String) return false;
  std::string raw;
  d.decodeString(*name, raw);
  r.nameLen = static_cast<uint8_t>(text::normaliseName(raw.data(), raw.size(), r.name));
  if (!readDrawbars(d, obj, "upper", Param::U1, r.reg)) return false;
  if (!readField(d, obj, "upper_sel", Param::US, r.reg)) return false;
  if (!readDrawbars(d, obj, "lower", Param::L1, r.reg)) return false;
  if (!readField(d, obj, "lower_sel", Param::LS, r.reg)) return false;
  for (const ScalarKey& k : kScalars)
    if (!readField(d, obj, k.key, k.param, r.reg)) return false;
  out = r;
  return true;
}

bool versionIsOne(const json::Document& d, const json::Node& root) {
  int64_t v = 0;
  const json::Node* n = d.member(root, "vcx3");
  return n != nullptr && d.toInt(*n, v) && v == 1;
}

void appendName(std::string& s, const NamedRegistration& r) {
  s += '"';
  for (int i = 0; i < r.nameLen && i < kNameMaxChars; ++i) {
    const char c = r.name[i];
    if (c == '"' || c == '\\') s += '\\';
    s += c;
  }
  s += '"';
}

void appendInt(std::string& s, int v) { s += std::to_string(v); }

void appendDrawbars(std::string& s, const Registration& r, Param first) {
  s += '[';
  for (int f = 0; f < kNumDrawbars; ++f) {
    if (f > 0) s += ", ";
    appendInt(s, r.field[index(first) + f]);
  }
  s += ']';
}

// The canonical body of one registration; `indent` spaces before every line, `withVersion` for .vcx3.
void appendRegistration(std::string& s, const NamedRegistration& r, const char* indent, bool withVersion) {
  const std::string in(indent);
  const std::string member = in + "  ";
  s += in + "{\n";
  if (withVersion) s += member + "\"vcx3\": 1,\n";
  s += member + "\"name\": ";
  appendName(s, r);
  s += ",\n";
  s += member + "\"upper\": ";
  appendDrawbars(s, r.reg, Param::U1);
  s += ",\n";
  s += member + "\"upper_sel\": ";
  appendInt(s, r.reg.field[index(Param::US)]);
  s += ",\n";
  s += member + "\"lower\": ";
  appendDrawbars(s, r.reg, Param::L1);
  s += ",\n";
  s += member + "\"lower_sel\": ";
  appendInt(s, r.reg.field[index(Param::LS)]);
  for (const ScalarKey& k : kScalars) {
    s += ",\n";
    s += member + "\"" + k.key + "\": ";
    appendInt(s, r.reg.field[index(k.param)]);
  }
  s += "\n" + in + "}";
}

}  // namespace

FileKind kindFromName(std::string_view fileName) {
  const std::string_view name = text::baseName(fileName);
  const std::size_t dot = name.find_last_of('.');
  if (dot == std::string_view::npos) return FileKind::Unknown;
  const std::string_view ext = name.substr(dot + 1);
  if (equalsIgnoreCase(ext, "vcx3")) return FileKind::Registration;
  if (equalsIgnoreCase(ext, "vcx3bank")) return FileKind::Bank;
  return FileKind::Unknown;
}

ParseResult parse(std::string_view fileName, const uint8_t* bytes, std::size_t len) {
  ParseResult res;
  res.kind = kindFromName(fileName);
  if (res.kind == FileKind::Unknown) return res;
  if (len > kMaxFileBytes || (bytes == nullptr && len > 0)) return res;
  const auto* p = reinterpret_cast<const unsigned char*>(bytes);
  std::size_t n = len;
  if (n >= 3 && p[0] == 0xEF && p[1] == 0xBB && p[2] == 0xBF) {   // an initial byte-order mark is ignored
    p += 3;
    n -= 3;
  }
  if (!utf8::valid(p, n)) return res;
  json::Document d;
  if (!d.parse(reinterpret_cast<const char*>(p), n)) return res;
  const json::Node& root = d.root();
  if (root.type != json::Type::Object || !versionIsOne(d, root)) return res;
  if (res.kind == FileKind::Registration) {
    if (!readRegistration(d, root, res.reg)) return res;
  } else {
    const json::Node* regs = d.member(root, "registrations");
    if (regs == nullptr || regs->type != json::Type::Array || regs->count != kNumSlots) return res;
    int s = 0;
    for (uint32_t i = regs->first; i != 0; i = d.nextSibling(i), ++s)
      if (!readRegistration(d, d.node(i), res.bank[s])) return res;
  }
  res.ok = true;
  return res;
}

std::string writeRegistration(const NamedRegistration& r) {
  std::string s;
  s.reserve(512);
  appendRegistration(s, r, "", true);
  s += '\n';
  return s;
}

std::string writeBank(const NamedRegistration (&bank)[kNumSlots]) {
  std::string s;
  s.reserve(64 * 512);
  s += "{\n  \"vcx3\": 1,\n  \"registrations\": [\n";
  for (int i = 0; i < kNumSlots; ++i) {
    appendRegistration(s, bank[i], "    ", false);
    s += i + 1 < kNumSlots ? ",\n" : "\n";
  }
  s += "  ]\n}\n";
  return s;
}

std::string registrationExportName(const NamedRegistration& panel) {
  std::string s;
  bool onlyUnderscores = true;
  for (int i = 0; i < panel.nameLen && i < kNameMaxChars; ++i) {
    const char c = panel.name[i];
    const bool keep = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' ||
                      c == '_' || c == ' ';
    s += keep ? c : '_';
    if (s.back() != '_') onlyUnderscores = false;
  }
  if (s.empty() || onlyUnderscores) {
    s = "registration";
  } else {
    static const char* const kReserved[] = {"CON", "PRN", "AUX", "NUL"};
    bool reserved = false;
    for (const char* r : kReserved) reserved = reserved || equalsIgnoreCase(s, r);
    if (s.size() == 4 && (equalsIgnoreCase(s.substr(0, 3), "COM") || equalsIgnoreCase(s.substr(0, 3), "LPT")) &&
        s[3] >= '1' && s[3] <= '9')
      reserved = true;
    if (reserved) s += '_';
  }
  return s + ".vcx3";
}

}  // namespace vcx3::files

// §4.5 / R-D5 files: strict reading, canonical writing (byte-identical round trip), export names
// (AC-D5.1, AC-D5.2), and the notices of an import through the bridge.
#include <catch2/catch_test_macros.hpp>

#include <string>

#include "test_p_common.h"
#include "vtx3/files.h"
#include "vtx3/text.h"

using namespace vtx3;
using namespace vtx3ptest;

namespace {

files::ParseResult parseText(const std::string& name, const std::string& s) {
  return files::parse(name, reinterpret_cast<const uint8_t*>(s.data()), s.size());
}

// The exact layout of §4.5 (the GOSPEL example).
const char* const kSpecExample =
    "{\n"
    "  \"vtx3\": 1,\n"
    "  \"name\": \"GOSPEL\",\n"
    "  \"upper\": [8, 8, 8, 0, 0, 0, 0, 0, 0],\n"
    "  \"upper_sel\": 0,\n"
    "  \"lower\": [0, 0, 8, 8, 0, 0, 0, 0, 0],\n"
    "  \"lower_sel\": 0,\n"
    "  \"perc_4\": 0,\n"
    "  \"perc_223\": 0,\n"
    "  \"perc_vol\": 100,\n"
    "  \"perc_decay\": 40,\n"
    "  \"click\": 40,\n"
    "  \"overdrive\": 0,\n"
    "  \"bass\": 64,\n"
    "  \"treble\": 64,\n"
    "  \"rotary_on\": 0,\n"
    "  \"rotary_fast\": 0\n"
    "}\n";

std::string replaced(std::string s, const std::string& from, const std::string& to) {
  const std::size_t k = s.find(from);
  REQUIRE(k != std::string::npos);
  s.replace(k, from.size(), to);
  return s;
}

std::string exportName(const char* name) { return files::registrationExportName(named(name, {})); }

}  // namespace

TEST_CASE("AC-D5.1 a .vtx3 and a .vtx3bank written by VTX-3 import and export byte-identically, in the §4.5 layout",
          "[panel][files]") {
  NamedRegistration gospel = initRegistration();
  gospel.nameLen = 6;
  std::memcpy(gospel.name, "GOSPEL", 6);
  const std::string written = files::writeRegistration(gospel);
  CHECK(written == kSpecExample);
  const files::ParseResult r = parseText("GOSPEL.vtx3", written);
  REQUIRE(r.ok);
  CHECK(r.kind == files::FileKind::Registration);
  CHECK(files::writeRegistration(r.reg) == written);

  // A registration with every field off its default and a name needing escapes.
  const NamedRegistration odd = named("a\"b\\c d", {{Param::U1, 1}, {Param::U9, 7}, {Param::US, 3}, {Param::L4, 2},
                                                      {Param::LS, 1}, {Param::P4, 1}, {Param::P3, 1}, {Param::PV, 0},
                                                      {Param::PD, 127}, {Param::KC, 1}, {Param::OD, 126},
                                                      {Param::BA, 0}, {Param::TR, 127}, {Param::RO, 1}, {Param::RF, 1}});
  const std::string w2 = files::writeRegistration(odd);
  CHECK(w2.find("\"name\": \"a\\\"b\\\\c d\",\n") != std::string::npos);
  const files::ParseResult r2 = parseText("x.VTX3", w2);
  REQUIRE(r2.ok);
  CHECK(sameRegistration(r2.reg, odd));
  CHECK(files::writeRegistration(r2.reg) == w2);

  // Bank: the default bank written, imported, exported; and the committed file itself.
  NamedRegistration bank[kNumSlots];
  for (int s = 0; s < kNumSlots; ++s) bank[s] = defaultBank()[s];
  const std::string bw = files::writeBank(bank);
  const files::ParseResult rb = parseText("VTX-3 bank.vtx3bank", bw);
  REQUIRE(rb.ok);
  CHECK(rb.kind == files::FileKind::Bank);
  CHECK(files::writeBank(rb.bank) == bw);
  CHECK(bw.rfind("{\n  \"vtx3\": 1,\n  \"registrations\": [\n    {\n      \"name\": \"INIT\",\n", 0) == 0);
  CHECK(bw.find("\n    },\n    {\n      \"name\": \"JAZZ\",\n") != std::string::npos);
  REQUIRE(bw.size() > 12);
  CHECK(bw.substr(bw.size() - 12) == "    }\n  ]\n}\n");
  CHECK(bw.find('\r') == std::string::npos);
  CHECK(defaultBankEmbedded());

  // Through the bridge (web): import then export gives the same bytes.
  auto inst = firstRun();
  FakeHost host;
  Bridge bridge(*inst, Platform::Standalone, host);
  bridge.uiConnected();
  pump(*inst, bridge);
  bridge.importFile("/some/dir/GOSPEL.vtx3", reinterpret_cast<const uint8_t*>(written.data()), written.size());
  bridge.importFile("VTX-3 bank.vtx3bank", reinterpret_cast<const uint8_t*>(bw.data()), bw.size());
  pump(*inst, bridge);
  bridge.handleUiMessage(R"({"t":"export","what":"registration"})");
  bridge.handleUiMessage(R"({"t":"export","what":"bank"})");
  pump(*inst, bridge);
  pump(*inst, bridge);
  REQUIRE(host.saved.size() == 2);
  CHECK(host.saved[0].first == "GOSPEL.vtx3");
  CHECK(host.saved[0].second == written);
  CHECK(host.saved[1].first == "VTX-3 bank.vtx3bank");
  CHECK(host.saved[1].second == bw);
  std::vector<std::string> notices;
  for (const UiMsg& m : ofType(take(host), "notice")) notices.push_back(m.str("text"));
  REQUIRE(notices.size() == 2);
  CHECK(notices[0] == "Loaded GOSPEL.vtx3");
  CHECK(notices[1] == "Bank loaded from VTX-3 bank.vtx3bank");
}

TEST_CASE("AC-D5.1 malformed files are rejected with the notice; long names truncated; extra keys ignored",
          "[panel][files]") {
  const std::string good = kSpecExample;
  REQUIRE(parseText("a.vtx3", good).ok);
  const std::string rejected[] = {
      replaced(good, "\"vtx3\": 1", "\"vtx3\": 2"),
      replaced(good, "  \"click\": 40,\n", ""),                                       // a missing key
      replaced(good, "[8, 8, 8, 0, 0, 0, 0, 0, 0]", "[8, 8, 8, 0, 0, 0, 0, 0]"),     // 8 drawbars
      replaced(good, "\"perc_vol\": 100", "\"perc_vol\": 100.0"),                     // a float
      replaced(good, "[0, 0, 8, 8, 0", "[0, 0, 9, 8, 0"),                             // a drawbar value 9
  };
  auto inst = firstRun();
  FakeHost host;
  Bridge bridge(*inst, Platform::Web, host);
  bridge.uiConnected();
  pump(*inst, bridge);
  take(host);
  const std::vector<uint8_t> before = blobOf(*inst);
  for (const std::string& f : rejected) {
    CHECK_FALSE(parseText("a.vtx3", f).ok);
    bridge.importFile("bad.vtx3", reinterpret_cast<const uint8_t*>(f.data()), f.size());
    pump(*inst, bridge);
    const std::vector<UiMsg> n = ofType(take(host), "notice");
    REQUIRE(n.size() == 1);
    CHECK(n[0].str("text") == "Not a VTX-3 file: bad.vtx3");
  }
  CHECK(blobOf(*inst) == before);

  // A 20-character name is truncated to 12; an extra key is ignored.
  const files::ParseResult longName = parseText("a.vtx3", replaced(good, "\"GOSPEL\"", "\"ABCDEFGHIJKLMNOPQRST\""));
  REQUIRE(longName.ok);
  CHECK(nameOf(longName.reg) == "ABCDEFGHIJKL");
  const files::ParseResult extra =
      parseText("a.vtx3", replaced(good, "\"vtx3\": 1,", "\"vtx3\": 1, \"comment\": {\"x\": [1, 2.5, null, true]},"));
  REQUIRE(extra.ok);
  CHECK(nameOf(extra.reg) == "GOSPEL");

  // A file of 1 MiB + 1 byte is rejected; exactly 1 MiB (padded with whitespace) is accepted.
  std::string big = good;
  big.insert(big.size() - 2, files::kMaxFileBytes - good.size(), ' ');
  REQUIRE(big.size() == files::kMaxFileBytes);
  CHECK(parseText("a.vtx3", big).ok);
  big.insert(big.size() - 2, 1, ' ');
  CHECK_FALSE(parseText("a.vtx3", big).ok);
  bridge.importFile("huge.vtx3", reinterpret_cast<const uint8_t*>(big.data()), big.size());
  pump(*inst, bridge);
  const std::vector<UiMsg> n = ofType(take(host), "notice");
  REQUIRE(n.size() == 1);
  CHECK(n[0].str("text") == "Not a VTX-3 file: huge.vtx3");
}

TEST_CASE("§4.5 reading rules in detail", "[panel][files]") {
  const std::string good = kSpecExample;
  // Accepted variants.
  CHECK(parseText("a.vtx3", "\xEF\xBB\xBF" + good).ok);                                   // BOM ignored
  CHECK(parseText("A.VtX3", good).ok);                                                     // extension any case
  CHECK(parseText("a.vtx3", replaced(good, "\n", "\r\n")).ok);                              // any JSON whitespace
  CHECK(parseText("a.vtx3", replaced(good, "\"name\"", "\"na\\u006de\"")).ok);              // escaped key
  CHECK(parseText("a.vtx3", replaced(good, "\"perc_4\": 0", "\"perc_4\": -0")).ok);        // -0 is an integer
  const files::ParseResult esc = parseText("a.vtx3", replaced(good, "\"GOSPEL\"", "\"G\\u00e9\\ud83d\\ude00x\\ud800y\""));
  REQUIRE(esc.ok);
  CHECK(nameOf(esc.reg) == "G??x?y");   // é, 😀 and a lone surrogate: one '?' each (§4.3)
  // Rejected.
  const std::string bad[] = {
      good.substr(0, good.size() - 3),                                           // truncated
      good + "x",                                                                // trailing garbage
      "[" + good + "]",                                                          // top level not an object
      replaced(good, "\"vtx3\": 1,", "\"vtx3\": 1, \"vtx3\": 1,"),               // duplicate key
      replaced(good, "\"vtx3\": 1,", "\"vtx3\": 1, \"x\": {\"a\": 1, \"a\": 2},"),   // duplicate in an unknown object
      replaced(good, "\"vtx3\": 1", "\"vtx3\": 1.0"),
      replaced(good, "\"vtx3\": 1", "\"vtx3\": true"),
      replaced(good, "\"vtx3\": 1", "\"vtx3\": \"1\""),
      replaced(good, "\"perc_4\": 0", "\"perc_4\": false"),
      replaced(good, "\"perc_4\": 0", "\"perc_4\": null"),
      replaced(good, "\"perc_vol\": 100", "\"perc_vol\": 1e2"),
      replaced(good, "\"perc_vol\": 100", "\"perc_vol\": 128"),
      replaced(good, "\"perc_vol\": 100", "\"perc_vol\": -1"),
      replaced(good, "\"perc_vol\": 100", "\"perc_vol\": 0100"),
      replaced(good, "\"perc_vol\": 100", "\"perc_vol\": 99999999999999999999999"),
      replaced(good, "\"upper_sel\": 0", "\"upper_sel\": 4"),
      replaced(good, "\"rotary_on\": 0", "\"rotary_on\": 2"),
      replaced(good, "\"GOSPEL\"", "12"),                                        // name not a string
      replaced(good, "\"GOSPEL\"", "\"GOS\xC3\x28PEL\""),                        // invalid UTF-8
      replaced(good, "\"GOSPEL\"", "\"GOS\tPEL\""),                              // raw control character
      replaced(good, "\"GOSPEL\"", "\"GOS\\xPEL\""),                             // bad escape
      replaced(good, "[8, 8, 8, 0, 0, 0, 0, 0, 0]", "[8, 8, 8, 0, 0, 0, 0, 0, 0, 0]"),
      replaced(good, "[8, 8, 8, 0, 0, 0, 0, 0, 0]", "{}"),
      replaced(good, "\"rotary_fast\": 0\n", "\"rotary_fast\": 0,\n"),            // trailing comma
      "",
      "{}",
  };
  int i = 0;
  for (const std::string& f : bad) {
    INFO("case " << i++);
    CHECK_FALSE(parseText("a.vtx3", f).ok);
  }
  // The extension decides the type.
  CHECK_FALSE(parseText("a.vtx3bank", good).ok);
  CHECK_FALSE(parseText("a.json", good).ok);
  CHECK_FALSE(parseText("a.wav", good).ok);
  CHECK_FALSE(parseText("vtx3", good).ok);
  CHECK(files::kindFromName("dir.vtx3/file.wav") == files::FileKind::Unknown);
  CHECK(files::kindFromName("C:\\x\\B.VTX3BANK") == files::FileKind::Bank);

  // Banks: exactly 64 registrations, each complete; a "vtx3" key inside a registration is unknown (ignored).
  NamedRegistration bank[kNumSlots];
  for (int s = 0; s < kNumSlots; ++s) bank[s] = defaultBank()[s];
  const std::string bw = files::writeBank(bank);
  CHECK(parseText("b.vtx3bank", replaced(bw, "      \"name\": \"JAZZ\",", "      \"vtx3\": 7, \"name\": \"JAZZ\",")).ok);
  CHECK_FALSE(parseText("b.vtx3bank", replaced(bw, "  \"vtx3\": 1,", "  \"vtx3\": 0,")).ok);
  CHECK_FALSE(parseText("b.vtx3", bw).ok);
  const std::size_t lastReg = bw.rfind(",\n    {");
  REQUIRE(lastReg != std::string::npos);
  CHECK_FALSE(parseText("b.vtx3bank", bw.substr(0, lastReg) + "\n  ]\n}\n").ok);   // 63 registrations
  CHECK_FALSE(parseText("b.vtx3bank", replaced(bw, "      \"name\": \"JAZZ\",\n", "")).ok);
  // Deep nesting inside an unknown key beyond the reader's limit is malformed; moderate nesting is fine.
  CHECK(parseText("a.vtx3", replaced(good, "\"vtx3\": 1,", "\"vtx3\": 1, \"x\": [[[[[[[[1]]]]]]]],")).ok);
  CHECK_FALSE(parseText("a.vtx3", replaced(good, "\"vtx3\": 1,",
                                           "\"vtx3\": 1, \"x\": " + std::string(100, '[') + std::string(100, ']') + ",")).ok);
}

TEST_CASE("AC-D5.2 registration export names", "[panel][files]") {
  CHECK(exportName("GOSPEL 1") == "GOSPEL 1.vtx3");
  CHECK(exportName("") == "registration.vtx3");
  CHECK(exportName("___") == "registration.vtx3");
  CHECK(exportName("con") == "con_.vtx3");
  CHECK(exportName("PRN") == "PRN_.vtx3");
  CHECK(exportName("aux") == "aux_.vtx3");
  CHECK(exportName("Nul") == "Nul_.vtx3");
  CHECK(exportName("COM1") == "COM1_.vtx3");
  CHECK(exportName("lpt9") == "lpt9_.vtx3");
  CHECK(exportName("COM0") == "COM0.vtx3");
  CHECK(exportName("CONSOLE") == "CONSOLE.vtx3");
  CHECK(exportName("a.b/c:d") == "a_b_c_d.vtx3");
  CHECK(exportName("..") == "registration.vtx3");
  CHECK(exportName("-_ x") == "-_ x.vtx3");
  CHECK(std::string(files::kBankExportName) == "VTX-3 bank.vtx3bank");
}

TEST_CASE("§5.4 import notices through the bridge: unreadable, wrong extension, file_read_error, long names",
          "[panel][files][bridge]") {
  auto inst = firstRun();
  FakeHost host;
  Bridge bridge(*inst, Platform::Web, host);
  bridge.handleUiMessage(R"({"t":"hello","v":1})");
  pump(*inst, bridge);
  take(host);
  auto notice = [&]() {
    pump(*inst, bridge);
    const std::vector<UiMsg> n = ofType(take(host), "notice");
    return n.empty() ? std::string("<none>") : n.back().str("text");
  };
  bridge.handleUiMessage(R"({"t":"import","name":"song.wav","data":"UklGRg=="})");
  CHECK(notice() == "Not a VTX-3 file: song.wav");
  bridge.handleUiMessage(R"({"t":"import","name":"x.vtx3","data":"not base64!"})");
  CHECK(notice() == "Could not read x.vtx3");
  bridge.handleUiMessage(R"({"t":"file_read_error","name":"locked.vtx3bank"})");
  CHECK(notice() == "Could not read locked.vtx3bank");
  bridge.fileReadError("/Volumes/disk/gone.vtx3");
  CHECK(notice() == "Could not read gone.vtx3");
  const std::string longName = "a registration with a really long file name.vtx3";   // 48 characters
  bridge.handleUiMessage(R"({"t":"file_read_error","name":")" + longName + "\"}");
  const std::string shortened = notice();
  CHECK(shortened == "Could not read " + text::shortenFileName(longName));
  CHECK(text::characterCount(text::shortenFileName(longName)) == 40);
  CHECK(shortened.find("\xE2\x80\xA6") != std::string::npos);

  // A web import of a real file: base64 of the canonical text.
  const std::string reg = files::writeRegistration(named("WEB", {{Param::U2, 3}}));
  static const char kB64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string b64;
  for (std::size_t i = 0; i < reg.size(); i += 3) {
    uint32_t v = static_cast<uint8_t>(reg[i]) << 16;
    if (i + 1 < reg.size()) v |= static_cast<uint8_t>(reg[i + 1]) << 8;
    if (i + 2 < reg.size()) v |= static_cast<uint8_t>(reg[i + 2]);
    b64 += kB64[(v >> 18) & 63];
    b64 += kB64[(v >> 12) & 63];
    b64 += i + 1 < reg.size() ? kB64[(v >> 6) & 63] : '=';
    b64 += i + 2 < reg.size() ? kB64[v & 63] : '=';
  }
  bridge.handleUiMessage(R"({"t":"import","name":"WEB.vtx3","data":")" + b64 + "\"}");
  CHECK(notice() == "Loaded WEB.vtx3");
  const CoreState s = stateOf(*inst);
  CHECK(nameOf(s.panel) == "WEB");
  CHECK(s.get(Param::U2) == 3);
  CHECK(s.edited == 1);
  CHECK(s.currentSlot == 1);
}

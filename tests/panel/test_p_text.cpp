// Core-side text: R-P3 display strings (AC-P3.1), host strings, typed entry (R-U1, §5.5), name
// normalisation (§4.3), notice texts and file-name shortening (§5.4).
#include <catch2/catch_test_macros.hpp>

#include <string>

#include "test_p_common.h"
#include "vtx3/text.h"

using namespace vtx3;
using namespace vtx3ptest;

namespace {

std::string norm(const std::string& raw) {
  char out[kNameMaxChars];
  const int n = text::normaliseName(raw.data(), raw.size(), out);
  return std::string(out, static_cast<std::size_t>(n));
}

int typed(Param p, const char* s) {
  int v = -1;
  return text::parseTyped(p, s, v) ? v : -1000;
}

struct Expect {
  Param p;
  int v;
  const char* s;
};

}  // namespace

TEST_CASE("AC-P3.1 every knob at 0, 64, 127: R-P3 tooltip and identical host string", "[panel][text]") {
  const Expect knobs[] = {
      {Param::Volume, 0, "Volume 0.0 = -inf dB"},
      {Param::Volume, 64, "Volume 5.0 = -6.0 dB"},
      {Param::Volume, 127, "Volume 10.0 = 0.0 dB"},
      {Param::KC, 0, "Key click 0.0 = -inf dB"},
      {Param::KC, 64, "Key click 5.0 = -6.0 dB"},
      {Param::KC, 127, "Key click 10.0 = 0.0 dB"},
      {Param::PV, 0, "Percussion volume 0.0 = -inf dB"},
      {Param::PV, 64, "Percussion volume 5.0 = -6.0 dB"},
      {Param::PV, 127, "Percussion volume 10.0 = 0.0 dB"},
      {Param::OD, 0, "Overdrive 0.0 = 1000 kOhm"},
      {Param::OD, 64, "Overdrive 5.0 = 496 kOhm"},
      {Param::OD, 127, "Overdrive 10.0 = 0 kOhm"},
      {Param::BA, 0, "Bass 0.0 = -12.0 dB"},
      {Param::BA, 64, "Bass 5.0 = 0.0 dB"},
      {Param::BA, 127, "Bass 10.0 = +12.0 dB"},
      {Param::TR, 0, "Treble 0.0 = -12.0 dB"},
      {Param::TR, 64, "Treble 5.0 = 0.0 dB"},
      {Param::TR, 127, "Treble 10.0 = +12.0 dB"},
      {Param::PD, 0, "Percussion decay 0.0 = 103 ms"},
      {Param::PD, 64, "Percussion decay 5.0 = 1.12 s"},
      {Param::PD, 127, "Percussion decay 10.0 = 11.10 s"},
      {Param::Tune, 0, "Tune -50.0 = -50.0 cents"},
      {Param::Tune, 64, "Tune 0.0 = 0.0 cents"},
      {Param::Tune, 127, "Tune +49.2 = +49.2 cents"},
  };
  for (const Expect& e : knobs) {
    INFO(paramInfo(e.p).key << " " << e.v);
    CHECK(text::tooltip(e.p, e.v, 30) == e.s);
    CHECK(text::hostValue(e.p, e.v, 30) == e.s);
  }
  // The R-P3 examples.
  CHECK(text::tooltip(Param::Volume, 100, 30) == "Volume 7.9 = -2.1 dB");
  CHECK(text::tooltip(Param::Tune, 77, 30) == "Tune +10.2 = +10.2 cents");
  CHECK(text::tooltip(Param::Tune, 72, 30) == "Tune +6.3 = +6.3 cents");    // +6.25 rounds away from zero
  CHECK(text::tooltip(Param::Tune, 56, 30) == "Tune -6.3 = -6.3 cents");
  CHECK(text::tooltip(Param::PD, 60, 30) == "Percussion decay 4.7 = 971 ms");
  CHECK(text::tooltip(Param::PD, 61, 30) == "Percussion decay 4.8 = 1.01 s");
}

TEST_CASE("AC-P3.1 every drawbar at 0, 4, 8: R-P3 tooltip and identical host string", "[panel][text]") {
  for (int i = 0; i < 9; ++i) {
    for (Param p : {upperDrawbar(i), lowerDrawbar(i)}) {
      const std::string legend = paramInfo(p).name;
      INFO(legend);
      CHECK(text::tooltip(p, 0, 30) == legend + " 0 = off");
      CHECK(text::tooltip(p, 4, 30) == legend + " 4 = -12.0 dB");
      CHECK(text::tooltip(p, 8, 30) == legend + " 8 = 0.0 dB");
      for (int v : {0, 4, 8}) CHECK(text::hostValue(p, v, 30) == text::tooltip(p, v, 30));
      CHECK(text::shownValue(p, 4) == "4");
    }
  }
  CHECK(text::tooltip(Param::U3, 4, 30) == "Upper 8' 4 = -12.0 dB");
  // Drawbar dB follow the current drawbar-law trim (R-E7, R-P3).
  CHECK(text::tooltip(Param::U3, 4, 20) == "Upper 8' 4 = -8.0 dB");
  CHECK(text::tooltip(Param::U3, 1, 20) == "Upper 8' 1 = -14.0 dB");
  CHECK(text::tooltip(Param::L2, 7, 25) == "Lower 5 1/3' 7 = -2.5 dB");
  CHECK(text::tooltip(Param::U9, 1, 40) == "Upper 1' 1 = -28.0 dB");
}

TEST_CASE("AC-P3.1 identical strings through the bridge's param messages", "[panel][text][bridge]") {
  auto inst = firstRun();
  FakeHost host;
  Bridge bridge(*inst, Platform::Web, host);
  bridge.handleUiMessage(R"({"t":"hello","v":1})");
  pump(*inst, bridge);
  const std::vector<UiMsg> snap = ofType(take(host), "snapshot");
  REQUIRE(snap.size() == 1);
  const UiMsg params = snap[0].sub("params");
  for (int i = 0; i < kNumHostParams; ++i) {
    const Param p = paramAt(i);
    if (p == Param::P4 || p == Param::P3 || p == Param::RO || p == Param::RF || p == Param::US || p == Param::LS)
      continue;   // buttons: "<legend>: <state>"; host strings OFF/ON and choice names
    const UiMsg m = params.sub(paramInfo(p).key);
    INFO(paramInfo(p).key);
    CHECK(m.str("display") == text::hostValue(p, static_cast<int>(m.num("value")), 30));
  }
  // Knobs and drawbars at 0, 64/4, 127/8 through "set" messages.
  for (int i = 0; i < kNumHostParams; ++i) {
    const Param p = paramAt(i);
    const ParamInfo& info = paramInfo(p);
    if (info.max != 8 && info.max != 127) continue;
    for (int v : {0, info.max == 8 ? 4 : 64, static_cast<int>(info.max)}) {
      bridge.handleUiMessage(std::string(R"({"t":"set","field":")") + info.key + R"(","value":)" +
                             std::to_string(v) + "}");
      pump(*inst, bridge);
      std::string last;
      for (const UiMsg& m : ofType(take(host), "param"))
        if (m.str("field") == info.key) last = m.str("display");
      const int now = stateOf(*inst).get(p);
      INFO(info.key << " " << v);
      CHECK(now == v);
      CHECK(text::tooltip(p, v, 30) == text::hostValue(p, v, 30));
      if (!last.empty()) CHECK(last == text::hostValue(p, v, 30));
    }
  }
}

TEST_CASE("R-P3 button strings, host Bool and Choice strings", "[panel][text]") {
  CHECK(text::tooltip(Param::RO, 0, 30) == "ROTARY ON: off");
  CHECK(text::tooltip(Param::RO, 1, 30) == "ROTARY ON: on");
  CHECK(text::tooltip(Param::RF, 0, 30) == "SLOW/FAST: SLOW");
  CHECK(text::tooltip(Param::RF, 1, 30) == "SLOW/FAST: FAST");
  CHECK(text::tooltip(Param::P4, 1, 30) == "4': on");
  CHECK(text::tooltip(Param::P3, 0, 30) == "2 2/3': off");
  CHECK(text::selectorButtonTooltip(Param::US, 2, 2) == "II: selected");
  CHECK(text::selectorButtonTooltip(Param::US, 0, 2) == "DRAWBAR: off");
  CHECK(text::selectorButtonTooltip(Param::LS, 3, 3) == "III: selected");
  CHECK(text::hostValue(Param::P4, 0, 30) == "OFF");
  CHECK(text::hostValue(Param::RO, 1, 30) == "ON");
  CHECK(text::hostValue(Param::US, 0, 30) == "DRAWBAR");
  CHECK(text::hostValue(Param::LS, 3, 30) == "III");
  CHECK(text::hostValue(Param::RF, 0, 30) == "SLOW");
  CHECK(text::hostValue(Param::RF, 1, 30) == "FAST");
}

TEST_CASE("§4.4 trim and setting displays", "[panel][text]") {
  CHECK(text::trimDisplay(Param::TrimSlowLow, 70) == "0.70 Hz");
  CHECK(text::trimDisplay(Param::TrimSlowHigh, 83) == "0.83 Hz");
  CHECK(text::trimDisplay(Param::TrimSlowHigh, 200) == "2.00 Hz");
  CHECK(text::trimDisplay(Param::TrimDepthLow, 100) == "100 %");
  CHECK(text::trimDisplay(Param::TrimAmDepth, 35) == "35 %");
  CHECK(text::trimDisplay(Param::TrimDrawbarLaw, 30) == "3.0 dB/step");
  CHECK(text::shownValue(Param::TrimSlowLow, 70) == "0.70");
  CHECK(text::shownValue(Param::TrimDrawbarLaw, 25) == "2.5");
  CHECK(text::shownValue(Param::Volume, 100) == "7.9");
  CHECK(text::shownValue(Param::Tune, 77) == "+10.2");
  CHECK(text::shownValue(Param::Tune, 64) == "0.0");
  CHECK(text::shownValue(Param::RO, 1).empty());
  CHECK(text::settingDisplay(Param::Mode, 1) == "Dual");
  CHECK(text::settingDisplay(Param::RotaryOutput, 0) == "Mono");
  CHECK(text::settingDisplay(Param::TopFilters, 0) == "Original");
  CHECK(text::settingDisplay(Param::TopFilters, 1) == "Gentle");
  CHECK(text::settingDisplay(Param::KeyboardPlay, 1) == "on");
  CHECK(text::settingDisplay(Param::Zoom, 0) == "Fit");
  CHECK(text::settingDisplay(Param::Zoom, 120) == "120 %");
  CHECK(text::settingDisplay(Param::UpperChannel, 0) == "ALL");
  CHECK(text::settingDisplay(Param::UpperChannel, 3) == "3");
  CHECK(text::settingDisplay(Param::LowerChannel, 16) == "16");
  CHECK(text::settingDisplay(Param::Expression, 127).empty());
}

TEST_CASE("R-U1 typed entry: knobs, TUNE, drawbars; §5.5 trims; host text", "[panel][text]") {
  CHECK(typed(Param::KC, "12") == 127);     // AC-U1.1: clamps
  CHECK(typed(Param::KC, "abc") == -1000);  // non-number reverts
  CHECK(typed(Param::KC, "5.0") == 64);     // round(63.5) = 64, exact on the decimal
  CHECK(typed(Param::Volume, "7.9") == 100);
  CHECK(typed(Param::Volume, " 10 ") == 127);
  CHECK(typed(Param::Volume, "-1") == 0);
  CHECK(typed(Param::OD, ".5") == 6);       // round(6.35)
  CHECK(typed(Param::BA, "+10.") == 127);
  CHECK(typed(Param::Tune, "10") == 77);    // AC-U1.1: +10.2 cents
  CHECK(typed(Param::Tune, "-50") == 0);
  CHECK(typed(Param::Tune, "49.2") == 127);
  CHECK(typed(Param::Tune, "0") == 64);
  CHECK(typed(Param::Tune, "-6.25") == 56);   // round(-8) + 64
  CHECK(typed(Param::Tune, "1000000000") == 127);
  CHECK(typed(Param::U3, "5") == 5);
  CHECK(typed(Param::U3, "9") == 8);
  CHECK(typed(Param::L1, "-2") == 0);
  CHECK(typed(Param::TrimSlowHigh, "1.50") == 150);   // AC-F8.1
  CHECK(typed(Param::TrimSlowHigh, "9") == 200);
  CHECK(typed(Param::TrimSlowHigh, "abc") == -1000);
  CHECK(typed(Param::TrimSlowLow, "0.835") == 84);
  CHECK(typed(Param::TrimSlowLow, "0") == 20);
  CHECK(typed(Param::TrimDrawbarLaw, "2.55") == 26);
  CHECK(typed(Param::TrimDepthLow, "150.4") == 150);
  CHECK(typed(Param::TrimAmDepth, "250") == 100);
  CHECK(typed(Param::P4, "on") == 1);
  CHECK(typed(Param::RO, "OFF") == 0);
  CHECK(typed(Param::US, "iii") == 3);
  CHECK(typed(Param::LS, "2") == 2);
  CHECK(typed(Param::RF, "Fast") == 1);
  for (const char* bad : {"", " ", ".", "-", "1e3", "1,5", "0x10", "5 dB", "++1", "1.2.3"})
    CHECK(typed(Param::Volume, bad) == -1000);
  CHECK(typed(Param::Mode, "1") == -1000);   // settings have no typed entry
}

TEST_CASE("§4.3 name normalisation", "[panel][text]") {
  CHECK(norm("GOSPEL") == "GOSPEL");
  CHECK(norm("\xC3\xA9\xF0\x9F\x98\x80" "abcdefghijklm") == "??abcdefghij");   // AC-F5.1: é😀abcdefghijklm
  CHECK(norm("  ab  ") == "  ab");
  CHECK(norm("abcdefghijk  x") == "abcdefghijk");   // truncated first, then trailing spaces removed
  CHECK(norm("") == "");
  CHECK(norm("    ") == "");
  CHECK(norm("\xC3\x28") == "?(");                  // invalid sequence: each byte one character
  CHECK(norm("\xE2\x82" "A") == "??A");
  CHECK(norm("\xC0\x80") == "??");                  // overlong
  CHECK(norm("\xED\xA0\x80") == "???");             // UTF-8-encoded surrogate
  CHECK(norm("\xF4\x90\x80\x80") == "????");        // above U+10FFFF
  CHECK(norm(std::string("a\0b", 3)) == "a?b");
  CHECK(norm("tab\there") == "tab?here");
  CHECK(norm("\xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D") == "????");   // RTL text
  CHECK(norm("~\x7F") == "~?");
  // The first 48 bytes always determine the result.
  std::string longer(60, '\xF0');
  CHECK(norm(longer.substr(0, 48)) == norm(longer));
}

TEST_CASE("§5.3/§5.4 notice texts and the 40-character file-name rule", "[panel][text]") {
  CHECK(text::noticeText(NoticeKind::StoredTo, 3) == "Stored to 3");
  CHECK(text::noticeText(NoticeKind::StateReset, 0) == "State was reset.");
  CHECK(text::notVtx3File("song.wav") == "Not a VTX-3 file: song.wav");
  CHECK(text::couldNotRead("/tmp/dir/x.vtx3") == "Could not read x.vtx3");
  CHECK(text::loadedFile("C:\\Users\\me\\GOSPEL.vtx3") == "Loaded GOSPEL.vtx3");
  CHECK(text::bankLoadedFrom("VTX-3 bank.vtx3bank") == "Bank loaded from VTX-3 bank.vtx3bank");
  CHECK(text::couldNotWrite("/a/b.vtx3") == "Could not write /a/b.vtx3");
  CHECK(text::couldNotSaveState("Permission denied") == "Could not save state: Permission denied");
  const std::string forty(40, 'a');
  CHECK(text::shortenFileName(forty) == forty);
  const std::string name41 = "abcdefghijklmnopqrstuvwxyz0123456789ABCDE";   // 41 characters
  REQUIRE(name41.size() == 41);
  const std::string s = text::shortenFileName(name41);
  CHECK(s == "abcdefghijklmnopqrst\xE2\x80\xA6" "wxyz0123456789ABCDE");
  CHECK(text::characterCount(s) == 40);
  CHECK(s.substr(0, 20) == name41.substr(0, 20));
  CHECK(s.substr(s.size() - 19) == name41.substr(41 - 19));
  // Characters, not bytes: 41 two-byte characters shorten to 40 characters.
  std::string wide;
  for (int i = 0; i < 41; ++i) wide += "\xC3\xA9";
  const std::string w = text::shortenFileName(wide);
  CHECK(text::characterCount(w) == 40);
  CHECK(w.size() == 39 * 2 + 3);
  CHECK(text::loadedFile(std::string("/x/") + name41) == "Loaded " + s);
}

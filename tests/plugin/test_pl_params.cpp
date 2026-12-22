// AC-PL2: the processor's 32 host parameters (§4.6 IDs, order, types, names, value strings, host text
// entry) and its 64 host programs named after the slots; a rename updates the program name.
#include <catch2/catch_test_macros.hpp>

#include "plugin_support.h"
#include "vtx3/state_codec.h"
#include "vtx3/text.h"

using vtx3::Param;
using vtx3plug::HostKind;
using vtx3plug::Processor;
using namespace vtx3plugtest;

namespace {

// SPEC §4.6, in host order.
const char* const kIds[] = {"u_16",  "u_513", "u_8",   "u_4",       "u_223",      "u_2",    "u_135",     "u_113",
                            "u_1",   "u_sel", "l_16",  "l_513",     "l_8",        "l_4",    "l_223",     "l_2",
                            "l_135", "l_113", "l_1",   "l_sel",     "perc_4",     "perc_223", "perc_vol", "perc_decay",
                            "click", "overdrive", "bass", "treble", "rot_on",     "rot_fast", "g_volume", "g_tune"};
const char* const kNames[] = {
    "Upper 16'", "Upper 5 1/3'", "Upper 8'", "Upper 4'", "Upper 2 2/3'", "Upper 2'", "Upper 1 3/5'", "Upper 1 1/3'",
    "Upper 1'", "Upper selector", "Lower 16'", "Lower 5 1/3'", "Lower 8'", "Lower 4'", "Lower 2 2/3'", "Lower 2'",
    "Lower 1 3/5'", "Lower 1 1/3'", "Lower 1'", "Lower selector", "Percussion 4'", "Percussion 2 2/3'",
    "Percussion volume", "Percussion decay", "Key click", "Overdrive", "Bass", "Treble", "Rotary on", "Rotary speed",
    "Volume", "Tune"};

juce::String core(const std::string& s) { return juce::String::fromUTF8(s.c_str()); }

}  // namespace

TEST_CASE("AC-PL2 32 host parameters with the SPEC 4.6 IDs, order, types and names", "[plugin]") {
  Processor p(Processor::Kind::Plugin);
  const auto& params = p.getParameters();
  REQUIRE(params.size() == 32);
  for (int i = 0; i < 32; ++i) {
    auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(params[i]);
    REQUIRE(ranged != nullptr);
    INFO("parameter " << i);
    CHECK(ranged->getParameterID() == kIds[i]);
    CHECK(ranged->getName(100) == kNames[i]);
    CHECK(ranged->getParameterIndex() == i);
    const Param prm = vtx3::paramAt(i);
    switch (vtx3plug::hostKind(prm)) {
      case HostKind::Int: {
        auto* ip = dynamic_cast<juce::AudioParameterInt*>(ranged);
        REQUIRE(ip != nullptr);
        CHECK(ip->getRange().getStart() == 0);
        CHECK(ip->getRange().getEnd() == (i < 20 && prm != Param::US && prm != Param::LS ? 8 : 127));
        break;
      }
      case HostKind::Bool:
        CHECK(dynamic_cast<juce::AudioParameterBool*>(ranged) != nullptr);
        break;
      case HostKind::Choice: {
        auto* cp = dynamic_cast<juce::AudioParameterChoice*>(ranged);
        REQUIRE(cp != nullptr);
        if (prm == Param::RF) CHECK(cp->choices == juce::StringArray{"SLOW", "FAST"});
        else CHECK(cp->choices == juce::StringArray{"DRAWBAR", "I", "II", "III"});
        break;
      }
    }
  }
  // The §4.6 types, by group.
  for (int i : {20, 21, 28}) CHECK(vtx3plug::hostKind(vtx3::paramAt(i)) == HostKind::Bool);
  for (int i : {9, 19, 29}) CHECK(vtx3plug::hostKind(vtx3::paramAt(i)) == HostKind::Choice);
}

TEST_CASE("AC-PL2 host value strings follow R-P3 through the core's text functions", "[plugin]") {
  Processor p(Processor::Kind::Plugin);
  auto& hp = p.hostParams();
  const int law = 30;  // default drawbar law (3.0 dB per step)
  for (int i = 0; i < 32; ++i) {
    const Param prm = vtx3::paramAt(i);
    const vtx3::ParamInfo& info = vtx3::paramInfo(prm);
    for (int v : {static_cast<int>(info.min), (info.min + info.max) / 2, static_cast<int>(info.max)}) {
      INFO(kIds[i] << " = " << v);
      const juce::String expected = core(vtx3::text::hostValue(prm, v, law));
      CHECK(expected.isNotEmpty());
      CHECK(hp.at(i).getText(hp.toNormalised(i, v), 1024) == expected);
    }
  }
  // SPEC examples (R-P3, §4.6).
  CHECK(hp.at(2).getText(hp.toNormalised(2, 4), 1024) == "Upper 8' 4 = -12.0 dB");
  CHECK(hp.at(2).getText(hp.toNormalised(2, 0), 1024) == "Upper 8' 0 = off");
  CHECK(hp.at(30).getText(hp.toNormalised(30, 100), 1024) == "Volume 7.9 = -2.1 dB");
  CHECK(hp.at(31).getText(hp.toNormalised(31, 77), 1024) == "Tune +10.2 = +10.2 cents");
  CHECK(hp.at(20).getText(1.0f, 1024) == "ON");
  CHECK(hp.at(20).getText(0.0f, 1024) == "OFF");
  CHECK(hp.at(9).getText(hp.toNormalised(9, 2), 1024) == "II");
  CHECK(hp.at(29).getText(hp.toNormalised(29, 1), 1024) == "FAST");
  // The current value's string is the same function.
  CHECK(hp.at(30).getCurrentValueAsText() == core(vtx3::text::hostValue(Param::Volume, 100, law)));
}

TEST_CASE("AC-PL2 host text entry accepts the panel's typed entry and reverts non-numbers", "[plugin]") {
  Processor p(Processor::Kind::Plugin);
  auto& hp = p.hostParams();
  const auto valueFor = [&](int i, const char* t) { return hp.toInt(i, hp.at(i).getValueForText(t)); };
  CHECK(valueFor(2, "5") == 5);           // drawbar typed 0..8
  CHECK(valueFor(2, "9") == 8);           // clamped
  CHECK(valueFor(2, "abc") == 8);         // non-number: the current value (INIT u_8 = 8)
  CHECK(valueFor(30, "7.9") == 100);      // knob: round(v x 12.7)
  CHECK(valueFor(31, "+10.2") == 77);     // tune: round(cents x 64/50) + 64
  CHECK(valueFor(2, "Upper 8' 4 = -12.0 dB") == 4);  // a value string the host displayed
  CHECK(valueFor(20, "on") == 1);
  CHECK(valueFor(20, "OFF") == 0);
  CHECK(valueFor(9, "III") == 3);
  CHECK(valueFor(29, "fast") == 1);
}

TEST_CASE("AC-PL2 64 host programs named after the slots; a rename updates the program name", "[plugin]") {
  Processor p(Processor::Kind::Plugin);
  CountingHost host(p);
  REQUIRE(p.getNumPrograms() == 64);
  auto first = std::make_unique<vtx3::CoreState>();
  vtx3::firstRunState(*first, false);
  for (int i = 0; i < 64; ++i) {
    const auto& r = first->bank[i];
    CHECK(p.getProgramName(i) == juce::String::fromUTF8(r.name, r.nameLen));
  }
  // §15.3 default bank.
  CHECK(p.getProgramName(0) == "INIT");
  CHECK(p.getProgramName(1) == "JAZZ");
  CHECK(p.getProgramName(8) == "REGGAE");
  CHECK(p.getProgramName(63) == "INIT");
  CHECK(p.getCurrentProgram() == 0);

  // A rename from the registration manager (the UI's bridge message).
  pumpIdle(p);
  host.reset();
  p.handleUiMessage(R"({"t":"rename","slot":9,"text":"MY  SOUND  "})");
  pumpIdle(p);
  CHECK(p.getProgramName(8) == "MY  SOUND");  // normalised by the core (trailing spaces removed)
  CHECK(host.programChanges >= 1);
}

TEST_CASE("AC-PL2 selecting a host program selects the slot; the current program follows the slot", "[plugin]") {
  Processor p(Processor::Kind::Plugin);
  CountingHost host(p);
  p.setCurrentProgram(5);
  CHECK(p.getCurrentProgram() == 5);
  pumpIdle(p);
  CHECK(p.getCurrentProgram() == 5);
  // A slot selected elsewhere (◀ / ▶) moves the host's current program.
  p.handleUiMessage(R"({"t":"next_slot"})");
  pumpIdle(p);
  CHECK(p.getCurrentProgram() == 6);
  CHECK(host.programChanges >= 1);
}

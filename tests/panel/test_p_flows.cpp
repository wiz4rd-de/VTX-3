// Panel flows in the core: EDITED rules (AC-P2.1), the INIT free slot (AC-P4.1), slot selection (AC-F3.1),
// storing (AC-F4.1), mode change (AC-F6.1), service trims (AC-F8.1), external changes (AC-S2.1), rename,
// row copy, file and bank loads (F-5).
#include <catch2/catch_test_macros.hpp>

#include <cstring>

#include "test_p_common.h"
#include "vtx3/test_access.h"
#include "vtx3/text.h"

using namespace vtx3;
using namespace vtx3ptest;
using vtx3test::controlChange;
using vtx3test::noteOn;

namespace {

int edited(const Instrument& inst) { return stateOf(inst).edited; }

Command select(int slot, Source s = Source::Panel) { return Command::simple(CommandType::SelectSlot, slot, 0, s); }

Command rename(int slot, const char* raw) { return Command::rename(slot, raw, std::strlen(raw)); }

}  // namespace

TEST_CASE("AC-P2.1 EDITED from every edit source; unchanged host write, TUNE, VOLUME and rename stay CLEAN",
          "[panel][flows]") {
  auto inst = firstRun();
  REQUIRE(edited(*inst) == 0);
  // Tested first: a host write of an unchanged value is not a change.
  std::vector<Event> ev = applyRender(*inst, {Command::setParam(Param::U1, 8, Source::Host)});
  CHECK(edited(*inst) == 0);
  CHECK(countType(ev, EventType::ParamChanged) == 0);
  CHECK(countType(ev, EventType::EditedChanged) == 0);

  auto expectEditedThenClean = [&](const char* what) {
    INFO(what);
    CHECK(edited(*inst) == 1);
    applyRender(*inst, {select(1)});
    CHECK(edited(*inst) == 0);
  };
  applyRender(*inst, {Command::setParam(Param::U4, 5, Source::Panel)});
  expectEditedThenClean("panel");
  applyRender(*inst, {Command::setParam(Param::U4, 5, Source::Host)});
  expectEditedThenClean("host automation");
  controlChange(*inst, 19, 127);
  renderFrames(*inst);
  expectEditedThenClean("MIDI CC");
  controlChange(*inst, 64, 0);
  controlChange(*inst, 64, 127);
  renderFrames(*inst);
  expectEditedThenClean("MIDI CC64 footswitch");
  applyRender(*inst, {Command::simple(CommandType::KeyboardFootswitch, 0, 0, Source::Keyboard)});
  expectEditedThenClean("computer-keyboard footswitch");
  applyRender(*inst, {loadRegistrationCmd(initRegistration())});   // identical content: a load still EDITs
  expectEditedThenClean(".vtx3 load");

  ev = applyRender(*inst, {Command::setParam(Param::Tune, 70), Command::setParam(Param::Volume, 30),
                           Command::setParam(Param::Tune, 70, Source::Host)});
  CHECK(edited(*inst) == 0);
  CHECK(countParam(ev, Param::Tune) == 1);
  CHECK(countParam(ev, Param::Volume) == 1);
  controlChange(*inst, 7, 90);
  renderFrames(*inst);
  CHECK(edited(*inst) == 0);

  ev = applyRender(*inst, {rename(1, "NEW NAME")});
  CHECK(edited(*inst) == 0);
  CHECK(nameOf(stateOf(*inst).panel) == "NEW NAME");
  CHECK(nameOf(stateOf(*inst).bank[0]) == "NEW NAME");
  CHECK(countType(ev, EventType::EditedChanged) == 0);
  CHECK(countType(ev, EventType::PanelName) == 1);
  CHECK(countType(ev, EventType::SlotName) == 1);
}

TEST_CASE("AC-P4.1 a free slot of the default bank equals R-P4", "[panel][flows]") {
  const uint8_t init[kNumRegistrationFields] = {8, 8, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 8, 0,
                                                0, 0, 0, 0, 0, 0, 0, 100, 40, 40, 0, 64, 64, 0, 0};
  auto inst = firstRun();
  for (int slot : {1, 10, 33, 64}) {
    applyIdle(*inst, {select(slot)});
    const CoreState s = stateOf(*inst);
    INFO("slot " << slot);
    CHECK(std::memcmp(s.panel.reg.field, init, sizeof init) == 0);
    CHECK(nameOf(s.panel) == "INIT");
  }
  for (int slot = 10; slot <= 64; ++slot) {
    CHECK(std::memcmp(defaultBank()[slot - 1].reg.field, init, sizeof init) == 0);
    CHECK(nameOf(defaultBank()[slot - 1]) == "INIT");
  }
}

TEST_CASE("AC-F3.1 next/previous slot: loads with name, CLEAN, chord keeps sounding, no percussion trigger",
          "[panel][flows]") {
  auto inst = firstRun();
  test::TestAccess ta(*inst);
  applyRender(*inst, {select(3), Command::setParam(Param::P4, 1), Command::setParam(Param::U6, 5)});
  REQUIRE(stateOf(*inst).currentSlot == 3);
  REQUIRE(edited(*inst) == 1);
  for (int note : {60, 64, 67}) noteOn(*inst, note);
  renderFrames(*inst, 8);
  const int64_t triggers = ta.anyKeyTriggers();
  REQUIRE(triggers == 1);

  std::vector<Event> ev = applyRender(*inst, {Command::simple(CommandType::SelectNextSlot)});
  CoreState s = stateOf(*inst);
  CHECK(s.currentSlot == 4);
  CHECK(nameOf(s.panel) == nameOf(s.bank[3]));
  CHECK(nameOf(s.panel) == "ROCK");
  CHECK(sameRegistration(s.panel, s.bank[3]));
  CHECK(s.edited == 0);
  for (int note : {60, 64, 67}) CHECK(ta.keyLatched(0, note - 35));
  CHECK(ta.anyKeyTriggers() == triggers);
  for (const Event& e : ev)
    if (e.type == EventType::ParamChanged) CHECK(e.source == Source::Slot);
  CHECK(countType(ev, EventType::CurrentSlot) == 1);

  applyRender(*inst, {select(1), Command::simple(CommandType::SelectPrevSlot)});
  s = stateOf(*inst);
  CHECK(s.currentSlot == 64);
  CHECK(ta.anyKeyTriggers() == triggers);
  applyRender(*inst, {Command::simple(CommandType::SelectNextSlot)});
  CHECK(stateOf(*inst).currentSlot == 1);   // wraps 64 -> 1

  // §4.6: a host program selection of the current slot does nothing; a panel selection reloads it.
  applyRender(*inst, {Command::setParam(Param::U9, 4)});
  REQUIRE(edited(*inst) == 1);
  ev = applyRender(*inst, {select(1, Source::Host)});
  CHECK(edited(*inst) == 1);
  CHECK(countType(ev, EventType::ParamChanged) == 0);
  applyRender(*inst, {select(1, Source::Panel)});
  CHECK(edited(*inst) == 0);
  CHECK(stateOf(*inst).get(Param::U9) == 0);
  applyRender(*inst, {select(2, Source::Host)});
  CHECK(stateOf(*inst).currentSlot == 2);
}

TEST_CASE("AC-F4.1 STORE writes the current slot; Store here writes the row and makes it current",
          "[panel][flows]") {
  auto inst = firstRun();
  applyIdle(*inst, {select(3), Command::setParam(Param::U5, 6), Command::setParam(Param::OD, 99)});
  REQUIRE(edited(*inst) == 1);
  std::vector<Event> ev = applyIdle(*inst, {rename(3, "MY GOSPEL"), Command::simple(CommandType::Store)});
  CoreState s = stateOf(*inst);
  CHECK(s.bank[2].reg.field[index(Param::U5)] == 6);
  CHECK(s.bank[2].reg.field[index(Param::OD)] == 99);
  CHECK(sameRegistration(s.bank[2], s.panel));
  CHECK(nameOf(s.bank[2]) == "MY GOSPEL");
  CHECK(s.edited == 0);
  CHECK(s.currentSlot == 3);
  const Event* notice = nullptr;
  for (const Event& e : ev)
    if (e.type == EventType::Notice) notice = &e;
  REQUIRE(notice != nullptr);
  CHECK(text::noticeText(static_cast<NoticeKind>(notice->value), notice->value2) == "Stored to 3");

  applyIdle(*inst, {Command::setParam(Param::U5, 2)});
  ev = applyIdle(*inst, {Command::simple(CommandType::StoreHere, 9)});
  s = stateOf(*inst);
  CHECK(s.currentSlot == 9);
  CHECK(sameRegistration(s.bank[8], s.panel));
  CHECK(s.bank[8].reg.field[index(Param::U5)] == 2);
  CHECK(nameOf(s.bank[8]) == "MY GOSPEL");
  CHECK(s.bank[2].reg.field[index(Param::U5)] == 6);   // slot 3 untouched
  CHECK(s.edited == 0);
  notice = nullptr;
  for (const Event& e : ev)
    if (e.type == EventType::Notice) notice = &e;
  REQUIRE(notice != nullptr);
  CHECK(text::noticeText(static_cast<NoticeKind>(notice->value), notice->value2) == "Stored to 9");
  // One SlotName event (it carries the stored registration) and the current slot change.
  CHECK(countType(ev, EventType::SlotName) == 1);
  CHECK(countType(ev, EventType::CurrentSlot) == 1);
}

TEST_CASE("AC-F6.1 Dual -> Single -> Dual: lower keys released, upper keep sounding, lower fields kept",
          "[panel][flows]") {
  auto inst = firstRun();
  test::TestAccess ta(*inst);
  applyRender(*inst, {Command::setParam(Param::Mode, 1), Command::setParam(Param::L5, 7),
                      Command::setParam(Param::LS, 2)});
  const CoreState before = stateOf(*inst);
  noteOn(*inst, 60, 0, 1);
  noteOn(*inst, 48, 0, 2);
  renderFrames(*inst);
  REQUIRE(ta.keyLatched(0, 60 - 35));
  REQUIRE(ta.keyLatched(1, 48 - 35));
  std::vector<Event> ev = applyRender(*inst, {Command::setParam(Param::Mode, 0)});
  CHECK(countParam(ev, Param::Mode) == 1);
  CHECK_FALSE(ta.keyLatched(1, 48 - 35));
  CHECK_FALSE(ta.keyDown(1, 48 - 35));
  CHECK(ta.keyLatched(0, 60 - 35));
  ev = applyRender(*inst, {Command::setParam(Param::Mode, 1)});
  CHECK(countParam(ev, Param::Mode) == 1);
  CHECK(ta.keyLatched(0, 60 - 35));
  CHECK_FALSE(ta.keyLatched(1, 48 - 35));
  const CoreState after = stateOf(*inst);
  CHECK(sameState(before, after));   // panel state, bank, slot, EDITED and settings unchanged
  CHECK(after.get(Param::L5) == 7);
  CHECK(after.get(Param::LS) == 2);
  CHECK(countType(ev, EventType::EditedChanged) == 0);
}

TEST_CASE("AC-F8.1 service trim typed 1.50, 9, abc; Reset; CLEAN kept; survives a restart", "[panel][flows]") {
  auto inst = firstRun();
  FakeHost host;
  Bridge bridge(*inst, Platform::Standalone, host);
  bridge.uiConnected();
  pump(*inst, bridge);
  take(host);
  REQUIRE(edited(*inst) == 0);
  auto typeTrim = [&](const char* t) {
    bridge.handleUiMessage(std::string(R"({"t":"type","field":"trim_slow_high","text":")") + t + "\"}");
    pump(*inst, bridge);
    std::string display;
    for (const UiMsg& m : ofType(take(host), "param"))
      if (m.str("field") == "trim_slow_high") display = m.str("display");
    return display;
  };
  CHECK(typeTrim("1.50") == "1.50 Hz");
  CHECK(stateOf(*inst).get(Param::TrimSlowHigh) == 150);
  CHECK(typeTrim("9") == "2.00 Hz");
  CHECK(stateOf(*inst).get(Param::TrimSlowHigh) == 200);
  CHECK(typeTrim("abc").empty());   // reverted: nothing changes, nothing is sent
  CHECK(stateOf(*inst).get(Param::TrimSlowHigh) == 200);
  bridge.handleUiMessage(R"({"t":"reset_trim","field":"trim_slow_high"})");
  pump(*inst, bridge);
  CHECK(stateOf(*inst).get(Param::TrimSlowHigh) == 83);
  CHECK(text::trimDisplay(Param::TrimSlowHigh, 83) == "0.83 Hz");
  CHECK(edited(*inst) == 0);   // a trim change while CLEAN stays CLEAN

  // Up/Down send one step as "set"; values survive a restart.
  bridge.handleUiMessage(R"({"t":"set","field":"trim_law","value":25})");
  bridge.handleUiMessage(R"({"t":"set","field":"trim_am","value":10})");
  pump(*inst, bridge);
  CHECK(edited(*inst) == 0);
  std::unique_ptr<StateBlob> blob(new StateBlob());
  inst->saveState(*blob);
  auto restarted = firstRun();
  REQUIRE(restarted->loadState(*blob));
  const CoreState r = stateOf(*restarted);
  CHECK(r.get(Param::TrimDrawbarLaw) == 25);
  CHECK(r.get(Param::TrimAmDepth) == 10);
  CHECK(r.get(Param::TrimSlowHigh) == 83);
  bridge.handleUiMessage(R"({"t":"reset_all_trims"})");
  pump(*inst, bridge);
  for (int i = index(Param::TrimSlowLow); i <= index(Param::TrimDrawbarLaw); ++i)
    CHECK(stateOf(*inst).get(paramAt(i)) == paramInfo(paramAt(i)).def);
}

TEST_CASE("AC-S2.1 a CC and host automation keep the current slot and set EDITED", "[panel][flows]") {
  auto inst = firstRun();
  applyRender(*inst, {select(3)});
  REQUIRE(stateOf(*inst).currentSlot == 3);
  REQUIRE(edited(*inst) == 0);
  controlChange(*inst, 87, 77);   // overdrive
  renderFrames(*inst);
  CoreState s = stateOf(*inst);
  CHECK(s.currentSlot == 3);
  CHECK(s.edited == 1);
  CHECK(s.get(Param::OD) == 77);
  applyRender(*inst, {select(3)});
  REQUIRE(edited(*inst) == 0);
  // The core part of host automation: a Host-source write on the audio thread (postFromAudio).
  inst->postFromAudio(Command::setParam(Param::TR, 20, Source::Host));
  renderFrames(*inst);
  s = stateOf(*inst);
  CHECK(s.currentSlot == 3);
  CHECK(s.edited == 1);
  CHECK(s.get(Param::TR) == 20);
}

TEST_CASE("F-5 / §4.3 rename normalises; row copy; .vtx3 and bank loads", "[panel][flows]") {
  auto inst = firstRun();
  std::vector<Event> ev = applyIdle(*inst, {rename(9, "\xC3\xA9\xF0\x9F\x98\x80" "abcdefghijklm")});
  CoreState s = stateOf(*inst);
  CHECK(nameOf(s.bank[8]) == "??abcdefghij");   // AC-F5.1 core part
  CHECK(nameOf(s.panel) == "INIT");               // not the current slot
  CHECK(countType(ev, EventType::PanelName) == 0);

  // Row drag 2 -> 9 copies registration and name; panel state and current slot unchanged; 5 -> 5 nothing.
  ev = applyIdle(*inst, {Command::simple(CommandType::CopySlot, 2, 9), Command::simple(CommandType::CopySlot, 5, 5)});
  s = stateOf(*inst);
  CHECK(sameRegistration(s.bank[8], s.bank[1]));
  CHECK(nameOf(s.bank[8]) == "JAZZ");
  CHECK(s.currentSlot == 1);
  CHECK(nameOf(s.panel) == "INIT");
  CHECK(countType(ev, EventType::SlotName) == 1);

  // Copy over the current slot: the panel state does not change (F-5).
  ev = applyIdle(*inst, {Command::simple(CommandType::CopySlot, 3, 1)});
  s = stateOf(*inst);
  CHECK(nameOf(s.bank[0]) == "GOSPEL");
  CHECK(nameOf(s.panel) == "INIT");
  CHECK(s.edited == 0);
  CHECK(countType(ev, EventType::ParamChanged) == 0);

  // .vtx3 load: panel state with its name, EDITED, slot unchanged.
  const NamedRegistration file = named("FROM FILE", {{Param::U9, 8}, {Param::KC, 3}});
  ev = applyIdle(*inst, {loadRegistrationCmd(file)});
  s = stateOf(*inst);
  CHECK(sameRegistration(s.panel, file));
  CHECK(s.edited == 1);
  CHECK(s.currentSlot == 1);
  for (const Event& e : ev)
    if (e.type == EventType::ParamChanged) CHECK(e.source == Source::File);
  CHECK(countParam(ev, Param::U9) == 1);
  CHECK(countParam(ev, Param::KC) == 1);

  // Bank load: 64 parts then commit; panel state, current slot and EDITED unchanged.
  std::vector<Command> cmds;
  cmds.push_back(Command::simple(CommandType::LoadBankBegin));
  for (int slot = 1; slot <= kNumSlots; ++slot) {
    Command c = Command::simple(CommandType::LoadBankPart, slot);
    c.payload.reg = named(("B" + std::to_string(slot)).c_str(), {{Param::PV, slot}});
    cmds.push_back(c);
  }
  for (const Command& c : cmds) inst->post(c);
  inst->idle();
  CHECK(nameOf(stateOf(*inst).bank[5]) == nameOf(defaultBank()[5]));   // not yet committed
  ev = applyIdle(*inst, {Command::simple(CommandType::LoadBankCommit)});
  s = stateOf(*inst);
  for (int slot = 1; slot <= kNumSlots; ++slot) {
    CHECK(nameOf(s.bank[slot - 1]) == "B" + std::to_string(slot));
    CHECK(s.bank[slot - 1].reg.field[index(Param::PV)] == slot);
  }
  CHECK(sameRegistration(s.panel, file));
  CHECK(s.edited == 1);
  CHECK(s.currentSlot == 1);
  CHECK(countType(ev, EventType::SlotName) == 64);
  CHECK(countType(ev, EventType::ParamChanged) == 0);

  // An incomplete bank load commits nothing.
  inst->post(Command::simple(CommandType::LoadBankBegin));
  Command part = Command::simple(CommandType::LoadBankPart, 4);
  part.payload.reg = named("PARTIAL", {});
  inst->post(part);
  ev = applyIdle(*inst, {Command::simple(CommandType::LoadBankCommit)});
  CHECK(nameOf(stateOf(*inst).bank[3]) == "B4");
  CHECK(countType(ev, EventType::SlotName) == 0);
}

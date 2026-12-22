// UI bridge protocol (docs/ARCHITECTURE.md §12): snapshot, param messages, batching, slot and name
// messages, notices (connected and not), status, exports (web download, desktop save) and their ordering.
#include <catch2/catch_test_macros.hpp>

#include <string>

#include "test_p_common.h"
#include "vtx3/files.h"
#include "vtx3/text.h"

using namespace vtx3;
using namespace vtx3ptest;

namespace {

struct Rig {
  std::unique_ptr<Instrument> inst = firstRun();
  FakeHost host;
  Bridge bridge{*inst, Platform::Web, host};
  void msg(const std::string& json) { bridge.handleUiMessage(json); }
  std::vector<UiMsg> step() {
    pump(*inst, bridge);
    return take(host);
  }
};

}  // namespace

TEST_CASE("§12 hello -> snapshot with the complete state", "[panel][bridge]") {
  Rig r;
  CHECK(r.step().empty());   // nothing is sent before the UI connects
  r.msg(R"({"t":"hello","v":1})");
  const std::vector<UiMsg> m = r.step();
  REQUIRE(m.size() == 1);
  const UiMsg& s = m[0];
  CHECK(s.type() == "snapshot");
  CHECK(s.str("platform") == "web");
  CHECK(s.boolean("edited") == false);
  CHECK(s.num("slot") == 1);
  CHECK(s.str("panel_name") == "INIT");
  const std::vector<std::string> slots = s.strings("slots");
  REQUIRE(slots.size() == 64);
  CHECK(slots[1] == "JAZZ");
  CHECK(slots[8] == "REGGAE");
  CHECK(slots[63] == "INIT");
  CHECK(s.has("status"));
  CHECK_FALSE(s.has("notice"));
  const UiMsg params = s.sub("params");
  REQUIRE(params.obj().count == static_cast<uint32_t>(kNumParams));
  for (int i = 0; i < kNumParams; ++i) CHECK(params.has(paramInfo(paramAt(i)).key));
  CHECK(params.sub("u_8").num("value") == 8);
  CHECK(params.sub("u_8").str("display") == "Upper 8' 8 = 0.0 dB");
  CHECK(params.sub("u_8").str("typed") == "8");
  CHECK(params.sub("g_volume").str("display") == "Volume 7.9 = -2.1 dB");
  CHECK(params.sub("g_volume").str("typed") == "7.9");
  CHECK(params.sub("g_tune").str("typed") == "0.0");
  CHECK(params.sub("rot_fast").str("display") == "SLOW/FAST: SLOW");
  CHECK(params.sub("rot_fast").str("typed").empty());
  CHECK(params.sub("perc_4").str("display") == "4': off");
  CHECK(params.sub("u_sel").strings("buttons") ==
        std::vector<std::string>{"DRAWBAR: selected", "I: off", "II: off", "III: off"});
  CHECK(params.sub("trim_slow_low").str("display") == "0.70 Hz");
  CHECK(params.sub("trim_slow_low").str("typed") == "0.70");
  CHECK(params.sub("trim_law").str("display") == "3.0 dB/step");
  CHECK(params.sub("ch_upper").str("display") == "ALL");
  CHECK(params.sub("zoom").str("display") == "Fit");
  CHECK(params.sub("mode").str("display") == "Single");
  CHECK(params.sub("kbd_play").str("display") == "on");
  CHECK(params.sub("expression").str("display").empty());
  CHECK(params.sub("window_scale").str("display").empty());
}

TEST_CASE("§12 set / type / gesture / slot messages and the events they produce", "[panel][bridge]") {
  Rig r;
  r.bridge.uiConnected();
  r.step();
  r.msg(R"({"t":"set","field":"u_8","value":4})");
  pump(*r.inst, r.bridge);
  REQUIRE(r.host.sent.size() == 1);   // one flush with two messages arrives as one batch
  CHECK(r.host.sent[0].rfind("{\"t\":\"batch\",\"m\":[{\"t\":\"param\",", 0) == 0);
  std::vector<UiMsg> m = take(r.host);
  REQUIRE(m.size() == 2);
  CHECK(m[0].type() == "param");
  CHECK(m[0].str("field") == "u_8");
  CHECK(m[0].num("value") == 4);
  CHECK(m[0].str("display") == "Upper 8' 4 = -12.0 dB");
  CHECK(m[0].str("source") == "panel");
  CHECK(m[1].type() == "edited");
  CHECK(m[1].boolean("value"));

  r.msg(R"({"t":"set","field":"u_8","value":4})");   // unchanged: nothing
  CHECK(r.step().empty());
  r.msg(R"({"t":"set","field":"g_volume","value":999})");   // clamped by the core
  m = r.step();
  REQUIRE(m.size() == 1);
  CHECK(m[0].num("value") == 127);
  r.msg(R"({"t":"type","field":"click","text":"12"})");
  m = r.step();
  REQUIRE(m.size() == 1);
  CHECK(m[0].num("value") == 127);
  CHECK(m[0].str("display") == "Key click 10.0 = 0.0 dB");
  r.msg(R"({"t":"type","field":"click","text":"abc"})");
  CHECK(r.step().empty());
  r.msg(R"({"t":"type","field":"g_tune","text":"10"})");
  m = r.step();
  REQUIRE(m.size() == 1);
  CHECK(m[0].num("value") == 77);
  CHECK(m[0].str("display") == "Tune +10.2 = +10.2 cents");
  r.msg(R"({"t":"set","field":"u_sel","value":2})");
  m = ofType(r.step(), "param");
  REQUIRE(m.size() == 1);
  CHECK(m[0].strings("buttons") == std::vector<std::string>{"DRAWBAR: off", "I: off", "II: selected", "III: off"});
  CHECK(m[0].str("display") == "II");

  // Drawbar-law change: the trim and all 18 drawbars are re-sent with their new display.
  r.msg(R"({"t":"set","field":"trim_law","value":20})");
  m = ofType(r.step(), "param");
  REQUIRE(m.size() == 19);
  CHECK(m[0].str("field") == "trim_law");
  CHECK(m[0].str("display") == "2.0 dB/step");
  int drawbars = 0;
  for (const UiMsg& x : m)
    if (x.str("field") == "u_8") {
      ++drawbars;
      CHECK(x.str("display") == "Upper 8' 4 = -8.0 dB");
    }
  CHECK(drawbars == 1);

  // Slot selection: params with source "slot", panel name, edited, slot.
  r.msg(R"({"t":"next_slot"})");
  m = r.step();
  CHECK(ofType(m, "slot").size() == 1);
  CHECK(ofType(m, "slot")[0].num("slot") == 2);
  CHECK(ofType(m, "panel_name")[0].str("name") == "JAZZ");
  CHECK_FALSE(ofType(m, "edited")[0].boolean("value"));
  for (const UiMsg& x : ofType(m, "param")) CHECK(x.str("source") == "slot");
  r.msg(R"({"t":"prev_slot"})");
  r.msg(R"({"t":"select_slot","slot":9})");
  m = r.step();
  CHECK(ofType(m, "slot").back().num("slot") == 9);

  // Store, store here, rename, copy.
  r.msg(R"({"t":"set","field":"u_1","value":1})");
  r.msg(R"({"t":"store"})");
  m = r.step();
  CHECK(ofType(m, "notice").back().str("text") == "Stored to 9");
  r.msg(R"({"t":"store_here","slot":12})");
  m = r.step();
  CHECK(ofType(m, "notice").back().str("text") == "Stored to 12");
  CHECK(ofType(m, "slot").back().num("slot") == 12);
  CHECK(ofType(m, "slot_name").back().num("slot") == 12);
  CHECK(ofType(m, "slot_name").back().str("name") == "REGGAE");
  r.msg("{\"t\":\"rename\",\"slot\":12,\"text\":\"\\u00e9\\ud83d\\ude00abcdefghijklm\"}");
  m = r.step();
  CHECK(ofType(m, "slot_name").back().str("name") == "??abcdefghij");
  CHECK(ofType(m, "panel_name").back().str("name") == "??abcdefghij");
  r.msg(R"({"t":"rename","slot":12,"text":"x\ud800y"})");   // a lone surrogate counts as one character
  m = r.step();
  CHECK(ofType(m, "slot_name").back().str("name") == "x?y");
  r.msg(R"({"t":"copy_slot","from":2,"to":30})");
  m = r.step();
  CHECK(ofType(m, "slot_name").back().num("slot") == 30);
  CHECK(ofType(m, "slot_name").back().str("name") == "JAZZ");

  // Keys, footswitch, gestures (forwarded to the host, not to the UI), devices and the file dialog.
  r.msg(R"({"t":"key","note":60,"on":true})");
  r.msg(R"({"t":"gesture","field":"u_8","phase":"begin"})");
  r.msg(R"({"t":"footswitch"})");
  r.inst->idle();
  std::vector<Event> ev = events(*r.inst);
  CHECK(countType(ev, EventType::GestureBegin) == 1);
  CHECK(lastParam(ev, Param::RF) != nullptr);
  CHECK(lastParam(ev, Param::RF)->source == Source::Keyboard);
  r.msg(R"({"t":"devices"})");
  r.msg(R"({"t":"open_file"})");
  CHECK(r.host.deviceDialogs == 1);
  CHECK(r.host.openDialogs == 1);

  // Malformed and unknown messages are ignored.
  for (const char* bad : {"", "nope", "[]", R"({"t":1})", R"({"t":"set","field":"nope","value":1})",
                          R"({"t":"set","field":"u_8","value":"4"})", R"({"t":"set","field":"u_8","value":4.5})",
                          R"({"t":"set","field":"u_8","field":"u_4","value":1})", R"({"t":"zzz"})",
                          R"({"t":"midi_enable","id":"x","enabled":false})"})
    r.msg(bad);
  r.inst->idle();
  CHECK(countType(events(*r.inst), EventType::ParamChanged) == 0);
}

TEST_CASE("§5.3 notices while no UI is connected are shown on connect; status messages", "[panel][bridge]") {
  Rig r;
  r.msg(R"({"t":"store"})");   // its "Stored to 1" notice is raised while no UI is connected
  CHECK(r.step().empty());
  r.bridge.notice("Could not save state: disk full");
  r.bridge.notice("Changes will be lost");   // only the latest is kept
  CHECK(r.step().empty());
  r.bridge.setStatus(StatusKind::CouldNotSaveState, true, "Could not save state: disk full");
  r.bridge.setStatus(StatusKind::NotSavedInBrowser, true, "Changes will not be saved in this browser.");
  CHECK(r.step().empty());
  r.bridge.uiConnected();
  std::vector<UiMsg> m = r.step();
  REQUIRE(m.size() == 1);
  CHECK(m[0].str("notice") == "Changes will be lost");
  const UiMsg status = m[0].sub("status");
  REQUIRE(status.obj().count == 2);
  const json::Node& first = status.doc->node(status.obj().first);
  UiMsg item = status;
  item.node = static_cast<uint32_t>(&first - &status.doc->node(0));
  CHECK(item.str("kind") == "not_saved");   // §5.3 priority order
  r.bridge.setStatus(StatusKind::NotSavedInBrowser, false, "");
  m = r.step();
  REQUIRE(m.size() == 1);
  CHECK(m[0].type() == "status");
  // A second connect does not repeat the notice.
  r.bridge.uiDisconnected();
  r.bridge.uiConnected();
  m = r.step();
  REQUIRE(m.size() == 1);
  CHECK_FALSE(m[0].has("notice"));
  // Unchanged status: nothing sent.
  r.bridge.setStatus(StatusKind::CouldNotSaveState, true, "Could not save state: disk full");
  CHECK(r.step().empty());
}

TEST_CASE("§12 export: after every earlier command; web download, desktop save", "[panel][bridge]") {
  Rig r;
  r.msg(R"({"t":"hello","v":1})");
  r.step();
  // Store then export in the same tick: the export must contain the stored slot.
  r.msg(R"({"t":"set","field":"u_1","value":5})");
  r.msg(R"({"t":"store"})");
  r.msg(R"({"t":"export","what":"bank"})");
  r.msg(R"({"t":"export","what":"registration"})");
  const std::vector<UiMsg> m = r.step();
  const std::vector<UiMsg> d = ofType(m, "download");
  REQUIRE(d.size() == 2);
  CHECK(d[0].str("name") == "VTX-3 bank.vtx3bank");
  const CoreState s = stateOf(*r.inst);
  REQUIRE(s.bank[0].reg.field[index(Param::U9)] == 5);
  NamedRegistration bank[kNumSlots];
  for (int i = 0; i < kNumSlots; ++i) bank[i] = s.bank[i];
  CHECK(d[0].str("text") == files::writeBank(bank));
  CHECK(d[1].str("name") == "INIT.vtx3");
  CHECK(d[1].str("text") == files::writeRegistration(s.panel));
  CHECK(ofType(m, "snapshot").empty());   // export round trips are not sent as snapshots
  CHECK(r.host.saved.empty());

  auto inst = firstRun();
  FakeHost host;
  Bridge desktop(*inst, Platform::Plugin, host);
  desktop.handleUiMessage(R"({"t":"export","what":"registration"})");
  pump(*inst, desktop);
  REQUIRE(host.saved.size() == 1);
  CHECK(host.saved[0].first == "INIT.vtx3");
  CHECK(host.sent.empty());
}

TEST_CASE("§12 EventsLost resynchronises the UI with a snapshot", "[panel][bridge]") {
  Rig r;
  r.bridge.uiConnected();
  r.step();
  Event lost;
  lost.type = EventType::EventsLost;
  r.bridge.handleEvent(lost);
  const std::vector<UiMsg> m = r.step();
  REQUIRE(m.size() == 1);
  CHECK(m[0].type() == "snapshot");
  // A snapshot requested by the platform itself (token 0) also reaches the UI.
  r.inst->post(Command::simple(CommandType::RequestSnapshot));
  CHECK(ofType(r.step(), "snapshot").size() == 1);
}

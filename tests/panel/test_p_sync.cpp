// R-S1 / AC-S1.1: every registration field at random values (seed 1) set via command, via the bridge message
// the UI sends, via MIDI CC and via the core part of the host path give identical core state, with one
// ParamChanged event per actual change. The plugin-side host path is added by slice S10 through the hook in
// test_p_sync_hook.h.
#include <catch2/catch_test_macros.hpp>

#include <string>

#include "test_p_common.h"
#include "test_p_sync_hook.h"

using namespace vtx3;
using namespace vtx3ptest;
using vtx3test::acs11::Field;

namespace {

// The MIDI CC (number, value) that sets field p to v (R-M1), computed independently of the core.
std::pair<int, int> ccFor(Param p, int v) {
  const int i = index(p);
  auto drawbarValue = [](int pos) {
    for (int x = 0; x <= 127; ++x)
      if (static_cast<int>(x * 8.0 / 127.0 + 0.5) == pos) return x;
    return 0;
  };
  if (p >= Param::U1 && p <= Param::U9) return {16 + i - index(Param::U1), drawbarValue(v)};
  if (p >= Param::L1 && p <= Param::L9) return {70 + i - index(Param::L1), drawbarValue(v)};
  switch (p) {
    case Param::US: return {80, v * 32};
    case Param::LS: return {81, v * 32 + 31};
    case Param::P4: return {82, v ? 127 : 0};
    case Param::P3: return {83, v ? 64 : 63};
    case Param::PV: return {84, v};
    case Param::PD: return {85, v};
    case Param::KC: return {86, v};
    case Param::OD: return {87, v};
    case Param::BA: return {88, v};
    case Param::TR: return {89, v};
    case Param::RO: return {90, v ? 100 : 10};
    case Param::RF: return {1, v ? 64 : 0};
    default: return {0, 0};
  }
}

void checkEvents(const std::vector<Event>& ev, const char* path) {
  INFO(path);
  for (const Field& f : vtx3test::acs11::randomFields()) {
    INFO(paramInfo(f.param).key << " = " << f.value);
    CHECK(countParam(ev, f.param) == vtx3test::acs11::expectedEvents(f.param));
    const Event* e = lastParam(ev, f.param);
    if (e != nullptr) CHECK(e->value == f.value);
  }
  CHECK(countType(ev, EventType::ParamChanged) ==
        [] {
          int n = 0;
          for (const Field& f : vtx3test::acs11::randomFields()) n += vtx3test::acs11::expectedEvents(f.param);
          return n;
        }());
  CHECK(countType(ev, EventType::EditedChanged) == 1);
  CHECK(countType(ev, EventType::CurrentSlot) == 0);
}

}  // namespace

TEST_CASE("AC-S1.1 registration fields at random values via command, bridge message, CC and host: identical",
          "[panel][sync]") {
  const std::vector<Field> fields = vtx3test::acs11::randomFields();
  REQUIRE(fields.size() == 30);
  int differing = 0;
  for (const Field& f : fields) differing += vtx3test::acs11::expectedEvents(f.param);
  REQUIRE(differing >= 20);   // the draw changes most fields
  const std::vector<uint8_t> expected = vtx3test::acs11::expectedBlob();

  // 1. Commands.
  auto a = firstRun();
  for (const Field& f : fields) a->post(Command::setParam(f.param, f.value, Source::Test));
  a->idle();
  const std::vector<Event> evA = events(*a);
  checkEvents(evA, "command");
  CHECK(blobOf(*a) == expected);

  // 2. Panel: the bridge message the UI sends ({"t":"set",...}), through the real codec.
  auto b = firstRun();
  FakeHost host;
  Bridge bridge(*b, Platform::Web, host);
  for (const Field& f : fields) {
    bridge.handleUiMessage(std::string(R"({"t":"set","field":")") + paramInfo(f.param).key + R"(","value":)" +
                           std::to_string(f.value) + "}");
  }
  b->idle();
  std::vector<Event> evB;
  Event e;
  while (b->pollEvent(e)) {
    evB.push_back(e);
    bridge.handleEvent(e);
  }
  bridge.flush();
  checkEvents(evB, "bridge");
  CHECK(blobOf(*b) == expected);
  for (const Event& x : evB)
    if (x.type == EventType::ParamChanged) CHECK(x.source == Source::Panel);

  // 3. MIDI CC (R-M1), one message per field.
  auto c = firstRun();
  for (const Field& f : fields) {
    const std::pair<int, int> m = ccFor(f.param, f.value);
    vtx3test::controlChange(*c, m.first, m.second);
  }
  renderFrames(*c, 2);
  const std::vector<Event> evC = events(*c);
  checkEvents(evC, "CC");
  CHECK(blobOf(*c) == expected);

  // 4. Host automation, core part: Source::Host commands entered on the audio thread (postFromAudio), as the
  //    plugin's processBlock does. The AudioProcessor itself is covered by the S10 hook (test_p_sync_hook.h).
  auto d = firstRun();
  for (const Field& f : fields) REQUIRE(d->postFromAudio(Command::setParam(f.param, f.value, Source::Host)));
  renderFrames(*d, 2);
  const std::vector<Event> evD = events(*d);
  checkEvents(evD, "host (core part)");
  CHECK(blobOf(*d) == expected);
  for (const Event& x : evD)
    if (x.type == EventType::ParamChanged) CHECK(x.source == Source::Host);

  // Writing the same values again changes nothing on any path (R-P2: an unchanged write is not a change).
  for (const Field& f : fields) a->post(Command::setParam(f.param, f.value, Source::Host));
  a->idle();
  CHECK(countType(events(*a), EventType::ParamChanged) == 0);
}

// §4.7 / R-D1 / R-D4 state blob: round trip of every field (AC-D1.1), corrupt / newer / empty blobs
// (AC-D1.2), first-run state (AC-D4.1). Layout: docs/STATE.md.
#include <catch2/catch_test_macros.hpp>

#include <cstring>
#include <string>

#include "test_p_common.h"
#include "vtx3/text.h"

using namespace vtx3;
using namespace vtx3ptest;

namespace {

constexpr uint32_t kV1Size = 2841;
constexpr uint32_t kSize = kV1Size + 6;   // version 2: u32 length + TopFilters

void putCrc(std::vector<uint8_t>& b) {
  const uint32_t c = crc32(b.data(), b.size() - 4);
  for (int i = 0; i < 4; ++i) b[b.size() - 4 + i] = static_cast<uint8_t>(c >> (8 * i));
}

std::unique_ptr<StateBlob> toBlob(const std::vector<uint8_t>& bytes) {
  std::unique_ptr<StateBlob> b(new StateBlob());
  b->size = static_cast<uint32_t>(bytes.size());
  if (!bytes.empty()) std::memcpy(b->data, bytes.data(), bytes.size());
  return b;
}

// An instrument whose every saved field differs from the first-run state, built through commands.
std::unique_ptr<Instrument> everythingChanged() {
  auto inst = firstRun();
  inst->post(Command::simple(CommandType::LoadBankBegin));
  for (int slot = 1; slot <= kNumSlots; ++slot) {
    Command c = Command::simple(CommandType::LoadBankPart, slot);
    c.payload.reg = named(("SLOT " + std::to_string(slot)).c_str(),
                          {{Param::U1, slot % 9}, {Param::PV, slot}, {Param::LS, slot % 4}, {Param::RF, slot & 1}});
    inst->post(c);
  }
  inst->post(Command::simple(CommandType::LoadBankCommit));
  inst->post(Command::simple(CommandType::SelectSlot, 7));
  inst->post(loadRegistrationCmd(named("PANEL \"X\"", {{Param::U5, 3}, {Param::L9, 6}, {Param::US, 2},
                                                      {Param::P3, 1}, {Param::PD, 9}, {Param::BA, 99}})));
  const std::pair<Param, int> globals[] = {
      {Param::Volume, 55},        {Param::Tune, 3},           {Param::UpperChannel, 16}, {Param::LowerChannel, 5},
      {Param::Mode, 1},           {Param::RotaryOutput, 1},   {Param::KeyboardPlay, 0},  {Param::Zoom, 170},
      {Param::WindowScale, 1250}, {Param::TrimSlowLow, 200},  {Param::TrimSlowHigh, 20}, {Param::TrimDepthLow, 0},
      {Param::TrimDepthHigh, 200}, {Param::TrimAmDepth, 100}, {Param::TrimDrawbarLaw, 20}, {Param::Expression, 50},
      {Param::TopFilters, 1}};
  for (const auto& g : globals) inst->post(Command::setParam(g.first, g.second));
  inst->idle();
  events(*inst);
  return inst;
}

}  // namespace

TEST_CASE("AC-D1.1 every §4.7 field survives saveState -> loadState; expression is 127", "[panel][state]") {
  auto a = everythingChanged();
  const CoreState sa = stateOf(*a);
  const CoreState first = [] {
    CoreState s;
    firstRunState(s, true);
    return s;
  }();
  // Every saved field really is off its first-run value.
  for (int s = 0; s < kNumSlots; ++s) CHECK_FALSE(sameRegistration(sa.bank[s], first.bank[s]));
  CHECK_FALSE(sameRegistration(sa.panel, first.panel));
  CHECK(sa.currentSlot == 7);
  CHECK(sa.edited == 1);
  for (int i = kNumRegistrationFields; i < kNumParams; ++i) {
    const Param p = paramAt(i);
    if (paramInfo(p).saved) CHECK(sa.get(p) != first.get(p));
  }
  CHECK(nameOf(sa.panel) == "PANEL \"X\"");

  std::unique_ptr<StateBlob> blob(new StateBlob());
  a->saveState(*blob);
  CHECK(blob->size == kSize);
  auto b = firstRun();
  REQUIRE(b->loadState(*blob));
  b->idle();
  const std::vector<Event> ev = events(*b);
  CHECK(countType(ev, EventType::Notice) == 0);
  const CoreState sb = stateOf(*b);
  CHECK(sameState(sa, sb));
  CHECK(blobOf(*b) == blobOf(*a));
  // Expression (not saved) is 127 in the restored instance.
  b->post(Command::simple(CommandType::RequestSnapshot));
  b->idle();
  int expression = -1;
  for (const Event& e : events(*b))
    if (e.type == EventType::ParamChanged && e.param == Param::Expression) expression = e.value;
  CHECK(expression == 127);
  // loadState -> saveState round-trips without audio, before anything is applied (docs/ARCHITECTURE.md §4).
  auto c = firstRun();
  REQUIRE(c->loadState(*blob));
  CHECK(blobOf(*c) == blobOf(*a));
}

TEST_CASE("AC-D1.2 corrupt blobs reset with the notice; newer versions load their prefix; empty is silent",
          "[panel][state]") {
  auto a = everythingChanged();
  const std::vector<uint8_t> good = blobOf(*a);
  REQUIRE(good.size() == kSize);
  REQUIRE(std::memcmp(good.data(), "VTX3", 4) == 0);

  std::vector<std::vector<uint8_t>> corrupt;
  std::vector<uint8_t> x = good;
  x[good.size() - 1] ^= 0x01;   // bad CRC
  corrupt.push_back(x);
  x = good;
  x[100] ^= 0x40;               // a flipped payload bit: CRC mismatch
  corrupt.push_back(x);
  x = good;
  x[0] = 'X';                   // bad magic (CRC recomputed)
  putCrc(x);
  corrupt.push_back(x);
  x = good;
  x.resize(good.size() - 10);   // truncated
  corrupt.push_back(x);
  x = std::vector<uint8_t>(good.begin(), good.begin() + 1000);
  x.resize(1004);
  putCrc(x);                    // truncated with a valid CRC of what is left
  corrupt.push_back(x);
  x = good;
  x[4] = 0;
  x[5] = 0;                     // version 0
  putCrc(x);
  corrupt.push_back(x);
  x = good;
  x.insert(x.end() - 4, 7, 0);  // version 2 with trailing bytes
  putCrc(x);
  corrupt.push_back(x);
  x = good;
  x[4] = 1;                     // version 1 with trailing bytes (the version-2 fields)
  putCrc(x);
  corrupt.push_back(x);
  x = good;
  x[4] = 2;
  x[kV1Size - 4] = 3;           // version 2 with a wrong length of its own fields
  putCrc(x);
  corrupt.push_back(x);
  corrupt.push_back({1, 2, 3});

  CoreState first;
  firstRunState(first, true);
  for (std::size_t i = 0; i < corrupt.size(); ++i) {
    INFO("corrupt case " << i);
    CoreState dummy;
    CHECK(decodeState(*toBlob(corrupt[i]), dummy) == LoadResult::Corrupt);
    auto inst = firstRun();
    applyIdle(*inst, {Command::setParam(Param::Volume, 10)});
    CHECK_FALSE(inst->loadState(*toBlob(corrupt[i])));
    inst->idle();
    const std::vector<Event> ev = events(*inst);
    int notices = 0;
    for (const Event& e : ev)
      if (e.type == EventType::Notice) {
        ++notices;
        CHECK(text::noticeText(static_cast<NoticeKind>(e.value), e.value2) == "State was reset.");
      }
    CHECK(notices == 1);
    CHECK(sameState(stateOf(*inst), first));
  }

  // A newer version: the fields up to version 2 are loaded, the appended fields are ignored, no notice.
  x = good;
  x[4] = 3;
  x.insert(x.end() - 4, {0xAA, 0xBB, 0xCC, 0xDD, 0xEE});
  putCrc(x);
  {
    CoreState s;
    CHECK(decodeState(*toBlob(x), s) == LoadResult::OkNewerVersion);
    auto inst = firstRun();
    CHECK(inst->loadState(*toBlob(x)));
    inst->idle();
    CHECK(countType(events(*inst), EventType::Notice) == 0);
    CHECK(sameState(stateOf(*inst), stateOf(*a)));
  }
  // A zero-length blob (a new plugin instance): first-run state, no notice.
  {
    CoreState s;
    CHECK(decodeState(*toBlob({}), s) == LoadResult::Empty);
    auto inst = firstRun();
    applyIdle(*inst, {Command::setParam(Param::Volume, 10)});
    CHECK(inst->loadState(*toBlob({})));
    inst->idle();
    CHECK(countType(events(*inst), EventType::Notice) == 0);
    CHECK(sameState(stateOf(*inst), first));
  }
}

TEST_CASE("§4.7 out-of-range fields in a blob read as their INIT / default value", "[panel][state]") {
  auto a = firstRun();
  std::vector<uint8_t> x = blobOf(*a);
  REQUIRE(x.size() == kSize);
  // Offsets of docs/STATE.md.
  x[10] = 99;                  // current slot
  x[11] = 5;                   // EDITED
  x[12 + 0] = 9;               // panel U1 (drawbar 0..8): INIT 8
  x[12 + 22] = 200;            // panel PV: INIT 100
  x[12 + 30] = 13;             // panel name length > 12: INIT name
  x[55 + 43 * 1 + 9] = 4;      // slot 2 US (0..3): INIT 0
  x[55 + 43 * 2 + 30] = 3;     // slot 3 name length 3 ...
  x[55 + 43 * 2 + 31] = 'a';
  x[55 + 43 * 2 + 32] = 0x01;  // ... with a control character: normalised to '?'
  x[55 + 43 * 2 + 33] = ' ';   // ... and a trailing space: removed
  x[2807 + 0] = 200;           // Volume 200: default 100
  x[2807 + 14] = 55;           // Zoom 55: default Fit
  x[2807 + 16] = 0xFF;         // WindowScale -1: default 0
  x[2807 + 17] = 0xFF;
  x[2807 + 28] = 41;           // drawbar law 41: default 30
  x[2841] = 2;                 // TopFilters 2: default 0
  putCrc(x);
  CoreState s;
  REQUIRE(decodeState(*toBlob(x), s) == LoadResult::Ok);
  CHECK(s.currentSlot == 1);
  CHECK(s.edited == 0);
  CHECK(s.panel.reg.field[index(Param::U1)] == 8);
  CHECK(s.panel.reg.field[index(Param::PV)] == 100);
  CHECK(nameOf(s.panel) == "INIT");
  CHECK(s.bank[1].reg.field[index(Param::US)] == 0);
  CHECK(nameOf(s.bank[2]) == "a?");
  CHECK(s.get(Param::Volume) == 100);
  CHECK(s.get(Param::Zoom) == kZoomFit);
  CHECK(s.get(Param::WindowScale) == kWindowScaleUnset);
  CHECK(s.get(Param::TrimDrawbarLaw) == 30);
  CHECK(s.get(Param::TopFilters) == 0);
  CHECK(s.get(Param::Expression) == 127);
}

TEST_CASE("AC-D4.1 empty storage starts in the R-D4 state with the §4.2 / §4.4 defaults and default trims",
          "[panel][state]") {
  const char* const names[] = {"INIT", "JAZZ", "GOSPEL", "ROCK", "BALLAD", "PERC", "FULL", "FLUTES", "REGGAE"};
  for (int platform = 0; platform < 2; ++platform) {
    INFO((platform == 0 ? "standalone/web" : "plugin"));
    auto inst = firstRun();
    if (platform == 1) inst->post(Command::simple(CommandType::ConfigurePlatform, 0, 0, Source::Platform));
    CHECK(inst->loadState(*toBlob({})));
    inst->idle();
    const CoreState s = stateOf(*inst);
    for (int i = 0; i < 9; ++i) CHECK(nameOf(s.bank[i]) == names[i]);
    for (int i = 9; i < kNumSlots; ++i) CHECK(sameRegistration(s.bank[i], initRegistration()));
    CHECK(s.currentSlot == 1);
    CHECK(s.edited == 0);
    CHECK(sameRegistration(s.panel, s.bank[0]));
    CHECK(s.get(Param::Volume) == 100);
    CHECK(s.get(Param::Tune) == 64);
    CHECK(s.get(Param::UpperChannel) == kChannelAll);
    CHECK(s.get(Param::LowerChannel) == 2);
    CHECK(s.get(Param::Mode) == 0);
    CHECK(s.get(Param::RotaryOutput) == 0);
    CHECK(s.get(Param::TopFilters) == 0);
    CHECK(s.get(Param::KeyboardPlay) == (platform == 0 ? 1 : 0));
    CHECK(s.get(Param::Zoom) == kZoomFit);
    CHECK(s.get(Param::WindowScale) == kWindowScaleUnset);
    CHECK(s.get(Param::TrimSlowLow) == 70);
    CHECK(s.get(Param::TrimSlowHigh) == 83);
    CHECK(s.get(Param::TrimDepthLow) == 100);
    CHECK(s.get(Param::TrimDepthHigh) == 100);
    CHECK(s.get(Param::TrimAmDepth) == 35);
    CHECK(s.get(Param::TrimDrawbarLaw) == 30);
  }
  // A fresh instrument without any load is in the same state.
  auto fresh = firstRun();
  CoreState expect;
  firstRunState(expect, true);
  CHECK(sameState(stateOf(*fresh), expect));
}

TEST_CASE("§4.7 a version-1 blob loads completely, with Top filters on Original", "[panel][state]") {
  auto a = everythingChanged();
  std::vector<uint8_t> x = blobOf(*a);
  x.erase(x.begin() + kV1Size - 4, x.end() - 4);   // drop the version-2 fields
  x[4] = 1;
  putCrc(x);
  REQUIRE(x.size() == kV1Size);
  CoreState s;
  REQUIRE(decodeState(*toBlob(x), s) == LoadResult::Ok);
  CHECK(s.get(Param::TopFilters) == 0);
  CoreState expect = stateOf(*a);
  expect.set(Param::TopFilters, 0);
  CHECK(sameState(s, expect));
}

TEST_CASE("§4.7 CRC-32 is IEEE 802.3", "[panel][state]") {
  const char* s = "123456789";
  CHECK(crc32(reinterpret_cast<const uint8_t*>(s), 9) == 0xCBF43926u);
  CHECK(crc32(nullptr, 0) == 0u);
}

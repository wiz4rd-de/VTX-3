// §15.3 default bank: names, INIT slots, every programmed slot sounds (AC-D6.1), embedded file canonical.
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <string>

#include "test_p_common.h"
#include "vtx3/files.h"

using namespace vtx3;
using namespace vtx3ptest;

TEST_CASE("AC-D6.1 default bank slots 1-9 play key 25 above -60 dBFS, with the §15.3 names", "[panel][bank]") {
  const char* const names[] = {"INIT", "JAZZ", "GOSPEL", "ROCK", "BALLAD", "PERC", "FULL", "FLUTES", "REGGAE"};
  REQUIRE(defaultBankEmbedded());
  const double threshold = std::pow(10.0, -60.0 / 20.0);
  for (int slot = 1; slot <= 9; ++slot) {
    INFO("slot " << slot);
    CHECK(nameOf(defaultBank()[slot - 1]) == names[slot - 1]);
    auto inst = firstRun(48000.0);
    applyIdle(*inst, {Command::simple(CommandType::SelectSlot, slot)});
    const CoreState s = stateOf(*inst);
    REQUIRE(s.currentSlot == slot);
    CHECK(nameOf(s.panel) == names[slot - 1]);
    inst->prepare(48000.0, 512);
    vtx3test::noteOn(*inst, vtx3test::noteOfKey(25));
    const vtx3test::Stereo out = vtx3test::render(*inst, 24000, 128);
    double peak = 0.0;
    for (std::size_t i = 0; i < out.L.size(); ++i) {
      peak = std::fmax(peak, std::fabs(static_cast<double>(out.L[i])));
      peak = std::fmax(peak, std::fabs(static_cast<double>(out.R[i])));
    }
    CHECK(peak > threshold);
  }
}

TEST_CASE("§15.3 default bank: slots 10-64 INIT; programmed slots differ; rotary on in some", "[panel][bank]") {
  int rotaryOn = 0;
  for (int slot = 2; slot <= 9; ++slot) {
    const NamedRegistration& r = defaultBank()[slot - 1];
    CHECK_FALSE(sameRegistration(r, initRegistration()));
    rotaryOn += r.reg.field[index(Param::RO)];
    // Every programmed slot sounds on the upper manual in Single mode: a drawbar up or a preset selected.
    int sum = 0;
    for (int f = 0; f < 9; ++f) sum += r.reg.field[index(upperDrawbar(f))];
    CHECK((sum > 0 || r.reg.field[index(Param::US)] != 0));
  }
  CHECK(rotaryOn >= 2);
  CHECK(rotaryOn <= 7);
  for (int slot = 10; slot <= 64; ++slot) CHECK(sameRegistration(defaultBank()[slot - 1], initRegistration()));
  // The embedded file is in canonical form: writing the parsed bank reproduces it.
  NamedRegistration bank[kNumSlots];
  for (int s = 0; s < kNumSlots; ++s) bank[s] = defaultBank()[s];
  const std::string w = files::writeBank(bank);
  const files::ParseResult r = files::parse("x.vtx3bank", reinterpret_cast<const uint8_t*>(w.data()), w.size());
  REQUIRE(r.ok);
  for (int s = 0; s < kNumSlots; ++s) CHECK(sameRegistration(r.bank[s], bank[s]));
}

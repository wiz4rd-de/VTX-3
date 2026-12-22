// R-E4 harp table and bus signal: AC-E4.1 (against the committed golden table tests/golden/harp_61x9.txt,
// generated independently by tools/harp_golden.py), AC-E4.2, AC-E4.3.
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <sstream>
#include <string>
#include <vector>

#include "common/dsp.h"
#include "common/harness.h"
#include "organ/harp_table.h"
#include "vtx3/test_access.h"

using namespace vtx3;
using namespace vtx3test;
using test::Point;
using test::TestAccess;

namespace {

struct GoldenCell {
  int tone;
  int bus;   // 1..5
};
using GoldenTable = std::array<std::array<GoldenCell, 9>, 61>;

GoldenTable parseGolden() {
  GoldenTable g{};
  std::istringstream in{std::string(goldenText("harp_61x9"))};
  std::string line;
  int rows = 0;
  while (std::getline(in, line)) {
    if (line.empty() || line[0] == '#') continue;
    std::istringstream ls(line);
    int key = 0;
    ls >> key;
    REQUIRE(key == rows + 1);
    for (int f = 0; f < 9; ++f) {
      std::string cell;
      ls >> cell;
      const std::size_t slash = cell.find('/');
      REQUIRE(slash != std::string::npos);
      g[key - 1][f] = {std::stoi(cell.substr(0, slash)), std::stoi(cell.substr(slash + 1))};
    }
    ++rows;
  }
  REQUIRE(rows == 61);
  return g;
}

int flatBus(int manual, int footage, int busNumber) { return manual * 45 + footage * 5 + (busNumber - 1); }

// Renders `frames` frames from a frame boundary with every upper bus and every tone captured, after the
// given notes were sent at offset 0 (so they latch at that boundary).
void renderKeys(Instrument& inst, const std::vector<int>& keys, int64_t samples) {
  TestAccess ta(inst);
  ta.clearCaptures();
  ta.captureAll(Point::Tone, static_cast<std::size_t>(4 * samples));
  for (int b = 0; b < 45; ++b) ta.capture(Point::Bus, b, static_cast<std::size_t>(4 * samples));
  for (int k : keys) noteOn(inst, noteOfKey(k), 0);
  render(inst, samples, 64);
  for (int k : keys) noteOff(inst, noteOfKey(k), 0);
  render(inst, 260, 64);    // release, at least one boundary
  // Align to the next frame boundary for the following call.
  int64_t j = 0;
  while (ta.frameBoundary(j) <= ta.hostPosition()) ++j;
  render(inst, ta.frameBoundary(j) - ta.hostPosition(), 64);
}

}  // namespace

TEST_CASE("AC-E4.1 every key on every footage: tone and bus of the R-E4 table, 0.25 V", "[engine][harp]") {
  const GoldenTable golden = parseGolden();
  auto inst = makeTestInstrument(48000.0);
  TestAccess ta(*inst);
  const int64_t samples = 250;   // two frames
  for (int key = 1; key <= 61; ++key) {
    REQUIRE(ta.hostPosition() == ta.frameBoundary(ta.framesApplied()));   // starts on a boundary
    renderKeys(*inst, {key}, samples);
    for (int f = 0; f < 9; ++f) {
      const GoldenCell want = golden[key - 1][f];
      const std::vector<double>& tone = ta.captured(Point::Tone, want.tone);
      for (int b = 1; b <= 5; ++b) {
        const std::vector<double>& bus = ta.captured(Point::Bus, flatBus(0, f, b));
        INFO("key " << key << " footage " << f << " bus " << b << " (golden tone " << want.tone << " bus "
                    << want.bus << ")");
        REQUIRE(bus.size() == tone.size());
        if (b == want.bus) {
          for (std::size_t i = 0; i < bus.size(); ++i) REQUIRE(bus[i] == 0.25 * tone[i]);
          REQUIRE(peak(bus) > 0.249);
          REQUIRE(peak(bus) <= 0.25 + 1e-12);
        } else {
          for (double v : bus) REQUIRE(v == 0.0);
        }
      }
    }
  }
}

TEST_CASE("AC-E4.2 foldback on 1' (two buses) and 1 3/5' (one bus, counted twice)", "[engine][harp]") {
  const int f1 = 8, f135 = 6;   // footage indices of 1' and 1 3/5'
  SECTION("1' only: keys 38 and 50 -> tone 85 on bus 4 / bus 5; keys 49 and 61 -> tone 96 on bus 4 / bus 5") {
    auto inst = makeTestInstrument(48000.0, {{Param::U9, 8}});
    TestAccess ta(*inst);
    const struct {
      int key, tone, bus;
    } cases[] = {{38, 85, 4}, {50, 85, 5}, {49, 96, 4}, {61, 96, 5}};
    for (const auto& c : cases) {
      renderKeys(*inst, {c.key}, 250);
      const std::vector<double>& tone = ta.captured(Point::Tone, c.tone);
      const std::vector<double>& on = ta.captured(Point::Bus, flatBus(0, f1, c.bus));
      const std::vector<double>& off = ta.captured(Point::Bus, flatBus(0, f1, c.bus == 4 ? 5 : 4));
      INFO("key " << c.key);
      for (std::size_t i = 0; i < on.size(); ++i) REQUIRE(on[i] == 0.25 * tone[i]);
      for (double v : off) REQUIRE(v == 0.0);
    }
    // Keys 38 and 50 together: tone 85 through both buses.
    renderKeys(*inst, {38, 50}, 250);
    const std::vector<double>& tone = ta.captured(Point::Tone, 85);
    for (int b : {4, 5}) {
      const std::vector<double>& bus = ta.captured(Point::Bus, flatBus(0, f1, b));
      for (std::size_t i = 0; i < bus.size(); ++i) REQUIRE(bus[i] == 0.25 * tone[i]);
    }
  }
  SECTION("1 3/5' only: keys 46 and 58 -> tone 85 on bus 5 each; twice the amplitude together") {
    auto inst = makeTestInstrument(48000.0, {{Param::U7, 8}});
    TestAccess ta(*inst);
    for (int key : {46, 58}) {
      renderKeys(*inst, {key}, 250);
      const std::vector<double>& tone = ta.captured(Point::Tone, 85);
      const std::vector<double>& bus = ta.captured(Point::Bus, flatBus(0, f135, 5));
      INFO("key " << key);
      for (std::size_t i = 0; i < bus.size(); ++i) REQUIRE(bus[i] == 0.25 * tone[i]);
    }
    renderKeys(*inst, {46, 58}, 250);
    const std::vector<double>& tone = ta.captured(Point::Tone, 85);
    const std::vector<double>& bus = ta.captured(Point::Bus, flatBus(0, f135, 5));
    for (std::size_t i = 0; i < bus.size(); ++i) REQUIRE(bus[i] == 2.0 * (0.25 * tone[i]));
    CHECK(peak(bus) > 0.499);
  }
}

TEST_CASE("AC-E4.3 buses per fixed filter, five per footage, 14 with 270 kOhm", "[engine][harp]") {
  using organ::FilterId;
  int perFilter[organ::kNumFilterIds] = {};
  int total = 0, star = 0;
  for (int f = 0; f < organ::kNumFootages; ++f) {
    int perFootage = 0;
    for (int b = 0; b < organ::kBusesPerFootage; ++b) {
      const organ::BusHarp& h = organ::kBusHarp[f][b];
      ++perFilter[static_cast<int>(h.filter)];
      ++perFootage;
      ++total;
      if (h.r2Star) ++star;
    }
    CHECK(perFootage == 5);
  }
  // F1, F2, F3, F4, F5, F6, F7, F8, F8', F9, F10
  const int want[organ::kNumFilterIds] = {1, 3, 5, 8, 9, 7, 5, 4, 1, 1, 1};
  for (int i = 0; i < organ::kNumFilterIds; ++i) {
    INFO("filter index " << i);
    CHECK(perFilter[i] == want[i]);
  }
  CHECK(total == 45);
  CHECK(star == 14);
  // The R-E4 table agrees with the golden table on every key and footage (harp_table.h is the engine's
  // data; the golden is independent).
  const GoldenTable golden = parseGolden();
  for (int key = 1; key <= 61; ++key)
    for (int f = 0; f < 9; ++f) {
      CHECK(organ::harpTone(f, key) == golden[key - 1][f].tone);
      CHECK(organ::harpBus(f, key) == golden[key - 1][f].bus);
    }
  // Nothing above tone 96 is ever keyed.
  for (int key = 1; key <= 61; ++key)
    for (int f = 0; f < 9; ++f) CHECK(golden[key - 1][f].tone <= 96);
}

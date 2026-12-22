// The harp table of R-E4 (key -> tone -> bus, per footage and bus) and the footage-summer table of R-E6,
// as data (SPEC preface: one data file, replaceable without touching logic). All values (R)/(S) except the
// F8' placement (D, R-E4).
#pragma once

#include <cstdint>

#include "organ/constants.h"

namespace vtx3::organ {

constexpr int kNumFootages = 9;     // panel order: 16' 5 1/3' 8' 4' 2 2/3' 2' 1 3/5' 1 1/3' 1'
constexpr int kBusesPerFootage = 5;
constexpr int kNumBuses = kNumFootages * kBusesPerFootage;   // 45 per manual

struct FootageHarp {
  const char* name;      // panel legend of the footage
  int offset;            // o of R-E4: t = k + 11 + o; if t > 96 then t = t - 12
  int firstFoldedKey;    // first key whose tone folds back (t > 96), 0 = none (R-E4 "Keys that fold")
};

constexpr FootageHarp kFootageHarp[kNumFootages] = {
    {"16'", -12, 0},  {"5 1/3'", 7, 0},  {"8'", 0, 0},
    {"4'", 12, 0},    {"2 2/3'", 19, 0}, {"2'", 24, 0},
    {"1 3/5'", 28, 58}, {"1 1/3'", 31, 55}, {"1'", 36, 50},
};

struct BusHarp {
  uint8_t toneLo, toneHi;   // tones carried by the bus (inclusive)
  uint8_t keyLo, keyHi;     // keys allowed on the bus (1..61; 1' buses 4/5 are told apart by key)
  FilterId filter;          // R-E5 fixed filter
  uint32_t rInOhm;          // R-E6 input resistor R_in
  bool r2Star;              // bus marked * in R-E4: R2 = 270 kOhm in its filter A
  const char* chip;         // schematic label (documentation only, not unique, not used by the engine)
};

// kBusHarp[footage][bus - 1]
constexpr BusHarp kBusHarp[kNumFootages][kBusesPerFootage] = {
    // 16'
    {{0, 11, 1, 61, FilterId::F1, 220000, false, "S1"},
     {12, 23, 1, 61, FilterId::F2, 220000, true, "S2"},
     {24, 35, 1, 61, FilterId::F3, 220000, true, "S3"},
     {36, 47, 1, 61, FilterId::F4, 180000, true, "S4"},
     {48, 60, 1, 61, FilterId::F5, 150000, true, "S5"}},
    // 5 1/3'
    {{19, 23, 1, 61, FilterId::F2, 220000, true, "S17"},
     {24, 35, 1, 61, FilterId::F3, 220000, true, "S18"},
     {36, 47, 1, 61, FilterId::F4, 220000, true, "S19"},
     {48, 59, 1, 61, FilterId::F5, 220000, true, "S20"},
     {60, 79, 1, 61, FilterId::F9, 100000, true, "S21'"}},
    // 8'
    {{12, 23, 1, 61, FilterId::F2, 220000, true, "S12"},
     {24, 35, 1, 61, FilterId::F3, 220000, true, "S13"},
     {36, 47, 1, 61, FilterId::F4, 220000, true, "S14"},
     {48, 59, 1, 61, FilterId::F5, 180000, true, "S15"},
     {60, 72, 1, 61, FilterId::F6, 150000, true, "S16"}},
    // 4'
    {{24, 35, 1, 61, FilterId::F3, 220000, false, "S1"},
     {36, 47, 1, 61, FilterId::F4, 220000, false, "S2"},
     {48, 59, 1, 61, FilterId::F5, 220000, false, "S3"},
     {60, 71, 1, 61, FilterId::F6, 220000, false, "S4"},
     {72, 84, 1, 61, FilterId::F7, 220000, false, "S5"}},
    // 2 2/3'
    {{31, 35, 1, 61, FilterId::F3, 220000, false, "S6"},
     {36, 47, 1, 61, FilterId::F4, 220000, false, "S7"},
     {48, 59, 1, 61, FilterId::F5, 220000, false, "S8"},
     {60, 71, 1, 61, FilterId::F6, 180000, false, "S9"},
     {72, 91, 1, 61, FilterId::F10, 200000, false, "S10'"}},
    // 2'  (F8' on bus 5: D, R-E4)
    {{36, 47, 1, 61, FilterId::F4, 220000, false, "S12"},
     {48, 59, 1, 61, FilterId::F5, 220000, false, "S13"},
     {60, 71, 1, 61, FilterId::F6, 220000, false, "S14"},
     {72, 84, 1, 61, FilterId::F7, 220000, false, "S15"},
     {85, 96, 1, 61, FilterId::F8p, 220000, false, "S16"}},
    // 1 3/5'  (folded keys 58..61 share bus 5)
    {{40, 47, 1, 61, FilterId::F4, 220000, false, "S25"},
     {48, 59, 1, 61, FilterId::F5, 270000, false, "S26"},
     {60, 71, 1, 61, FilterId::F6, 220000, false, "S27"},
     {72, 84, 1, 61, FilterId::F7, 220000, false, "S28"},
     {85, 96, 1, 61, FilterId::F8, 180000, false, "S29'"}},
    // 1 1/3'  (folded keys 55..61 share bus 5)
    {{43, 47, 1, 61, FilterId::F4, 220000, false, "S17"},
     {48, 59, 1, 61, FilterId::F5, 220000, false, "S18"},
     {60, 71, 1, 61, FilterId::F6, 220000, false, "S19"},
     {72, 84, 1, 61, FilterId::F7, 220000, false, "S20"},
     {85, 96, 1, 61, FilterId::F8, 220000, false, "S21'"}},
    // 1'  (bus 4: tones 85..96 from keys 38..49; bus 5: tones 85..96 from the folded keys 50..61)
    {{48, 59, 1, 61, FilterId::F5, 220000, false, "S31"},
     {60, 71, 1, 61, FilterId::F6, 220000, false, "S32"},
     {72, 84, 1, 61, FilterId::F7, 220000, false, "S33"},
     {85, 96, 38, 49, FilterId::F8, 220000, false, "S34"},
     {85, 96, 50, 61, FilterId::F8, 200000, false, "S35"}},
};

// R-E4a (D, v1.8), setting "Top filters" on Gentle: bus 5 of 5 1/3' and 2 2/3' split into the two tone groups the
// keyer chip joins (S21 + S23 = S21', S10 + S11 = S10'). Each band has one of the R-E5 filters and its own input
// resistor; the R_in of bus 5 (above) keeps setting the coupling corner of the footage summer.
struct SplitBandHarp {
  int footage;
  uint8_t toneLo, toneHi;
  FilterId filter;
  uint32_t rInOhm;
  bool r2Star;
};
constexpr int kNumSplitBands = 4;
constexpr SplitBandHarp kSplitBands[kNumSplitBands] = {
    {1, 60, 72, FilterId::F6, 200000, true},     // 5 1/3', keys 42..54
    {1, 73, 79, FilterId::F7, 200000, true},     // 5 1/3', keys 55..61
    {4, 72, 84, FilterId::F7, 220000, false},    // 2 2/3', keys 42..54
    {4, 85, 91, FilterId::F8p, 220000, false},   // 2 2/3', keys 55..61
};
constexpr int kSplitFootages[2] = {1, 4};

struct FootageSummer {
  double rfOhm;      // R_f (S)
  double ccFarad;    // C_c (S)
  double cornerHz;   // high-pass corner G / (2 pi C_c), G = sum 1/R_in (C, for reference)
};

// R-E6, indexed by footage.
constexpr FootageSummer kSummers[kNumFootages] = {
    {180e3, 0.15e-6, 27.4},   // 16'
    {160e3, 0.056e-6, 80.1},  // 5 1/3'
    {120e3, 0.082e-6, 50.2},  // 8'
    {120e3, 0.039e-6, 92.7},  // 4'
    {100e3, 0.033e-6, 117.0}, // 2 2/3'
    {120e3, 0.022e-6, 164.0}, // 2'
    {82e3, 0.015e-6, 243.0},  // 1 3/5'
    {120e3, 0.015e-6, 241.0}, // 1 1/3'
    {91e3, 0.01e-6, 369.0},   // 1'
};

// Flat bus index within a manual: footage * 5 + (bus number - 1).
constexpr int busIndex(int footage, int busNumber) { return footage * kBusesPerFootage + (busNumber - 1); }

// The R-E4 formula: tone of key k (1..61) on footage f.
constexpr int harpTone(int footage, int key) {
  const int t = key + 11 + kFootageHarp[footage].offset;
  return t > 96 ? t - 12 : t;
}

// The bus number (1..5) of key k on footage f: the bus whose tone range (and key range) contains it.
constexpr int harpBus(int footage, int key) {
  const int t = harpTone(footage, key);
  for (int b = 0; b < kBusesPerFootage; ++b) {
    const BusHarp& h = kBusHarp[footage][b];
    if (t >= h.toneLo && t <= h.toneHi && key >= h.keyLo && key <= h.keyHi) return b + 1;
  }
  return 0;  // unreachable for a consistent table (checked by AC-E4.x tests)
}

}  // namespace vtx3::organ

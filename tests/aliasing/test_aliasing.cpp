// AC-E1.5: aliasing at the plugin's output, measured with AudioPluginsCore's meter against its limit
// (tmpl_test::aliasingThresholdDb): everything between 0 Hz and Nyquist that is not a harmonic of the note,
// summed and relative to the fundamental.
//
// One key with one drawbar is one tone of the generator, so its spectrum is k x f0 and the meter applies. It
// does not apply to several drawbars (the tones of different divider chains are not harmonics of each other)
// or to the rotary effect (its delay modulation adds sidebands on purpose); both stay off here.
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <tmpl_test/Aliasing.h>
#include <tmpl_test/OfflineRenderer.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "Processor.h"
#include "vtx3/params.h"

using vtx3::Param;

namespace {

constexpr int kNumKeys = 61;

// R-E4: key k with a footage of offset o sounds tone k + 11 + o, an octave lower above tone 96.
constexpr int kFootageOffset[vtx3::kNumDrawbars] = {-12, 7, 0, 12, 19, 24, 28, 31, 36};

// R-E2: tones 85..96 are 2 000 240 Hz / N, every octave below halves them. Written out here, independently of
// the engine's own table.
double toneHz(int tone) {
  constexpr int kDivisors[12] = {451, 426, 402, 379, 358, 338, 319, 301, 284, 268, 253, 239};
  double f = 2000240.0;
  for (; tone < 85; tone += 12) f *= 0.5;
  return f / kDivisors[tone - 85];
}

double fundamentalHz(int key, int footage) {
  const int tone = key + 11 + kFootageOffset[footage];
  return toneHz(tone > 96 ? tone - 12 : tone);
}

struct Settings {
  const char* name;
  int overdrive, bass, treble;
};

tmpl_test::AliasingResult measure(double sampleRate, int key, int footage, const Settings& s) {
  vtx3plug::Processor p(vtx3plug::Processor::Kind::Plugin);
  const auto set = [&p](Param param, int value) {
    tmpl_test::setParameter(p, vtx3::paramInfo(param).key, static_cast<float>(value));
  };
  for (int f = 0; f < vtx3::kNumDrawbars; ++f) set(vtx3::upperDrawbar(f), f == footage ? 8 : 0);
  for (Param param : {Param::US, Param::P4, Param::P3, Param::KC, Param::RO}) set(param, 0);
  set(Param::OD, s.overdrive);
  set(Param::BA, s.bass);
  set(Param::TR, s.treble);
  set(Param::Volume, 127);
  set(Param::Tune, 64);
  return tmpl_test::measureInstrumentAliasing(p, tmpl_test::makeLayout({}, {juce::AudioChannelSet::stereo()}),
                                              sampleRate, 35 + key, 1.0f, tmpl_test::defaultAliasingFftSize, 0.25,
                                              fundamentalHz(key, footage));
}

// The two upper octaves, where aliasing is worst (every divider chain, folded and unfolded keys), and one key
// of each octave below.
std::vector<int> testedKeys() {
  std::vector<int> keys{1, 13, 25};
  for (int k = 38; k <= kNumKeys; ++k) keys.push_back(k);
  return keys;
}

void checkAllNotes(double sampleRate, const Settings& s) {
  // Below 100 Hz the harmonics are so close that the meter's windows around them cover most of the spectrum.
  constexpr double kLowestHz = 100.0;
  int measured = 0;
  for (int footage = 0; footage < vtx3::kNumDrawbars; ++footage) {
    for (int key : testedKeys()) {
      if (fundamentalHz(key, footage) < kLowestHz) continue;
      const auto result = measure(sampleRate, key, footage, s);
      INFO(s.name << ", " << sampleRate << " Hz, footage " << footage + 1 << " of 9, key " << key << ": "
                  << result.describe());
      CHECK(result.aliasingDb < tmpl_test::aliasingThresholdDb);
      ++measured;
    }
  }
  CHECK(measured > 200);
}

constexpr Settings kClean{"overdrive 0", 0, 64, 64};
constexpr Settings kHalf{"overdrive 64", 64, 64, 64};
constexpr Settings kFull{"overdrive 127", 127, 64, 64};
constexpr Settings kFullBoost{"overdrive, bass and treble 127", 127, 127, 127};

}  // namespace

// One test case per rate and setting, so that ctest runs them in parallel.
TEST_CASE("AC-E1.5 no aliasing at 44.1 kHz, overdrive 0", "[aliasing]") { checkAllNotes(44100.0, kClean); }
TEST_CASE("AC-E1.5 no aliasing at 44.1 kHz, overdrive 64", "[aliasing]") { checkAllNotes(44100.0, kHalf); }
TEST_CASE("AC-E1.5 no aliasing at 44.1 kHz, overdrive 127", "[aliasing]") { checkAllNotes(44100.0, kFull); }
TEST_CASE("AC-E1.5 no aliasing at 44.1 kHz, overdrive and tone 127", "[aliasing]") { checkAllNotes(44100.0, kFullBoost); }
TEST_CASE("AC-E1.5 no aliasing at 48 kHz, overdrive 0", "[aliasing]") { checkAllNotes(48000.0, kClean); }
TEST_CASE("AC-E1.5 no aliasing at 48 kHz, overdrive 64", "[aliasing]") { checkAllNotes(48000.0, kHalf); }
TEST_CASE("AC-E1.5 no aliasing at 48 kHz, overdrive 127", "[aliasing]") { checkAllNotes(48000.0, kFull); }
TEST_CASE("AC-E1.5 no aliasing at 48 kHz, overdrive and tone 127", "[aliasing]") { checkAllNotes(48000.0, kFullBoost); }

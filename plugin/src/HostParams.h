// The 32 host parameters of SPEC §4.6: IDs, order, types and display names from the core's parameter table,
// value strings and host text entry from the core's text functions (R-P3). The parameters only carry values
// between the host and the core; Processor keeps them in sync (R-S3).
#pragma once

#include <array>
#include <atomic>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "vcx3/params.h"

namespace vcx3plug {

enum class HostKind { Int, Bool, Choice };

// §4.6 type of host parameter `p` (index 0..31).
HostKind hostKind(vcx3::Param p);

class HostParams {
public:
  // Creates the 32 parameters in §4.6 order; ownership passes to the caller (the AudioProcessor).
  std::vector<std::unique_ptr<juce::RangedAudioParameter>> create();

  juce::RangedAudioParameter& at(int index) const { return *params_[static_cast<std::size_t>(index)]; }

  // The current drawbar law in tenths of a dB per step (the drawbar value strings depend on it).
  void setDrawbarLaw(int tenths) { law_.store(tenths, std::memory_order_relaxed); }
  int drawbarLaw() const { return law_.load(std::memory_order_relaxed); }

  // The stored integer a normalised parameter value stands for, and back.
  int toInt(int index, float normalised) const;
  float toNormalised(int index, int v) const;
  int currentInt(int index) const { return toInt(index, at(index).getValue()); }

  // Value string and host text entry of one parameter (also used by tests).
  juce::String text(int index, int v) const;
  int parse(int index, const juce::String& typed) const;

private:
  std::array<juce::RangedAudioParameter*, vcx3::kNumHostParams> params_{};
  std::atomic<int> law_{30};
};

}  // namespace vcx3plug

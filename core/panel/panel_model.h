// The panel model (§4, R-P2, R-S1, R-S2, F-2 ... F-8, R-M1 controllers): the CoreState and every change to
// it. Runs only on the thread that holds the core (the audio thread at frame boundaries, or idle()).
// Changes are reported through ActionSink: events for the event queue, and key releases for the key scan.
//
// Ownership: the foundation (S0/S1) provides parameter changes, trims, snapshots, state application and
// ConfigurePlatform; slice S6/S7 (Panel agent) owns this file pair and fills slot selection, store, rename,
// copy, file loads, the bank load staging, CC/program-change handling and EDITED rules.
#pragma once

#include <cstdint>

#include "vcx3/command.h"
#include "vcx3/event.h"
#include "vcx3/state.h"

namespace vcx3::panel {

class ActionSink {
public:
  virtual void event(const Event& e) = 0;
  // Releases every hold of the MIDI sources (channels 1..16) on the manuals in manualMask (bit 0 upper,
  // bit 1 lower), effective at the current frame boundary (R-M1 CC120/CC123, receive-channel changes).
  virtual void releaseMidiKeys(unsigned manualMask) = 0;
  // Releases every computer-keyboard hold.
  virtual void releaseKeyboardKeys() = 0;

protected:
  ~ActionSink() = default;
};

class PanelModel {
public:
  PanelModel();

  const CoreState& state() const { return s_; }
  // Incremented whenever a value the engine reads changes (registration fields, global params).
  uint32_t engineVersion() const { return engineVersion_; }
  // Incremented whenever a value saved in state changes (§4.7; drives the snapshot and StateChanged).
  uint32_t savedVersion() const { return savedVersion_; }
  bool keyboardPlayDefault() const { return kbdDefault_; }

  // Every Command except KeyboardNote / ReleaseKeyboardKeys / ReleaseMidiKeys (handled by the instrument).
  void applyCommand(const Command& c, ActionSink& sink);
  // R-M1 controller and program change, already routed: `manual` = 0 upper / 1 lower (for CC120/CC123).
  void applyControlChange(int cc, int value, int manual, ActionSink& sink);
  void applyProgramChange(int program, ActionSink& sink);
  // A loaded (or first-run) state replaces everything saved; Expression is kept. notice: "State was reset."
  void applyState(const CoreState& next, bool notice, ActionSink& sink);
  // prepare(): Expression = 127, the CC64 state = 0 (R-E14).
  void onPrepare(ActionSink& sink);

private:
  bool setParam(Param p, int v, Source src, ActionSink& sink);
  void setEdited(bool edited, ActionSink& sink);
  void emitSnapshot(ActionSink& sink);
  void bump(Param p);

  CoreState s_{};
  uint32_t engineVersion_ = 1;
  uint32_t savedVersion_ = 1;
  bool kbdDefault_ = true;
  bool pristine_ = true;        // untouched first-run state (ConfigurePlatform may still set KeyboardPlay)
  int lastCc64_ = 0;            // R-M1 footswitch: one last-CC64 value for all channels
};

}  // namespace vcx3::panel

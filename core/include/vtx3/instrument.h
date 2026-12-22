// The public API of the core (§9.4). Signatures of the §9.4 members are binding; idle() and
// postFromAudio() are the two additions recorded in DECISIONS.md. Threading rules are in
// docs/ARCHITECTURE.md "Threading and snapshot model".
#pragma once

#include <cstdint>
#include <memory>

#include "vtx3/command.h"
#include "vtx3/event.h"
#include "vtx3/params.h"
#include "vtx3/state.h"

namespace vtx3 {

enum class Mode { Single, Dual };

namespace test { class TestAccess; }

class Instrument {
public:
  explicit Instrument(double hostSampleRate, int maxBlock);   // allocates everything here
  ~Instrument();
  Instrument(const Instrument&) = delete;
  Instrument& operator=(const Instrument&) = delete;

  void prepare(double hostSampleRate, int maxBlock);          // may allocate; not on the audio thread
  bool post(const Command&);                                  // one producer thread
  bool pollEvent(Event&);                                     // one consumer thread
  void midi(const uint8_t* bytes, int len, int sampleOffset); // audio thread
  void render(float* L, float* R, int n);                     // audio thread, no alloc/lock/log
  int  latencySamples() const;
  void saveState(StateBlob&) const;  bool loadState(const StateBlob&);

  // Addition 1 (DECISIONS.md): call from a non-audio thread (the event-consumer timer). While the audio
  // thread is not rendering (never rendered since prepare(), or no render() for 500 ms), applies queued
  // commands and state loads immediately and publishes the snapshot that saveState() returns. Lock-free;
  // returns at once when the audio thread owns the core.
  void idle();

  // Addition 2 (DECISIONS.md): audio thread only, before render() of the block. Enters a command (host
  // parameter changes read in processBlock) without the command queue; it is stamped with the start of the
  // next rendered block, like a queued command. Returns false if the pending-event list is full.
  bool postFromAudio(const Command&);

  struct Impl;

private:
  std::unique_ptr<Impl> impl_;
  friend class test::TestAccess;
};

}  // namespace vtx3

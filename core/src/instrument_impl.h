// Instrument internals (foundation, frozen): queues, the ownership token, the state mailbox and snapshot,
// the pending-input list and the frame loop. Shared by instrument.cpp and test_access.cpp.
// See docs/ARCHITECTURE.md "Threading and snapshot model" and "Event timing".
#pragma once

#include <atomic>
#include <cstdint>
#include <memory>

#include "organ/keyscan.h"
#include "organ/organ.h"
#include "organ/probe.h"
#include "panel/panel_model.h"
#include "src/lockfree.h"
#include "src/midi_parser.h"
#include "vcx3/instrument.h"
#include "vcx3/state_codec.h"

namespace vcx3 {

namespace detail {

// One timestamped input: a MIDI channel message, a command, or a state load.
struct Item {
  enum Kind : uint8_t { None = 0, Midi = 1, Cmd = 2, Load = 3 };
  int64_t pos = 0;        // absolute host sample; takes effect at the first frame boundary >= pos
  Kind kind = None;
  uint8_t midi[3] = {0, 0, 0};
  uint32_t loadSeq = 0;
  Command cmd;
};

// Fixed-capacity list kept in (pos, arrival) order.
class ItemList {
public:
  explicit ItemList(int capacity) : cap_(capacity), items_(new Item[capacity]) {}
  bool empty() const { return count_ == 0; }
  int size() const { return count_; }
  int capacity() const { return cap_; }
  const Item& front() const { return items_[head_]; }
  Item& at(int i) { return items_[head_ + i]; }
  void popFront() {
    ++head_;
    if (--count_ == 0) head_ = 0;
  }
  void clear() { head_ = count_ = 0; }
  // Stable insertion by position (after every item with pos <= it.pos).
  bool insert(const Item& it) {
    if (count_ == cap_) return false;
    if (head_ + count_ == cap_) compact();
    int i = head_ + count_;
    while (i > head_ && items_[i - 1].pos > it.pos) {
      items_[i] = items_[i - 1];
      --i;
    }
    items_[i] = it;
    ++count_;
    return true;
  }
  // Appends in arrival order (staging list: no sorting).
  bool append(const Item& it) {
    if (count_ == cap_) return false;
    if (head_ + count_ == cap_) compact();
    items_[head_ + count_] = it;
    ++count_;
    return true;
  }

private:
  void compact() {
    for (int i = 0; i < count_; ++i) items_[i] = items_[head_ + i];
    head_ = 0;
  }
  int cap_;
  std::unique_ptr<Item[]> items_;
  int head_ = 0;
  int count_ = 0;
};

struct PendingLoad {
  uint32_t seq = 0;
  uint32_t notice = 0;
  CoreState state{};
};

struct Snapshot {
  uint32_t appliedLoadSeq = 0;
  uint32_t reserved = 0;
  CoreState state{};
};

inline bool seqBefore(uint32_t a, uint32_t b) { return static_cast<int32_t>(a - b) < 0; }

}  // namespace detail

struct Instrument::Impl final : panel::ActionSink {
  static constexpr int kCommandQueueSize = 1024;
  static constexpr int kEventQueueSize = 4096;
  static constexpr int kPendingSize = 4096;
  static constexpr int kStagingSize = 4096;
  static constexpr int kMaxForces = 64;
  static constexpr int64_t kIdleAfterNs = 500'000'000;   // idle(): no render() for 500 ms
  enum Owner : int { kFree = 0, kAudio = 1, kOther = 2 };

  Impl();

  // --- ownership token ---
  bool tryAcquire(int who) {
    int expected = kFree;
    return owner.compare_exchange_strong(expected, who, std::memory_order_acquire, std::memory_order_relaxed);
  }
  void release() { owner.store(kFree, std::memory_order_release); }
  void acquireBlocking();

  // --- ActionSink ---
  void event(const Event& e) override { pushEvent(e); }
  void releaseMidiKeys(unsigned manualMask) override { keys.releaseSources(organ::KeyScan::kMidiSourceMask, manualMask); }
  void releaseKeyboardKeys() override { keys.releaseSources(organ::KeyScan::kKeyboardSourceMask, 3u); }

  // --- token holder ---
  void pushEvent(const Event& e);
  void mergeStaging();
  void drainInputs(int64_t stamp);
  void applyDue(int64_t boundary);
  void applyAll();
  void applyItem(const detail::Item& it);
  void dispatchMidi(const uint8_t m[3]);
  void publish();
  void refreshParams();
  void frameBoundary(bool own);
  int64_t boundary(int64_t j) const {
    return (j * organ::kFrameNum * static_cast<int64_t>(hostRate) + (organ::kFrameDen - 1)) / organ::kFrameDen;
  }
  bool idleAllowed();

  // configuration
  int hostRate = 48000;
  int maxBlock = 512;

  // threads
  std::atomic<int> owner{kFree};
  detail::SpscQueue<Command> commands{kCommandQueueSize};
  detail::SpscQueue<Event> events{kEventQueueSize};
  std::atomic<uint32_t> seqCounter{0};
  std::atomic<bool> kbdDefault{true};
  detail::Seqlock<detail::PendingLoad> mailbox;
  std::atomic<uint32_t> loadPublished{0};
  detail::PendingLoad loaderScratch;          // loadState() caller only
  detail::Seqlock<detail::Snapshot> snapshot;
  std::atomic<uint64_t> renderCount{0};
  std::atomic<uint64_t> idleSeenCount{~uint64_t{0}};
  std::atomic<int64_t> idleSeenNs{0};

  // token holder state
  panel::PanelModel panel;
  detail::ItemList pending{kPendingSize};
  bool eventsLost = false;
  uint32_t lastTakenLoad = 0;
  uint32_t appliedLoadSeq = 0;
  detail::PendingLoad takeScratch;
  CoreState loadSlot{};
  bool loadSlotNotice = false;
  bool published = false;
  uint32_t publishedSavedVersion = 0;
  uint32_t publishedLoadSeq = 0;
  detail::Snapshot publishScratch;

  // audio-thread state (also touched by prepare(), with the audio thread stopped)
  organ::Organ organ;
  organ::KeyScan keys;
  organ::EngineParams params;
  uint32_t paramsVersion = 0;
  int engineMode = 0;
  detail::MidiParser parser;
  detail::ItemList staging{kStagingSize};    // midi() / postFromAudio(): audio thread only
  int64_t hostPos = 0;
  int64_t frameIndex = 0;
  int64_t nextBoundary = 0;
  organ::FrameCtx ctx;
  organ::LatchResult latch;

  // test interface state
  int64_t anyKeyTriggers = 0;
  int64_t keyDownTriggers = 0;
  int64_t lastAnyKeyFrame = -1;
  int64_t lastKeyDownFrame = -1;
  struct Force {
    int64_t frame;
    int manual;
    bool on;
    organ::KeyMask mask;
  };
  Force forces[kMaxForces];
  int forceCount = 0;
  bool forceOn[2] = {false, false};
  organ::KeyMask forced[2] = {0, 0};
#if VCX3_TEST_BUILD
  std::unique_ptr<organ::Probe> probe;
#endif
};

}  // namespace vcx3

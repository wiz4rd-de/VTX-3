// vtx3::Instrument: queues, event scheduling at frame boundaries (R-E1), MIDI notes and routing (R-M1),
// the frame loop, the state mailbox and snapshot. See docs/ARCHITECTURE.md.
#include "vtx3/instrument.h"

#include <chrono>
#include <thread>

#include "organ/dmath.h"
#include "src/instrument_impl.h"
#include "vtx3/rt_check.h"

namespace vtx3 {

using detail::Item;

namespace {

organ::EngineParams paramsFrom(const CoreState& s) {
  organ::EngineParams p;
  for (int i = 0; i < kNumParams; ++i) p.v[i] = static_cast<int16_t>(s.get(paramAt(i)));
  return p;
}

int64_t steadyNs() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

int roundRate(double fs) {
  if (!(fs > 0.0)) return 48000;
  int64_t r = vtx3::dmath::lround(fs);
  if (r < 8000) r = 8000;
  if (r > 768000) r = 768000;
  return static_cast<int>(r);
}

}  // namespace

Instrument::Impl::Impl() {
#if VTX3_TEST_BUILD
  probe.reset(new organ::Probe());
  organ.attachProbe(probe.get());
#endif
}

void Instrument::Impl::acquireBlocking() {
  while (!tryAcquire(kOther)) std::this_thread::yield();
}

// The last slot of the event queue is reserved for the EventsLost marker, so a consumer that drains an
// overflowed queue always finds the marker after the last delivered event.
void Instrument::Impl::pushEvent(const Event& e) {
  Event lost;
  lost.type = EventType::EventsLost;
  if (eventsLost) {
    if (!events.push(lost)) return;
    eventsLost = false;
  }
  if (events.push(e, 1)) return;
  if (!events.push(lost)) eventsLost = true;
}

void Instrument::Impl::mergeStaging() {
  while (!staging.empty() && pending.insert(staging.front())) staging.popFront();
}

void Instrument::Impl::drainInputs(int64_t stamp) {
  bool haveLoad = false;
  uint32_t loadSeq = 0;
  const uint32_t pub = loadPublished.load(std::memory_order_acquire);
  if (pub != lastTakenLoad && pending.size() < pending.capacity() && mailbox.tryLoad(takeScratch)) {
    // A newer load supersedes one that is still pending.
    for (int i = 0; i < pending.size(); ++i)
      if (pending.at(i).kind == Item::Load) pending.at(i).kind = Item::None;
    loadSlot = takeScratch.state;
    loadSlotNotice = takeScratch.notice != 0;
    lastTakenLoad = takeScratch.seq;
    loadSeq = takeScratch.seq;
    haveLoad = true;
  }
  Item it;
  it.pos = stamp;
  Command c;
  while (pending.size() + 1 < pending.capacity() && commands.front(c)) {
    if (haveLoad && detail::seqBefore(loadSeq, c.seq)) {
      Item ld;
      ld.pos = stamp;
      ld.kind = Item::Load;
      ld.loadSeq = loadSeq;
      pending.insert(ld);
      haveLoad = false;
    }
    it.kind = Item::Cmd;
    it.cmd = c;
    pending.insert(it);
    commands.popFront();
  }
  if (haveLoad) {
    Item ld;
    ld.pos = stamp;
    ld.kind = Item::Load;
    ld.loadSeq = loadSeq;
    pending.insert(ld);
  }
}

void Instrument::Impl::applyItem(const Item& it) {
  switch (it.kind) {
    case Item::Midi:
      dispatchMidi(it.midi);
      break;
    case Item::Cmd: {
      const Command& c = it.cmd;
      switch (c.type) {
        case CommandType::KeyboardNote:
          if (c.value >= organ::kLowestNote && c.value <= organ::kHighestNote) {
            const int key = c.value - (organ::kLowestNote - 1);
            if (c.value2 != 0) keys.press(organ::kKeyboardSource, 0, key);
            else keys.release(organ::kKeyboardSource, key);
          }
          break;
        case CommandType::ReleaseKeyboardKeys:
          releaseKeyboardKeys();
          break;
        case CommandType::ReleaseMidiKeys:
          releaseMidiKeys(3u);
          break;
        default:
          panel.applyCommand(c, *this);
          break;
      }
      break;
    }
    case Item::Load:
      panel.applyState(loadSlot, loadSlotNotice, *this);
      appliedLoadSeq = it.loadSeq;
      break;
    case Item::None:
      break;
  }
}

// R-M1 notes and routing; controllers and program changes go to the panel model.
void Instrument::Impl::dispatchMidi(const uint8_t m[3]) {
  const int type = m[0] & 0xF0;
  const int source = m[0] & 0x0F;        // channel 1..16 = source 0..15
  const int channel = source + 1;
  const bool noteOff = type == 0x80 || (type == 0x90 && m[2] == 0);
  if (noteOff) {
    // A note-off releases its channel's hold on whichever manual holds the key, regardless of routing.
    if (m[1] >= organ::kLowestNote && m[1] <= organ::kHighestNote) keys.release(source, m[1] - (organ::kLowestNote - 1));
    return;
  }
  const CoreState& s = panel.state();
  int manual = -1;
  if (s.get(Param::Mode) == 1 && channel == s.get(Param::LowerChannel)) manual = 1;
  else if (s.get(Param::UpperChannel) == kChannelAll || s.get(Param::UpperChannel) == channel) manual = 0;
  if (manual < 0) return;                // on no accepted channel
  switch (type) {
    case 0x90:
      if (m[1] >= organ::kLowestNote && m[1] <= organ::kHighestNote)
        keys.press(source, manual, m[1] - (organ::kLowestNote - 1));
      break;
    case 0xB0:
      panel.applyControlChange(m[1], m[2], manual, *this);
      break;
    case 0xC0:
      panel.applyProgramChange(m[1], *this);
      break;
    default:
      break;                             // poly/channel aftertouch, pitch bend: ignored
  }
}

void Instrument::Impl::applyDue(int64_t b) {
  while (!pending.empty() && pending.front().pos <= b) {
    const Item it = pending.front();
    pending.popFront();
    applyItem(it);
  }
}

void Instrument::Impl::applyAll() {
  while (!pending.empty()) {
    const Item it = pending.front();
    pending.popFront();
    applyItem(it);
  }
}

void Instrument::Impl::publish() {
  const uint32_t sv = panel.savedVersion();
  if (published && sv == publishedSavedVersion && appliedLoadSeq == publishedLoadSeq) return;
  publishScratch.appliedLoadSeq = appliedLoadSeq;
  publishScratch.state = panel.state();
  snapshot.store(publishScratch);
  if (published && sv != publishedSavedVersion) {
    Event e;
    e.type = EventType::StateChanged;
    pushEvent(e);
  }
  published = true;
  publishedSavedVersion = sv;
  publishedLoadSeq = appliedLoadSeq;
}

void Instrument::Impl::refreshParams() {
  if (panel.engineVersion() == paramsVersion) return;
  params = paramsFrom(panel.state());
  paramsVersion = panel.engineVersion();
}

void Instrument::Impl::frameBoundary(bool own) {
  const int64_t j = frameIndex;
  ctx.frame = j;
  ctx.hostSample = nextBoundary;
  ctx.denorm = organ::denormFor(j);
  if (!own) {
    // Another thread holds the core (idle() racing with an audio restart): it may be changing key holds and
    // the panel model, so this boundary latches nothing new and applies nothing; inputs wait for the next
    // boundary that this thread owns.
    latch.changed[0] = latch.changed[1] = false;
    latch.newlyDown[0] = latch.newlyDown[1] = 0;
    latch.anyKeyTrigger = latch.keyDownTrigger = false;
    ctx.anyKeyTrigger = ctx.keyDownTrigger = false;
    organ.frame(params, latch, ctx);
    ++frameIndex;
    nextBoundary = boundary(frameIndex);
    return;
  }
  applyDue(nextBoundary);
  refreshParams();
  const int mode = params.get(Param::Mode);
  if (mode != engineMode) {
    if (engineMode == 1 && mode == 0) keys.releaseManual(1);   // F-6: Dual -> Single releases lower keys
    engineMode = mode;
  }
  // Test interface: forced key states from this frame on.
  int keep = 0;
  for (int i = 0; i < forceCount; ++i) {
    if (forces[i].frame <= j) {
      forceOn[forces[i].manual] = forces[i].on;
      forced[forces[i].manual] = forces[i].mask;
    } else {
      forces[keep++] = forces[i];
    }
  }
  forceCount = keep;
  keys.latch(latch, forceOn, forced);
  ctx.anyKeyTrigger = latch.anyKeyTrigger;
  ctx.keyDownTrigger = latch.keyDownTrigger;
  if (latch.anyKeyTrigger) {
    ++anyKeyTriggers;
    lastAnyKeyFrame = j;
  }
  if (latch.keyDownTrigger) {
    ++keyDownTriggers;
    lastKeyDownFrame = j;
  }
  organ.frame(params, latch, ctx);
  ++frameIndex;
  nextBoundary = boundary(frameIndex);
}

bool Instrument::Impl::idleAllowed() {
  const uint64_t c = renderCount.load(std::memory_order_acquire);
  if (c == 0) return true;   // never rendered since prepare()
  const int64_t now = steadyNs();
  if (c != idleSeenCount.load(std::memory_order_relaxed)) {
    idleSeenCount.store(c, std::memory_order_relaxed);
    idleSeenNs.store(now, std::memory_order_relaxed);
    return false;
  }
  return now - idleSeenNs.load(std::memory_order_relaxed) >= kIdleAfterNs;
}

// ---------------------------------------------------------------------------------------------------------

Instrument::Instrument(double hostSampleRate, int maxBlock) : impl_(new Impl()) { prepare(hostSampleRate, maxBlock); }

Instrument::~Instrument() = default;

void Instrument::prepare(double hostSampleRate, int maxBlock) {
  Impl& m = *impl_;
  m.acquireBlocking();
  // Inputs that arrived before prepare() still take effect (their timeline ends here).
  m.mergeStaging();
  m.applyAll();
  m.staging.clear();
  m.hostRate = roundRate(hostSampleRate);
  m.maxBlock = maxBlock > 0 ? maxBlock : 512;
  m.organ.prepare(m.hostRate);
  m.keys.reset();
  m.parser.reset();
  m.forceCount = 0;
  m.forceOn[0] = m.forceOn[1] = false;
  m.forced[0] = m.forced[1] = 0;
  m.hostPos = 0;
  m.frameIndex = 0;
  m.nextBoundary = 0;
  m.anyKeyTriggers = m.keyDownTriggers = 0;
  m.lastAnyKeyFrame = m.lastKeyDownFrame = -1;
  m.panel.onPrepare(m);
  m.params = paramsFrom(m.panel.state());
  m.paramsVersion = m.panel.engineVersion();
  m.engineMode = m.params.get(Param::Mode);
  m.organ.reset(m.params);
  m.ctx = organ::FrameCtx{};
  m.latch = organ::LatchResult{};
  m.renderCount.store(0, std::memory_order_release);
  m.idleSeenCount.store(~uint64_t{0}, std::memory_order_relaxed);
  m.publish();
  m.release();
}

bool Instrument::post(const Command& c) {
  Impl& m = *impl_;
  Command x = c;
  x.seq = m.seqCounter.fetch_add(1, std::memory_order_relaxed) + 1;
  if (x.type == CommandType::ConfigurePlatform) m.kbdDefault.store(x.value != 0, std::memory_order_relaxed);
  return m.commands.push(x);
}

bool Instrument::pollEvent(Event& e) { return impl_->events.pop(e); }

void Instrument::midi(const uint8_t* bytes, int len, int sampleOffset) {
  [[maybe_unused]] const rt::RealtimeScope realtime;   // AC-E14.2: counted in test builds
  if (bytes == nullptr || len <= 0) return;
  Impl& m = *impl_;
  const int64_t pos = m.hostPos + (sampleOffset > 0 ? sampleOffset : 0);
  m.parser.feed(bytes, len, [&](const detail::MidiMessage& msg) {
    Item it;
    it.pos = pos;
    it.kind = Item::Midi;
    it.midi[0] = msg.status;
    it.midi[1] = msg.d1;
    it.midi[2] = msg.d2;
    m.staging.append(it);   // full staging list: the message is dropped
  });
}

bool Instrument::postFromAudio(const Command& c) {
  [[maybe_unused]] const rt::RealtimeScope realtime;
  Impl& m = *impl_;
  Item it;
  it.pos = m.hostPos;
  it.kind = Item::Cmd;
  it.cmd = c;
  return m.staging.append(it);
}

void Instrument::render(float* L, float* R, int n) {
  [[maybe_unused]] const rt::RealtimeScope realtime;
  if (n <= 0 || L == nullptr) return;
  Impl& m = *impl_;
  m.renderCount.fetch_add(1, std::memory_order_acq_rel);
  const bool own = m.tryAcquire(Impl::kAudio);
  if (own) {
    m.mergeStaging();
    m.drainInputs(m.hostPos);
  }
  int64_t pos = m.hostPos;
  const int64_t end = pos + n;
  int off = 0;
  while (pos < end) {
    if (pos == m.nextBoundary) {
      m.frameBoundary(own);
      continue;
    }
    const int64_t segEnd = end < m.nextBoundary ? end : m.nextBoundary;
    const int seg = static_cast<int>(segEnd - pos);
    m.organ.render(L + off, R != nullptr ? R + off : nullptr, seg, m.ctx);
    pos = segEnd;
    off += seg;
  }
  m.hostPos = end;
  if (own) {
    m.publish();
    m.release();
  }
}

int Instrument::latencySamples() const { return impl_->organ.latencySamples(); }

void Instrument::saveState(StateBlob& blob) const {
  const Impl& m = *impl_;
  std::unique_ptr<detail::Snapshot> snap(new detail::Snapshot());
  m.snapshot.load(*snap);
  const uint32_t pub = m.loadPublished.load(std::memory_order_acquire);
  if (detail::seqBefore(snap->appliedLoadSeq, pub)) {
    // A load that the core has not applied yet is the latest state.
    std::unique_ptr<detail::PendingLoad> pl(new detail::PendingLoad());
    m.mailbox.load(*pl);
    if (detail::seqBefore(snap->appliedLoadSeq, pl->seq)) {
      encodeState(pl->state, blob);
      return;
    }
  }
  encodeState(snap->state, blob);
}

bool Instrument::loadState(const StateBlob& blob) {
  Impl& m = *impl_;
  detail::PendingLoad& pl = m.loaderScratch;
  const LoadResult r = decodeState(blob, pl.state);
  if (r == LoadResult::Empty || r == LoadResult::Corrupt) firstRunState(pl.state, m.kbdDefault.load(std::memory_order_relaxed));
  pl.notice = (r == LoadResult::Corrupt) ? 1u : 0u;
  pl.seq = m.seqCounter.fetch_add(1, std::memory_order_relaxed) + 1;
  m.mailbox.store(pl);
  m.loadPublished.store(pl.seq, std::memory_order_release);
  idle();
  return r != LoadResult::Corrupt;
}

void Instrument::idle() {
  Impl& m = *impl_;
  if (!m.idleAllowed()) return;
  if (!m.tryAcquire(Impl::kOther)) return;
  // The audio timeline is not advancing: everything pending is due now.
  m.applyAll();
  for (int guard = 0; guard < 64; ++guard) {
    m.drainInputs(m.hostPos);
    if (m.pending.empty()) break;
    m.applyAll();
  }
  m.publish();
  m.release();
}

}  // namespace vtx3

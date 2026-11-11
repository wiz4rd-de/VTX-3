// The web platform layer (§15.2, §5.6, R-E1 "Web", docs/ARCHITECTURE.md §4 "Platform duties").
//
// One WebAssembly module in shared memory runs on two threads:
//   - The page's main thread holds the producer, consumer and host roles of the Instrument: it constructs the
//     Instrument, loads and saves the state blob (IndexedDB is a main-thread API), runs the UI bridge codec
//     (vcx3::Bridge) and polls events at up to 60 Hz (web/page/vcx3-web-engine.js calls vcx3_web_tick()).
//   - The browser's audio rendering thread runs a Wasm Audio Worklet (emscripten -sAUDIO_WORKLET) on the same
//     memory and only calls Instrument::midi() and Instrument::render(), once per 128-frame render quantum.
// Web MIDI bytes arrive on the main thread and reach the audio thread through a lock-free single-producer /
// single-consumer ring in shared memory, stamped with the context frame at which they take effect.
#include <emscripten/emscripten.h>
#include <emscripten/webaudio.h>
#include <malloc.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>
#include <string>
#include <string_view>

#include "vcx3/bridge.h"
#include "vcx3/command.h"
#include "vcx3/event.h"
#include "vcx3/instrument.h"
#include "vcx3/state.h"
#include "vcx3/text.h"

// --- JavaScript side (web/page/vcx3-web-engine.js passes these callbacks to the module factory) -----------

// Main thread: one bridge message (a JSON object, or a batch of them, as UTF-8) to the UI. Web exports arrive
// here too: the bridge sends {"t":"download",...} itself (§5.4: exports are downloads).
EM_JS(void, vcx3_js_send, (const char* json, int len), { Module["vcx3Send"](UTF8ToString(json, len)); });
// Main thread: the audio worklet node is running (its handle) or could not be created (0).
EM_JS(void, vcx3_js_audio_ready, (int node), { Module["vcx3AudioReady"](node); });
// Audio thread: AudioWorkletGlobalScope.currentFrame, the context frame of the current render quantum.
EM_JS(double, vcx3_js_current_frame, (), { return currentFrame; });

namespace {

using vcx3::Command;
using vcx3::CommandType;
using vcx3::Event;
using vcx3::EventType;

constexpr int kQuantum = 128;                    // Web Audio 1.0 render quantum: the Instrument's maxBlock
constexpr uint32_t kAudioStackBytes = 256 * 1024;  // the audio worklet thread's stack
constexpr const char* kProcessorName = "vcx3";

constexpr const char* kStatusNotSaved = "Changes will not be saved in this browser.";  // F-7, §5.3
constexpr const char* kStatusNoAudio = "No audio output available.";                    // §5.6, §5.3

// One piece of a Web MIDI message. Messages longer than kBytes (SysEx) travel as several consecutive pieces
// with the same frame; the core's parser keeps its state across midi() calls (R-M2). A piece with len 0 is a
// release marker: "release every MIDI-held key" (an input disappeared, R-M1), kept in stream order so that it
// can never overtake a note-on queued before it.
struct MidiPiece {
  int64_t frame;   // context frame at which the bytes take effect
  uint8_t len;     // 1..kBytes; 0 = release marker
  static constexpr int kBytes = 7;
  uint8_t bytes[kBytes];
};

// Lock-free SPSC ring: main thread pushes, audio thread pops. No allocation after construction.
class MidiRing {
public:
  static constexpr uint32_t kCapacity = 4096;  // power of two

  bool push(const MidiPiece& p) {
    const uint32_t h = head_.load(std::memory_order_relaxed);
    if (h - tail_.load(std::memory_order_acquire) >= kCapacity) return false;
    slots_[h & (kCapacity - 1)] = p;
    head_.store(h + 1, std::memory_order_release);
    return true;
  }
  const MidiPiece* front() const {
    const uint32_t t = tail_.load(std::memory_order_relaxed);
    if (t == head_.load(std::memory_order_acquire)) return nullptr;
    return &slots_[t & (kCapacity - 1)];
  }
  void pop() { tail_.store(tail_.load(std::memory_order_relaxed) + 1, std::memory_order_release); }

private:
  MidiPiece slots_[kCapacity];
  alignas(64) std::atomic<uint32_t> head_{0};
  alignas(64) std::atomic<uint32_t> tail_{0};
};

class WebHost final : public vcx3::BridgeHost {
public:
  void sendToUi(std::string_view json) override { vcx3_js_send(json.data(), static_cast<int>(json.size())); }
  // Desktop only (bridge.h): on the web the bridge answers an export with a `download` message itself.
  void saveFile(const std::string&, const std::string&) override {}
};

struct Web {
  explicit Web(double sampleRate) : instrument(sampleRate, kQuantum), bridge(instrument, vcx3::Platform::Web, host) {}

  WebHost host;
  vcx3::Instrument instrument;
  vcx3::Bridge bridge;
  MidiRing midi;
  int64_t lastMidiFrame = 0;     // main thread: pieces are pushed with non-decreasing frames
  bool releaseMidiPending = false;
  vcx3::StateBlob blob;          // main thread: load/save scratch (64 KiB, never on a stack)
  uint8_t midiBytes[1024];       // main thread: the bytes of one Web MIDI message, written by JavaScript
};

Web* g_web = nullptr;

// --- Audio thread ------------------------------------------------------------------------------------------

bool processQuantum(int, const AudioSampleFrame*, int numOutputs, AudioSampleFrame* outputs, int,
                    const AudioParamFrame*, void* user) {
  Web& w = *static_cast<Web*>(user);
  if (numOutputs < 1 || outputs[0].numberOfChannels < 1) return true;
  const int n = outputs[0].samplesPerChannel;
  float* left = outputs[0].data;
  float* right = outputs[0].numberOfChannels > 1 ? left + n : nullptr;
  // MIDI due in this quantum, with its sample offset (late pieces at offset 0).
  const int64_t start = static_cast<int64_t>(vcx3_js_current_frame());
  while (const MidiPiece* p = w.midi.front()) {
    if (p->len == 0) {
      // Release marker: applied at the start of a block that no earlier piece falls into (postFromAudio stamps
      // the block start), so every note queued before it is down first. A full list: retry next quantum.
      if (p->frame > start || !w.instrument.postFromAudio(Command::simple(CommandType::ReleaseMidiKeys))) break;
      w.midi.pop();
      continue;
    }
    if (p->frame >= start + n) break;
    w.instrument.midi(p->bytes, p->len, p->frame > start ? static_cast<int>(p->frame - start) : 0);
    w.midi.pop();
  }
  w.instrument.render(left, right, n);
  return true;
}

// --- Audio start-up (main thread callbacks) ---------------------------------------------------------------

void onProcessorCreated(EMSCRIPTEN_WEBAUDIO_T context, bool ok, void* user) {
  if (!ok) {
    vcx3_js_audio_ready(0);
    return;
  }
  int channels[1] = {2};
  EmscriptenAudioWorkletNodeCreateOptions options{};
  options.numberOfInputs = 0;
  options.numberOfOutputs = 1;
  options.outputChannelCounts = channels;
  const EMSCRIPTEN_WEBAUDIO_T node =
      emscripten_create_wasm_audio_worklet_node(context, kProcessorName, &options, &processQuantum, user);
  emscripten_audio_node_connect(node, context, 0, 0);
  vcx3_js_audio_ready(node);
}

void onWorkletThreadStarted(EMSCRIPTEN_WEBAUDIO_T context, bool ok, void* user) {
  if (!ok) {
    vcx3_js_audio_ready(0);
    return;
  }
  WebAudioWorkletProcessorCreateOptions options{};
  options.name = kProcessorName;
  emscripten_create_wasm_audio_worklet_processor_async(context, &options, &onProcessorCreated, user);
}

}  // namespace

// --- Exports for the page (main thread only) ---------------------------------------------------------------

extern "C" {

// Constructs the Instrument at the context's rate (48 kHz when no context exists) and the web bridge; posts
// ConfigurePlatform (§4.4: computer keyboard play on by default on the web) before the first loadState.
EMSCRIPTEN_KEEPALIVE int vcx3_web_init(double sampleRate) {
  if (g_web != nullptr) return 1;
  g_web = new (std::nothrow) Web(sampleRate);
  if (g_web == nullptr) return 0;
  g_web->instrument.post(Command::simple(CommandType::ConfigurePlatform, 1, 0, vcx3::Source::Platform));
  return 1;
}

// The state blob buffer (StateBlob::kCapacity bytes) used by vcx3_web_load_state / vcx3_web_save_state.
EMSCRIPTEN_KEEPALIVE uint8_t* vcx3_web_state_data() { return g_web->blob.data; }
EMSCRIPTEN_KEEPALIVE int vcx3_web_state_capacity() { return static_cast<int>(vcx3::StateBlob::kCapacity); }

// Loads the first `size` bytes of the state buffer (§4.7, R-D3). A stored blob longer than the buffer was cut
// by the page; its CRC then fails and the core resets with the notice. Returns 0 for a corrupt blob.
EMSCRIPTEN_KEEPALIVE int vcx3_web_load_state(int size) {
  Web& w = *g_web;
  const int cap = static_cast<int>(vcx3::StateBlob::kCapacity);
  w.blob.size = static_cast<uint32_t>(size < 0 ? 0 : (size > cap ? cap : size));
  return w.instrument.loadState(w.blob) ? 1 : 0;
}

// Encodes the current state into the state buffer and returns its size.
EMSCRIPTEN_KEEPALIVE int vcx3_web_save_state() {
  Web& w = *g_web;
  w.instrument.saveState(w.blob);
  return static_cast<int>(w.blob.size);
}

// One UI message (UTF-8 JSON, docs/ARCHITECTURE.md §12) for the bridge codec.
EMSCRIPTEN_KEEPALIVE void vcx3_web_ui_message(const char* json, int len) {
  g_web->bridge.handleUiMessage(std::string_view(json, len > 0 ? static_cast<std::size_t>(len) : 0));
}

// The 60 Hz pump: applies pending input while no audio renders (Instrument::idle), feeds every polled event
// to the bridge and flushes it (one UI message or one batch per tick, R-S3). Returns bit 0 = a saved value
// changed (F-7 schedule).
EMSCRIPTEN_KEEPALIVE int vcx3_web_tick() {
  Web& w = *g_web;
  if (w.releaseMidiPending && w.instrument.post(Command::simple(CommandType::ReleaseMidiKeys)))
    w.releaseMidiPending = false;
  w.instrument.idle();
  int flags = 0;
  Event e;
  while (w.instrument.pollEvent(e)) {
    if (e.type == EventType::StateChanged) flags |= 1;
    w.bridge.handleEvent(e);
  }
  w.bridge.flush();
  return flags;
}

// R-M1: a MIDI input disappeared (or was unchecked): release every MIDI-held key on both manuals. While audio
// runs the release travels in the MIDI ring behind every message already queued (`audioRunning` 1); without
// audio nothing is queued there and the command goes through the command queue (applied by idle()).
EMSCRIPTEN_KEEPALIVE void vcx3_web_release_midi_keys(int audioRunning) {
  Web& w = *g_web;
  if (audioRunning != 0) {
    MidiPiece p{};
    p.frame = w.lastMidiFrame;
    p.len = 0;
    if (w.midi.push(p)) return;
  }
  if (!w.instrument.post(Command::simple(CommandType::ReleaseMidiKeys))) w.releaseMidiPending = true;
}

// Status messages of §5.3: kind 0 "Changes will not be saved in this browser.", 1 "No audio output available."
EMSCRIPTEN_KEEPALIVE void vcx3_web_set_status(int kind, int active) {
  Web& w = *g_web;
  if (kind == 0) w.bridge.setStatus(vcx3::StatusKind::NotSavedInBrowser, active != 0, kStatusNotSaved);
  if (kind == 1) w.bridge.setStatus(vcx3::StatusKind::NoAudioOutput, active != 0, kStatusNoAudio);
}

// §5.3 notice "Could not save state: <reason>" with the browser's error text, raised once when saving starts
// failing (F-7).
EMSCRIPTEN_KEEPALIVE void vcx3_web_save_failed(const char* reason, int len) {
  g_web->bridge.notice(vcx3::text::couldNotSaveState(std::string_view(reason, len > 0 ? static_cast<std::size_t>(len) : 0)));
}

// The buffer for one Web MIDI message (sizeof Web::midiBytes bytes).
EMSCRIPTEN_KEEPALIVE uint8_t* vcx3_web_midi_data() { return g_web->midiBytes; }
EMSCRIPTEN_KEEPALIVE int vcx3_web_midi_capacity() { return static_cast<int>(sizeof g_web->midiBytes); }

// Queues `len` bytes of the MIDI buffer for the audio thread at context frame `frame` (R-E1: the core applies
// them at the first frame boundary at or after block start + offset). Frames never go backwards, so the
// order of the stream is kept. Returns 0 when the ring is full (the message is dropped).
EMSCRIPTEN_KEEPALIVE int vcx3_web_midi(double frame, int len) {
  Web& w = *g_web;
  int64_t f = static_cast<int64_t>(frame);
  if (f < w.lastMidiFrame) f = w.lastMidiFrame;
  w.lastMidiFrame = f;
  const int total = len < 0 ? 0 : (len > static_cast<int>(sizeof w.midiBytes) ? static_cast<int>(sizeof w.midiBytes) : len);
  for (int off = 0; off < total; off += MidiPiece::kBytes) {
    MidiPiece p{};
    p.frame = f;
    p.len = static_cast<uint8_t>(total - off < MidiPiece::kBytes ? total - off : MidiPiece::kBytes);
    std::memcpy(p.bytes, w.midiBytes + off, p.len);
    if (!w.midi.push(p)) return 0;
  }
  return 1;
}

// Starts the Wasm Audio Worklet thread on the registered AudioContext `context`, then creates the "vcx3"
// processor and its node (no inputs, one stereo output) connected to the destination. Reports through
// vcx3_js_audio_ready(). The context stays suspended until the start gesture resumes it (§5.6).
EMSCRIPTEN_KEEPALIVE void vcx3_web_start_audio(EMSCRIPTEN_WEBAUDIO_T context) {
  void* stack = memalign(16, kAudioStackBytes);
  if (stack == nullptr) {
    vcx3_js_audio_ready(0);
    return;
  }
  emscripten_start_wasm_audio_worklet_thread_async(context, stack, kAudioStackBytes, &onWorkletThreadStarted, g_web);
}

}  // extern "C"

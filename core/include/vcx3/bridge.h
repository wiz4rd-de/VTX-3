// The UI bridge codec (docs/ARCHITECTURE.md §12 "UI bridge protocol"): translates the JSON messages of the
// Svelte UI into Commands and the core's Events into JSON for the UI, identically for the plugin, the
// standalone and the web build. Implemented in core/panel/bridge.cpp.
//
// Threading: every method runs on the one thread that owns Instrument::post() and pollEvent() (desktop:
// the message thread; web: the worklet's port handler). Never on the audio thread of the native builds.
//
// Allocation: the event path (handleEvent, flush, notice, setStatus) encodes into buffers allocated at
// construction and never allocates (the web build runs it on the AudioWorklet thread). Decoding UI
// messages reuses a node array; imports, exports and a command the queue refuses may allocate.
//
// Platform duties: feed every polled Event to handleEvent() (the plugin also forwards ParamChanged to the
// host), then call flush() once per poll tick (30-60 Hz); call uiConnected()/uiDisconnected() when the
// editor/page (dis)connects; pass UI messages to handleUiMessage().
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "vcx3/event.h"
#include "vcx3/instrument.h"

namespace vcx3 {

enum class Platform { Standalone, Plugin, Web };

// Status messages (§5.3), in priority order: the UI shows the first active one when no notice shows.
enum class StatusKind { NotSavedInBrowser = 0, NoAudioOutput = 1, CouldNotSaveState = 2 };

// Implemented by the platform layer (plugin/standalone glue, web worklet glue).
class BridgeHost {
public:
  virtual ~BridgeHost() = default;
  // One JSON message (UTF-8) to the UI; the view is valid only during the call.
  virtual void sendToUi(std::string_view json) = 0;
  // Desktop export: show the OS save dialog proposing `proposedName` and write `content` (failure ->
  // Bridge::notice(text::couldNotWrite(path)); Cancel: nothing). Never called on the web, where the bridge
  // itself sends {"t":"download",...} to the UI.
  virtual void saveFile(const std::string& proposedName, const std::string& content) = 0;
  // Desktop only: show the OS open dialog for .vcx3 / .vcx3bank, then call Bridge::importFile (Cancel:
  // nothing; an unreadable file: Bridge::fileReadError). The web UI uses its own file picker.
  virtual void openFileDialog() {}
  // Standalone only: open JUCE's audio/MIDI device selector window.
  virtual void openDeviceSettings() {}
};

class Bridge {
public:
  Bridge(Instrument& instrument, Platform platform, BridgeHost& host);
  ~Bridge();
  Bridge(const Bridge&) = delete;
  Bridge& operator=(const Bridge&) = delete;

  // UI -> core: one JSON message. Malformed or unknown messages are ignored.
  void handleUiMessage(std::string_view json);
  // File bytes from the desktop open dialog or a desktop drop (web imports arrive as {"t":"import"}):
  // parsed here (§4.5), entered as commands, and answered with the §5.4 notice.
  void importFile(std::string_view fileName, const uint8_t* bytes, std::size_t len);
  // A file the platform or the browser could not open or read: notice "Could not read <file name>".
  void fileReadError(std::string_view fileName);
  // core -> UI: feed every event the platform polled from the Instrument, in order.
  void handleEvent(const Event& e);
  // Sends the messages queued since the last flush (one message, or one {"t":"batch","m":[...]}) and
  // re-posts commands the command queue refused. Call once per poll tick (<= 60 Hz, R-S3).
  void flush();

  // The UI connected (editor opened / page loaded) or sent {"t":"hello"}: the bridge posts RequestSnapshot
  // and queues the snapshot message when its SnapshotEnd arrives; a notice raised while no UI was
  // connected is part of it (§5.3).
  void uiConnected();
  void uiDisconnected();
  bool connected() const;

  // Platform-side notices and status messages (§5.3, F-7).
  void notice(std::string_view text);
  void setStatus(StatusKind kind, bool active, std::string_view text);

  struct Impl;

private:
  std::unique_ptr<Impl> impl_;
};

}  // namespace vcx3

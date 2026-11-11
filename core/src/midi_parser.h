// R-M2 MIDI stream parser: running status, SysEx of any length skipped, realtime bytes (F8..FF) inside
// other messages ignored without corrupting them, system common messages (F1..F6) skipped with their data
// bytes. Emits complete channel messages. State persists across calls, so a message split over two
// midi() calls completes in the second.
#pragma once

#include <cstdint>

namespace vcx3::detail {

struct MidiMessage {
  uint8_t status;   // 0x80..0xEF
  uint8_t d1;
  uint8_t d2;       // 0 for one-data-byte messages (Cx, Dx)
};

class MidiParser {
public:
  void reset() {
    running_ = 0;
    count_ = 0;
    needed_ = 0;
    skip_ = 0;
    inSysex_ = false;
  }

  template <typename Sink>
  void feed(const uint8_t* bytes, int len, Sink&& sink) {
    for (int i = 0; i < len; ++i) {
      const uint8_t b = bytes[i];
      if (b >= 0xF8) continue;                       // realtime: ignored anywhere
      if (b == 0xF0) {                               // SysEx start
        inSysex_ = true;
        running_ = 0;
        count_ = skip_ = 0;
        continue;
      }
      if (b == 0xF7) {                               // SysEx end (or stray EOX)
        inSysex_ = false;
        continue;
      }
      if (b & 0x80) {                                // any other status byte ends SysEx
        inSysex_ = false;
        count_ = 0;
        if (b >= 0xF1) {                             // system common: cancels running status
          running_ = 0;
          skip_ = (b == 0xF1 || b == 0xF3) ? 1 : (b == 0xF2 ? 2 : 0);
          continue;
        }
        running_ = b;
        skip_ = 0;
        const uint8_t type = b & 0xF0;
        needed_ = (type == 0xC0 || type == 0xD0) ? 1 : 2;
        continue;
      }
      if (inSysex_) continue;                        // SysEx data
      if (skip_ > 0) {                               // data of a system common message
        --skip_;
        continue;
      }
      if (running_ == 0) continue;                   // stray data byte
      data_[count_++] = b;
      if (count_ == needed_) {
        sink(MidiMessage{running_, data_[0], needed_ == 2 ? data_[1] : uint8_t{0}});
        count_ = 0;                                  // running status: the next data byte starts a new message
      }
    }
  }

private:
  uint8_t running_ = 0;
  uint8_t data_[2] = {0, 0};
  int count_ = 0;
  int needed_ = 0;
  int skip_ = 0;
  bool inSysex_ = false;
};

}  // namespace vcx3::detail

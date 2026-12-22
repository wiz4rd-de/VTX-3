// Events out of the core (§9.4). An Event is a fixed-size POD (64 bytes) carried by the lock-free event
// queue; see docs/ARCHITECTURE.md "Event catalogue".
#pragma once

#include <cstdint>
#include <cstring>

#include "vtx3/command.h"
#include "vtx3/params.h"

namespace vtx3 {

enum class EventType : uint8_t {
  None = 0,
  ParamChanged,    // param, value (new), source. Exactly one per actual change (R-S1).
  EditedChanged,   // value = 1 EDITED, 0 CLEAN
  CurrentSlot,     // value = current slot 1..64
  SlotName,        // value = slot 1..64, text = its name (textLen bytes)
  PanelName,       // text = the panel-state name
  Notice,          // value = NoticeKind, value2 = slot (StoredTo)
  StateChanged,    // a value saved in state changed (save scheduling, F-7); at most one per render/idle
  GestureBegin,    // param: forwarded from Command::GestureBegin
  GestureEnd,      // param
  SnapshotBegin,   // the following events up to SnapshotEnd describe the complete state (source Snapshot)
  SnapshotEnd,
  EventsLost,      // the event queue overflowed; the consumer should post RequestSnapshot to resync
};

enum class NoticeKind : uint8_t {
  None = 0,
  StoredTo = 1,    // "Stored to <slot>"
  StateReset = 2,  // "State was reset."
};

struct Event {
  EventType type = EventType::None;
  Source source = Source::Panel;
  Param param = Param::U1;
  uint8_t textLen = 0;
  int32_t value = 0;
  int32_t value2 = 0;
  uint32_t reserved = 0;
  char text[48];

  Event() { std::memset(text, 0, sizeof text); }
};

static_assert(sizeof(Event) == 64, "Event is a 64-byte POD");

}  // namespace vtx3

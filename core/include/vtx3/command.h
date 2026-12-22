// Commands into the core (§9.4). A Command is a fixed-size POD (64 bytes) carried by the lock-free command
// queue; see docs/ARCHITECTURE.md "Command catalogue" for the exact semantics of every type.
#pragma once

#include <cstdint>
#include <cstring>

#include "vtx3/params.h"
#include "vtx3/state.h"

namespace vtx3 {

// Who caused a change. Commands carry it in, events carry it out (R-S1, R-S3).
enum class Source : uint8_t {
  Panel = 0,     // the UI (front panel, manager, settings, service)
  Host,          // a host parameter write (plugin); never reported back to the host
  Midi,          // a MIDI CC (R-M1)
  Keyboard,      // the computer keyboard (footswitch)
  Slot,          // a slot selection by any means (panel, host program, MIDI program change)
  File,          // a registration or bank file load
  State,         // loadState / reset to first-run state
  Snapshot,      // part of a snapshot burst (not a change)
  Platform,      // ConfigurePlatform
  Test,          // test code
};

enum class CommandType : uint8_t {
  None = 0,
  SetParam,             // param, value. source: Panel, Host or Test. Out-of-range values are clamped.
  GestureBegin,         // param: a panel drag starts (forwarded to the host as an Event)
  GestureEnd,           // param: the drag ends
  ResetTrim,            // param (a trim) -> its default
  ResetAllTrims,        // all six trims -> defaults
  KeyboardNote,         // value = MIDI note 0..127, value2 = 1 note-on / 0 note-off; source 17, upper manual
  KeyboardFootswitch,   // computer-keyboard Space: toggles RF (a registration change, sets EDITED)
  ReleaseKeyboardKeys,  // every computer-keyboard hold is released (editor closed, window blur)
  ReleaseMidiKeys,      // every MIDI-source hold on both manuals is released (a MIDI input disappeared)
  SelectSlot,           // value = slot 1..64 (F-3). source Host: a no-op when it is the current slot (§4.6)
  SelectPrevSlot,       // ◀ (wraps 1 -> 64)
  SelectNextSlot,       // ▶ (wraps 64 -> 1)
  Store,                // STORE: panel state -> current slot (F-4)
  StoreHere,            // value = slot: panel state -> slot, which becomes current (F-4)
  RenameSlot,           // value = slot; text = raw UTF-8 bytes of the typed name (first <= 48 bytes)
  CopySlot,             // value = from slot, value2 = to slot (row drag, §5.4); from == to does nothing
  LoadRegistration,     // payload.reg: parsed .vtx3 file -> panel state with its name, EDITED (F-5)
  LoadBankBegin,        // starts a staged bank load (F-5)
  LoadBankPart,         // value = slot 1..64, payload.reg = that slot's registration and name
  LoadBankCommit,       // replaces all 64 slots if all 64 parts arrived since LoadBankBegin
  ResetState,           // first-run state (R-D4); value = 1 also raises the notice "State was reset."
  RequestSnapshot,      // emits SnapshotBegin, the complete state, SnapshotEnd (R-S3)
  ConfigurePlatform,    // value = first-run default of KeyboardPlay (1 standalone/web, 0 plugin, §4.4)
};

struct Command {
  CommandType type = CommandType::None;
  Source source = Source::Panel;
  Param param = Param::U1;
  uint8_t textLen = 0;          // RenameSlot: number of valid bytes in payload.text (0..48)
  int32_t value = 0;
  int32_t value2 = 0;
  uint32_t seq = 0;             // assigned by Instrument::post(); orders commands against loadState()
  union Payload {
    char text[48];              // RenameSlot: raw bytes; the core normalises (§4.3)
    NamedRegistration reg;      // LoadRegistration, LoadBankPart
  } payload;

  Command() { std::memset(&payload, 0, sizeof payload); }

  static constexpr int kMaxTextBytes = 48;  // 12 characters of at most 4 bytes each (§4.3)

  // Convenience constructors.
  static Command setParam(Param p, int v, Source s = Source::Panel) {
    Command c; c.type = CommandType::SetParam; c.param = p; c.value = v; c.source = s; return c;
  }
  static Command keyboardNote(int note, bool on) {
    Command c; c.type = CommandType::KeyboardNote; c.source = Source::Keyboard; c.value = note;
    c.value2 = on ? 1 : 0; return c;
  }
  static Command simple(CommandType t, int v = 0, int v2 = 0, Source s = Source::Panel) {
    Command c; c.type = t; c.value = v; c.value2 = v2; c.source = s; return c;
  }
  // RenameSlot from raw UTF-8 text; only the first 48 bytes are kept, which always suffice for the
  // 12-character normalised result (each character consumes 1..4 bytes, §4.3).
  static Command rename(int slot, const char* bytes, std::size_t len) {
    Command c; c.type = CommandType::RenameSlot; c.value = slot;
    c.textLen = static_cast<uint8_t>(len < static_cast<std::size_t>(kMaxTextBytes) ? len : kMaxTextBytes);
    std::memcpy(c.payload.text, bytes, c.textLen); return c;
  }
};

static_assert(sizeof(NamedRegistration) <= 48, "NamedRegistration must fit the command payload");
static_assert(sizeof(Command) == 64, "Command is a 64-byte POD");

}  // namespace vtx3

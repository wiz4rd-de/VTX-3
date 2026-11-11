// The panel model, see panel_model.h.
#include "panel/panel_model.h"

#include <cstring>

#include "vcx3/state_codec.h"
#include "vcx3/text.h"

namespace vcx3::panel {

namespace {

Event makeEvent(EventType t, Source s = Source::Panel) {
  Event e;
  e.type = t;
  e.source = s;
  return e;
}

Event paramEvent(Param p, int v, Source s) {
  Event e = makeEvent(EventType::ParamChanged, s);
  e.param = p;
  e.value = v;
  return e;
}

Event nameEvent(EventType t, int slot, const NamedRegistration& r, Source s) {
  Event e = makeEvent(t, s);
  e.value = slot;
  e.textLen = r.nameLen;
  std::memcpy(e.text, r.name, r.nameLen);
  if (t == EventType::SlotName) std::memcpy(e.text + kSlotEventRegOffset, r.reg.field, kNumRegistrationFields);
  return e;
}

bool sameName(const NamedRegistration& a, const NamedRegistration& b) {
  return a.nameLen == b.nameLen && std::memcmp(a.name, b.name, a.nameLen) == 0;
}

bool sameRegistration(const Registration& a, const Registration& b) {
  return std::memcmp(a.field, b.field, kNumRegistrationFields) == 0;
}

bool sameSlot(const NamedRegistration& a, const NamedRegistration& b) {
  return sameName(a, b) && sameRegistration(a.reg, b.reg);
}

int clampToParam(Param p, int v) {
  const ParamInfo& i = paramInfo(p);
  if (p == Param::Zoom) {
    if (v <= 0) return kZoomFit;
    if (v < 50) return 50;
    if (v > 200) return 200;
    return (v / 10) * 10;
  }
  if (p == Param::WindowScale) {
    if (v <= 0) return kWindowScaleUnset;
    return v < 500 ? 500 : (v > 2000 ? 2000 : v);
  }
  return v < i.min ? i.min : (v > i.max ? i.max : v);
}

// A registration arriving in a command: every field clamped to its range, the name normalised (§4.3).
NamedRegistration sanitised(const NamedRegistration& in) {
  NamedRegistration r{};
  for (int i = 0; i < kNumRegistrationFields; ++i) r.reg.field[i] = static_cast<uint8_t>(clampToParam(paramAt(i), in.reg.field[i]));
  const int len = in.nameLen <= kNameMaxChars ? in.nameLen : kNameMaxChars;
  r.nameLen = static_cast<uint8_t>(text::normaliseName(in.name, static_cast<std::size_t>(len), r.name));
  return r;
}

bool validSlot(int slot) { return slot >= 1 && slot <= kNumSlots; }

// R-M1: drawbar position round(v x 8 / 127); exact (no halves occur).
int drawbarFromCc(int v) { return (16 * v + 127) / 254; }

}  // namespace

PanelModel::PanelModel() { firstRunState(s_, kbdDefault_); }

void PanelModel::bump(Param p) {
  ++engineVersion_;
  if (paramInfo(p).saved) ++savedVersion_;
}

void PanelModel::savedChanged() {
  ++savedVersion_;
  pristine_ = false;
}

bool PanelModel::setParam(Param p, int v, Source src, ActionSink& sink) {
  v = clampToParam(p, v);
  if (s_.get(p) == v) return false;   // a write of an unchanged value is not a change (R-P2, §4.6)
  s_.set(p, v);
  bump(p);
  pristine_ = false;
  sink.event(paramEvent(p, v, src));
  if (isRegistrationField(p)) setEdited(true, sink, src);
  if (p == Param::UpperChannel || p == Param::LowerChannel) sink.releaseMidiKeys(3u);   // R-M1
  return true;
}

void PanelModel::setEdited(bool edited, ActionSink& sink, Source src) {
  const uint8_t v = edited ? 1 : 0;
  if (s_.edited == v) return;
  s_.edited = v;
  savedChanged();
  Event e = makeEvent(EventType::EditedChanged, src);
  e.value = v;
  sink.event(e);
}

void PanelModel::setCurrentSlot(int slot, Source src, ActionSink& sink) {
  if (s_.currentSlot == slot) return;
  s_.currentSlot = static_cast<uint8_t>(slot);
  savedChanged();
  Event e = makeEvent(EventType::CurrentSlot, src);
  e.value = slot;
  sink.event(e);
}

void PanelModel::setPanelName(const NamedRegistration& from, Source src, ActionSink& sink) {
  if (sameName(s_.panel, from)) return;
  s_.panel.nameLen = from.nameLen;
  std::memcpy(s_.panel.name, from.name, kNameMaxChars);
  savedChanged();
  sink.event(nameEvent(EventType::PanelName, 0, s_.panel, src));
}

// Registration fields and name into the panel state: one ParamChanged per changed field (R-S1).
void PanelModel::loadIntoPanel(const NamedRegistration& r, Source src, ActionSink& sink) {
  for (int i = 0; i < kNumRegistrationFields; ++i) {
    const Param p = paramAt(i);
    if (s_.get(p) == r.reg.field[i]) continue;
    s_.set(p, r.reg.field[i]);
    bump(p);
    pristine_ = false;
    sink.event(paramEvent(p, r.reg.field[i], src));
  }
  setPanelName(r, src, sink);
}

void PanelModel::setSlot(int slot, const NamedRegistration& r, Source src, ActionSink& sink) {
  NamedRegistration& dst = s_.bank[slot - 1];
  if (sameSlot(dst, r)) return;
  dst = r;
  savedChanged();
  sink.event(nameEvent(EventType::SlotName, slot, dst, src));   // also the host program name (§4.6)
}

// F-3: the slot's registration and name -> panel state, CLEAN, current slot. A host program selection of the
// current slot does nothing (§4.6); every other selection of the current slot reloads it.
void PanelModel::selectSlot(int slot, Source src, ActionSink& sink) {
  if (!validSlot(slot)) return;
  if (src == Source::Host && slot == s_.currentSlot) return;
  const NamedRegistration r = s_.bank[slot - 1];
  loadIntoPanel(r, Source::Slot, sink);
  setEdited(false, sink, Source::Slot);
  setCurrentSlot(slot, Source::Slot, sink);
}

// F-4: STORE (current slot) and "Store here" (that slot becomes current); CLEAN; notice "Stored to <slot>".
void PanelModel::storeTo(int slot, bool makeCurrent, ActionSink& sink) {
  if (!validSlot(slot)) return;
  setSlot(slot, s_.panel, Source::Panel, sink);
  setEdited(false, sink, Source::Panel);
  if (makeCurrent) setCurrentSlot(slot, Source::Panel, sink);
  Event e = makeEvent(EventType::Notice, Source::Panel);
  e.value = static_cast<int>(NoticeKind::StoredTo);
  e.value2 = slot;
  sink.event(e);
}

void PanelModel::applyCommand(const Command& c, ActionSink& sink) {
  switch (c.type) {
    case CommandType::SetParam:
      if (index(c.param) < kNumParams) setParam(c.param, c.value, c.source, sink);
      break;
    case CommandType::GestureBegin:
    case CommandType::GestureEnd: {
      Event e = makeEvent(c.type == CommandType::GestureBegin ? EventType::GestureBegin : EventType::GestureEnd,
                          c.source);
      e.param = c.param;
      sink.event(e);
      break;
    }
    case CommandType::ResetTrim:
      if (isTrim(c.param)) setParam(c.param, paramInfo(c.param).def, c.source, sink);
      break;
    case CommandType::ResetAllTrims:
      for (int i = index(Param::TrimSlowLow); i <= index(Param::TrimDrawbarLaw); ++i)
        setParam(paramAt(i), paramInfo(paramAt(i)).def, c.source, sink);
      break;
    case CommandType::KeyboardFootswitch:
      setParam(Param::RF, s_.get(Param::RF) ? 0 : 1, Source::Keyboard, sink);
      break;
    case CommandType::ResetState: {
      CoreState fresh;
      firstRunState(fresh, kbdDefault_);
      applyState(fresh, c.value != 0, sink);
      pristine_ = true;
      break;
    }
    case CommandType::RequestSnapshot:
      emitSnapshot(c.value, sink);
      break;
    case CommandType::ConfigurePlatform:
      kbdDefault_ = c.value != 0;
      if (pristine_) {
        setParam(Param::KeyboardPlay, kbdDefault_ ? 1 : 0, Source::Platform, sink);
        pristine_ = true;
      }
      break;
    case CommandType::SelectSlot:
      selectSlot(c.value, c.source, sink);
      break;
    case CommandType::SelectPrevSlot:
      selectSlot(s_.currentSlot <= 1 ? kNumSlots : s_.currentSlot - 1, Source::Panel, sink);
      break;
    case CommandType::SelectNextSlot:
      selectSlot(s_.currentSlot >= kNumSlots ? 1 : s_.currentSlot + 1, Source::Panel, sink);
      break;
    case CommandType::Store:
      storeTo(s_.currentSlot, false, sink);
      break;
    case CommandType::StoreHere:
      storeTo(c.value, true, sink);
      break;
    case CommandType::RenameSlot: {
      // §4.3: normalised in the core; the current slot's rename also renames the panel state; never EDITED.
      if (!validSlot(c.value)) break;
      NamedRegistration r = s_.bank[c.value - 1];
      const std::size_t len = c.textLen <= Command::kMaxTextBytes ? c.textLen : Command::kMaxTextBytes;
      std::memset(r.name, 0, sizeof r.name);
      r.nameLen = static_cast<uint8_t>(text::normaliseName(c.payload.text, len, r.name));
      setSlot(c.value, r, Source::Panel, sink);
      if (c.value == s_.currentSlot) setPanelName(r, Source::Panel, sink);
      break;
    }
    case CommandType::CopySlot:
      // §5.4 row drag: registration and name over the target; panel state and current slot unchanged.
      if (validSlot(c.value) && validSlot(c.value2) && c.value != c.value2) {
        const NamedRegistration r = s_.bank[c.value - 1];
        setSlot(c.value2, r, Source::Panel, sink);
      }
      break;
    case CommandType::LoadRegistration:
      // F-5 .vcx3: panel state with its name, EDITED, current slot unchanged.
      loadIntoPanel(sanitised(c.payload.reg), Source::File, sink);
      setEdited(true, sink, Source::File);
      break;
    case CommandType::LoadBankBegin:
      bankLoadActive_ = true;
      stagedMask_ = 0;
      break;
    case CommandType::LoadBankPart:
      if (bankLoadActive_ && validSlot(c.value)) {
        staging_[c.value - 1] = sanitised(c.payload.reg);
        stagedMask_ |= uint64_t{1} << (c.value - 1);
      }
      break;
    case CommandType::LoadBankCommit:
      // F-5 .vcx3bank: all 64 slots and names; panel state, current slot and EDITED unchanged.
      if (bankLoadActive_ && stagedMask_ == ~uint64_t{0}) {
        for (int slot = 1; slot <= kNumSlots; ++slot) setSlot(slot, staging_[slot - 1], Source::File, sink);
      }
      bankLoadActive_ = false;
      stagedMask_ = 0;
      break;
    case CommandType::KeyboardNote:
    case CommandType::ReleaseKeyboardKeys:
    case CommandType::ReleaseMidiKeys:
    case CommandType::None:
      break;
  }
}

// R-M1 controller table. A CC that changes a registration field is an external change (R-S2): it sets
// EDITED and never changes the current slot.
void PanelModel::applyControlChange(int cc, int v, int manual, ActionSink& sink) {
  if (v < 0) v = 0;
  if (v > 127) v = 127;
  const Source src = Source::Midi;
  if (cc >= 16 && cc <= 24) {
    setParam(upperDrawbar(cc - 16), drawbarFromCc(v), src, sink);
    return;
  }
  if (cc >= 70 && cc <= 78) {
    setParam(lowerDrawbar(cc - 70), drawbarFromCc(v), src, sink);
    return;
  }
  switch (cc) {
    case 80: setParam(Param::US, v / 32, src, sink); break;
    case 81: setParam(Param::LS, v / 32, src, sink); break;
    case 82: setParam(Param::P4, v >= 64 ? 1 : 0, src, sink); break;
    case 83: setParam(Param::P3, v >= 64 ? 1 : 0, src, sink); break;
    case 84: setParam(Param::PV, v, src, sink); break;
    case 85: setParam(Param::PD, v, src, sink); break;
    case 86: setParam(Param::KC, v, src, sink); break;
    case 87: setParam(Param::OD, v, src, sink); break;
    case 88: setParam(Param::BA, v, src, sink); break;
    case 89: setParam(Param::TR, v, src, sink); break;
    case 90: setParam(Param::RO, v >= 64 ? 1 : 0, src, sink); break;
    case 1: setParam(Param::RF, v >= 64 ? 1 : 0, src, sink); break;
    case 64:
      // Footswitch: each change from < 64 to >= 64 toggles SLOW/FAST; one last value for all channels.
      if (lastCc64_ < 64 && v >= 64) setParam(Param::RF, s_.get(Param::RF) ? 0 : 1, src, sink);
      lastCc64_ = v;
      break;
    case 7: setParam(Param::Volume, v, src, sink); break;
    case 11: setParam(Param::Expression, v, src, sink); break;
    case 120:
    case 123:
      // All keys held by MIDI sources on the manual the message routes to, at this frame boundary.
      sink.releaseMidiKeys(manual == 1 ? 2u : 1u);
      break;
    default:
      break;   // every other controller is ignored
  }
}

void PanelModel::applyProgramChange(int program, ActionSink& sink) {
  // Program change 0..63 selects slot pc + 1 (F-3; the current slot reloads); 64..127 are ignored.
  if (program >= 0 && program < kNumSlots) selectSlot(program + 1, Source::Midi, sink);
}

void PanelModel::applyState(const CoreState& next, bool notice, ActionSink& sink) {
  const CoreState prev = s_;
  const int expression = s_.get(Param::Expression);
  s_ = next;
  s_.set(Param::Expression, expression);   // not saved: kept across loads (§4.2)
  ++engineVersion_;
  ++savedVersion_;
  pristine_ = false;
  bankLoadActive_ = false;
  stagedMask_ = 0;
  for (int i = 0; i < kNumParams; ++i) {
    const Param p = paramAt(i);
    if (prev.get(p) != s_.get(p)) sink.event(paramEvent(p, s_.get(p), Source::State));
  }
  if (prev.edited != s_.edited) {
    Event e = makeEvent(EventType::EditedChanged, Source::State);
    e.value = s_.edited;
    sink.event(e);
  }
  if (prev.currentSlot != s_.currentSlot) {
    Event e = makeEvent(EventType::CurrentSlot, Source::State);
    e.value = s_.currentSlot;
    sink.event(e);
  }
  if (!sameName(prev.panel, s_.panel)) sink.event(nameEvent(EventType::PanelName, 0, s_.panel, Source::State));
  for (int slot = 1; slot <= kNumSlots; ++slot) {
    if (!sameSlot(prev.bank[slot - 1], s_.bank[slot - 1]))
      sink.event(nameEvent(EventType::SlotName, slot, s_.bank[slot - 1], Source::State));
  }
  if (notice) {
    Event e = makeEvent(EventType::Notice, Source::State);
    e.value = static_cast<int>(NoticeKind::StateReset);
    sink.event(e);
  }
}

void PanelModel::onPrepare(ActionSink& sink) {
  lastCc64_ = 0;
  if (s_.get(Param::Expression) != 127) {
    s_.set(Param::Expression, 127);
    ++engineVersion_;
    sink.event(paramEvent(Param::Expression, 127, Source::State));
  }
}

void PanelModel::emitSnapshot(int32_t token, ActionSink& sink) {
  Event begin = makeEvent(EventType::SnapshotBegin, Source::Snapshot);
  begin.value = token;
  sink.event(begin);
  for (int i = 0; i < kNumParams; ++i) sink.event(paramEvent(paramAt(i), s_.get(paramAt(i)), Source::Snapshot));
  Event ed = makeEvent(EventType::EditedChanged, Source::Snapshot);
  ed.value = s_.edited;
  sink.event(ed);
  Event cs = makeEvent(EventType::CurrentSlot, Source::Snapshot);
  cs.value = s_.currentSlot;
  sink.event(cs);
  sink.event(nameEvent(EventType::PanelName, 0, s_.panel, Source::Snapshot));
  for (int slot = 1; slot <= kNumSlots; ++slot)
    sink.event(nameEvent(EventType::SlotName, slot, s_.bank[slot - 1], Source::Snapshot));
  Event end = makeEvent(EventType::SnapshotEnd, Source::Snapshot);
  end.value = token;
  sink.event(end);
}

}  // namespace vcx3::panel

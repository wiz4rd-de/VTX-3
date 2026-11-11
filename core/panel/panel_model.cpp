// The panel model, see panel_model.h.
#include "panel/panel_model.h"

#include <cstring>

#include "vcx3/state_codec.h"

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
  return e;
}

bool sameName(const NamedRegistration& a, const NamedRegistration& b) {
  return a.nameLen == b.nameLen && std::memcmp(a.name, b.name, a.nameLen) == 0;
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

}  // namespace

PanelModel::PanelModel() { firstRunState(s_, kbdDefault_); }

void PanelModel::bump(Param p) {
  ++engineVersion_;
  if (paramInfo(p).saved) ++savedVersion_;
}

bool PanelModel::setParam(Param p, int v, Source src, ActionSink& sink) {
  v = clampToParam(p, v);
  if (s_.get(p) == v) return false;   // a write of an unchanged value is not a change (R-P2, §4.6)
  s_.set(p, v);
  bump(p);
  pristine_ = false;
  sink.event(paramEvent(p, v, src));
  if (isRegistrationField(p)) setEdited(true, sink);
  if (p == Param::UpperChannel || p == Param::LowerChannel) sink.releaseMidiKeys(3u);   // R-M1
  return true;
}

void PanelModel::setEdited(bool edited, ActionSink& sink) {
  const uint8_t v = edited ? 1 : 0;
  if (s_.edited == v) return;
  s_.edited = v;
  ++savedVersion_;
  Event e = makeEvent(EventType::EditedChanged, Source::Panel);
  e.value = v;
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
      emitSnapshot(sink);
      break;
    case CommandType::ConfigurePlatform:
      kbdDefault_ = c.value != 0;
      if (pristine_) {
        setParam(Param::KeyboardPlay, kbdDefault_ ? 1 : 0, Source::Platform, sink);
        pristine_ = true;
      }
      break;
    case CommandType::SelectSlot:
    case CommandType::SelectPrevSlot:
    case CommandType::SelectNextSlot:
    case CommandType::Store:
    case CommandType::StoreHere:
    case CommandType::RenameSlot:
    case CommandType::CopySlot:
    case CommandType::LoadRegistration:
    case CommandType::LoadBankBegin:
    case CommandType::LoadBankPart:
    case CommandType::LoadBankCommit:
      // Slot and file operations (F-3, F-4, F-5, §4.3): filled by slice S6/S7.
      break;
    case CommandType::KeyboardNote:
    case CommandType::ReleaseKeyboardKeys:
    case CommandType::ReleaseMidiKeys:
    case CommandType::None:
      break;
  }
}

void PanelModel::applyControlChange(int cc, int value, int manual, ActionSink& sink) {
  // R-M1 controller table: filled by slice S6.
  (void)cc;
  (void)value;
  (void)manual;
  (void)sink;
}

void PanelModel::applyProgramChange(int program, ActionSink& sink) {
  // R-M1 program change 0..63 -> slot pc + 1: filled by slice S6.
  (void)program;
  (void)sink;
}

void PanelModel::applyState(const CoreState& next, bool notice, ActionSink& sink) {
  const CoreState prev = s_;
  const int expression = s_.get(Param::Expression);
  s_ = next;
  s_.set(Param::Expression, expression);   // not saved: kept across loads (§4.2)
  ++engineVersion_;
  ++savedVersion_;
  pristine_ = false;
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
    if (!sameName(prev.bank[slot - 1], s_.bank[slot - 1]))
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

void PanelModel::emitSnapshot(ActionSink& sink) {
  sink.event(makeEvent(EventType::SnapshotBegin, Source::Snapshot));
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
  sink.event(makeEvent(EventType::SnapshotEnd, Source::Snapshot));
}

}  // namespace vcx3::panel

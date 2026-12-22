// Shared helpers for the panel tests (tests/panel/test_p_*.cpp): first-run instruments, event collection,
// reading the saved core state, a recording BridgeHost and a decoder for the bridge's UI messages.
#pragma once

#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "common/harness.h"
#include "panel/json.h"
#include "vtx3/bridge.h"
#include "vtx3/instrument.h"
#include "vtx3/state_codec.h"

namespace vtx3ptest {

using namespace vtx3;

// A new instrument in the first-run state (default bank, slot 1, CLEAN), event queue drained.
inline std::unique_ptr<Instrument> firstRun(double fs = 48000.0) {
  std::unique_ptr<Instrument> inst(new Instrument(fs, 512));
  vtx3test::drainEvents(*inst);
  return inst;
}

inline std::vector<Event> events(Instrument& inst) {
  std::vector<Event> v;
  Event e;
  while (inst.pollEvent(e)) v.push_back(e);
  return v;
}

// Posts and applies commands without audio (valid until the first render after prepare()).
inline std::vector<Event> applyIdle(Instrument& inst, std::initializer_list<Command> cmds) {
  for (const Command& c : cmds) inst.post(c);
  inst.idle();
  return events(inst);
}

// Renders `frames` key-scan frames (48 kHz: 125 samples each) so queued commands and MIDI apply.
inline void renderFrames(Instrument& inst, int frames = 4) { vtx3test::render(inst, 125 * frames, 64); }

inline std::vector<Event> applyRender(Instrument& inst, std::initializer_list<Command> cmds, int frames = 4) {
  for (const Command& c : cmds) inst.post(c);
  renderFrames(inst, frames);
  return events(inst);
}

// The saved state as the core published it (saveState -> decodeState).
inline CoreState stateOf(const Instrument& inst) {
  std::unique_ptr<StateBlob> b(new StateBlob());
  inst.saveState(*b);
  CoreState s{};
  decodeState(*b, s);
  return s;
}

inline std::vector<uint8_t> blobOf(const Instrument& inst) {
  std::unique_ptr<StateBlob> b(new StateBlob());
  inst.saveState(*b);
  return std::vector<uint8_t>(b->data, b->data + b->size);
}

inline std::string nameOf(const NamedRegistration& r) { return std::string(r.name, r.nameLen); }

inline bool sameRegistration(const NamedRegistration& a, const NamedRegistration& b) {
  return std::memcmp(a.reg.field, b.reg.field, kNumRegistrationFields) == 0 && nameOf(a) == nameOf(b);
}

inline bool sameState(const CoreState& a, const CoreState& b) {
  for (int s = 0; s < kNumSlots; ++s)
    if (!sameRegistration(a.bank[s], b.bank[s])) return false;
  if (!sameRegistration(a.panel, b.panel) || a.currentSlot != b.currentSlot || a.edited != b.edited) return false;
  for (int i = kNumRegistrationFields; i < kNumParams; ++i)
    if (paramInfo(paramAt(i)).saved && a.get(paramAt(i)) != b.get(paramAt(i))) return false;
  return true;
}

inline int countType(const std::vector<Event>& ev, EventType t) {
  int n = 0;
  for (const Event& e : ev) n += e.type == t ? 1 : 0;
  return n;
}

inline int countParam(const std::vector<Event>& ev, Param p) {
  int n = 0;
  for (const Event& e : ev) n += (e.type == EventType::ParamChanged && e.param == p) ? 1 : 0;
  return n;
}

inline const Event* lastParam(const std::vector<Event>& ev, Param p) {
  const Event* r = nullptr;
  for (const Event& e : ev)
    if (e.type == EventType::ParamChanged && e.param == p) r = &e;
  return r;
}

inline Command loadRegistrationCmd(const NamedRegistration& r) {
  Command c;
  c.type = CommandType::LoadRegistration;
  c.source = Source::File;
  c.payload.reg = r;
  return c;
}

inline NamedRegistration named(const char* name, std::initializer_list<std::pair<Param, int>> fields) {
  NamedRegistration r = initRegistration();
  r.nameLen = static_cast<uint8_t>(std::strlen(name));
  std::memset(r.name, 0, sizeof r.name);
  std::memcpy(r.name, name, r.nameLen);
  for (const auto& f : fields) r.reg.field[index(f.first)] = static_cast<uint8_t>(f.second);
  return r;
}

// --- bridge -------------------------------------------------------------------------------------------

struct FakeHost final : BridgeHost {
  std::vector<std::string> sent;
  std::vector<std::pair<std::string, std::string>> saved;
  int openDialogs = 0;
  int deviceDialogs = 0;
  void sendToUi(std::string_view json) override { sent.emplace_back(json); }
  void saveFile(const std::string& name, const std::string& content) override { saved.emplace_back(name, content); }
  void openFileDialog() override { ++openDialogs; }
  void openDeviceSettings() override { ++deviceDialogs; }
};

// One decoded UI message (a batch is expanded into its messages).
struct UiMsg {
  std::shared_ptr<std::string> src;
  std::shared_ptr<json::Document> doc;
  uint32_t node = 0;

  const json::Node& obj() const { return doc->node(node); }
  const json::Node* member(const char* k) const { return doc->member(obj(), k); }
  bool has(const char* k) const { return member(k) != nullptr; }
  std::string str(const char* k) const {
    std::string s;
    const json::Node* n = member(k);
    if (n != nullptr && n->type == json::Type::String) doc->decodeString(*n, s);
    return s;
  }
  int64_t num(const char* k) const {
    int64_t v = -999999;
    const json::Node* n = member(k);
    if (n != nullptr) doc->toInt(*n, v);
    return v;
  }
  bool boolean(const char* k) const {
    const json::Node* n = member(k);
    return n != nullptr && n->type == json::Type::True;
  }
  std::string type() const { return str("t"); }
  // A nested object member (e.g. snapshot.params.u_8) as a message view.
  UiMsg sub(const char* k) const {
    UiMsg m = *this;
    const json::Node* n = member(k);
    m.node = n != nullptr ? static_cast<uint32_t>(n - &doc->node(0)) : 0;
    return m;
  }
  std::vector<std::string> strings(const char* k) const {
    std::vector<std::string> out;
    const json::Node* a = member(k);
    if (a == nullptr || a->type != json::Type::Array) return out;
    for (uint32_t i = a->first; i != 0; i = doc->nextSibling(i)) {
      std::string s;
      doc->decodeString(doc->node(i), s);
      out.push_back(s);
    }
    return out;
  }
};

inline std::vector<UiMsg> decodeSent(const std::vector<std::string>& sent) {
  std::vector<UiMsg> out;
  for (const std::string& s : sent) {
    UiMsg base;
    base.src = std::make_shared<std::string>(s);
    base.doc = std::make_shared<json::Document>();
    if (!base.doc->parse(*base.src)) continue;
    base.node = 0;
    if (base.type() == "batch") {
      const json::Node* m = base.member("m");
      for (uint32_t i = m != nullptr ? m->first : 0; i != 0; i = base.doc->nextSibling(i)) {
        UiMsg x = base;
        x.node = i;
        out.push_back(x);
      }
    } else {
      out.push_back(base);
    }
  }
  return out;
}

// Applies what the bridge posted (idle), feeds every event to the bridge and flushes it.
inline void pump(Instrument& inst, Bridge& bridge) {
  inst.idle();
  Event e;
  while (inst.pollEvent(e)) bridge.handleEvent(e);
  bridge.flush();
}

inline std::vector<UiMsg> take(FakeHost& host) {
  std::vector<UiMsg> m = decodeSent(host.sent);
  host.sent.clear();
  return m;
}

inline std::vector<UiMsg> ofType(const std::vector<UiMsg>& msgs, const char* t) {
  std::vector<UiMsg> out;
  for (const UiMsg& m : msgs)
    if (m.type() == t) out.push_back(m);
  return out;
}

}  // namespace vtx3ptest

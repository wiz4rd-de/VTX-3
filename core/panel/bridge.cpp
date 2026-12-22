// UI bridge codec (docs/ARCHITECTURE.md §12). See vtx3/bridge.h.
#include "vtx3/bridge.h"

#include <cstring>
#include <vector>

#include "panel/json.h"
#include "panel/panel_model.h"
#include "vtx3/files.h"
#include "vtx3/state_codec.h"
#include "vtx3/text.h"

namespace vtx3 {

namespace {

constexpr std::size_t kBatchBytes = 256 * 1024;   // one flush; a larger backlog is sent in several batches
constexpr std::size_t kMessageBytes = 64 * 1024;  // one message (a snapshot is ~8 KB)
constexpr std::size_t kTextBytes = 2048;          // notice / status texts are cut (at a character) beyond this
constexpr const char kBatchPrefix[] = "{\"t\":\"batch\",\"m\":[";
constexpr int kMaxRequests = 16;

const char* sourceName(Source s) {
  switch (s) {
    case Source::Panel: return "panel";
    case Source::Host: return "host";
    case Source::Midi: return "midi";
    case Source::Keyboard: return "keyboard";
    case Source::Slot: return "slot";
    case Source::File: return "file";
    case Source::State: return "state";
    case Source::Snapshot: return "state";
    case Source::Platform: return "platform";
    case Source::Test: return "test";
  }
  return "panel";
}

const char* platformName(Platform p) {
  switch (p) {
    case Platform::Standalone: return "standalone";
    case Platform::Plugin: return "plugin";
    case Platform::Web: return "web";
  }
  return "web";
}

const char* statusName(int k) {
  switch (k) {
    case 0: return "not_saved";
    case 1: return "no_audio";
    default: return "save_failed";
  }
}

bool isDrawbar(Param p) { return (p >= Param::U1 && p <= Param::U9) || (p >= Param::L1 && p <= Param::L9); }
bool isKnob(Param p) {
  return p == Param::PV || p == Param::PD || p == Param::KC || p == Param::OD || p == Param::BA ||
         p == Param::TR || p == Param::Volume || p == Param::Tune;
}

// The text up to `cap` bytes, cut at a character boundary.
std::string_view capText(std::string_view s, std::size_t cap) {
  if (s.size() <= cap) return s;
  std::size_t n = cap;
  while (n > 0 && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) --n;
  return s.substr(0, n);
}

int base64Value(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  return -1;
}

// Standard base64 (RFC 4648 §4), padding optional. False on any other character.
bool base64Decode(std::string_view in, std::vector<uint8_t>& out) {
  out.clear();
  out.reserve(in.size() / 4 * 3 + 3);
  while (!in.empty() && in.back() == '=') in.remove_suffix(1);
  uint32_t acc = 0;
  int bits = 0;
  for (char c : in) {
    const int v = base64Value(c);
    if (v < 0) return false;
    acc = (acc << 6) | static_cast<uint32_t>(v);
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      out.push_back(static_cast<uint8_t>((acc >> bits) & 0xFF));
    }
  }
  return bits < 6;   // a single trailing sextet cannot encode a byte
}

}  // namespace

struct Bridge::Impl {
  Impl(Instrument& i, Platform p, BridgeHost& h)
      : inst(i),
        platform(p),
        host(h),
        batchBuf(new char[kBatchBytes]),
        msgBuf(new char[kMessageBytes]),
        batch(batchBuf.get(), kBatchBytes),
        msg(msgBuf.get(), kMessageBytes) {
    firstRunState(mirror, platform != Platform::Plugin);
    outbox.reserve(256);
    doc.reserve(64);
    for (Status& s : status) s.text.reserve(kTextBytes);
    pendingNotice.reserve(kTextBytes);
  }

  enum class RequestKind : uint8_t { Ui, Mirror, ExportBank, ExportRegistration };
  struct Request {
    int32_t token;
    RequestKind kind;
  };
  struct Status {
    bool active = false;
    std::string text;
  };

  // --- commands ---
  void send(const Command& c) {
    drainOutbox();
    if (outboxHead < outbox.size() || !inst.post(c)) outbox.push_back(c);
  }
  void drainOutbox() {
    while (outboxHead < outbox.size() && inst.post(outbox[outboxHead])) ++outboxHead;
    if (outboxHead == outbox.size()) {
      outbox.clear();
      outboxHead = 0;
    }
  }
  void requestSnapshot(RequestKind kind) {
    if (kind == RequestKind::Ui || kind == RequestKind::Mirror) {
      for (int i = 0; i < nRequests; ++i)
        if (requests[i].kind == kind) return;   // one pending resync is enough
    }
    if (nRequests == kMaxRequests) return;
    int32_t token = nextToken++;
    if (nextToken <= 0) nextToken = 1;
    requests[nRequests++] = {token, kind};
    send(Command::simple(CommandType::RequestSnapshot, token));
  }

  // --- outgoing messages ---
  void queue(std::string_view m) {
    if (!connected || m.empty()) return;
    const std::size_t prefix = sizeof kBatchPrefix - 1;
    if (m.size() + prefix + 2 > kBatchBytes) {   // never fits a batch: send it on its own, in order
      flushBatch();
      host.sendToUi(m);
      return;
    }
    if (batchCount > 0 && batch.size() + 1 + m.size() + 2 > kBatchBytes) flushBatch();
    if (batchCount == 0) {
      batch.clear();
      batch.raw(std::string_view(kBatchPrefix, prefix));
    } else {
      batch.raw(',');
    }
    batch.raw(m);
    ++batchCount;
  }
  void flushBatch() {
    const std::size_t prefix = sizeof kBatchPrefix - 1;
    if (batchCount == 1) {
      host.sendToUi(batch.view().substr(prefix));
    } else if (batchCount > 1) {
      batch.raw("]}");
      host.sendToUi(batch.view());
    }
    batchCount = 0;
    batch.clear();
  }

  void writeParamFields(json::Writer& w, Param p, int v) {
    char buf[text::kMaxDisplayBytes];
    const int law = mirror.get(Param::TrimDrawbarLaw);
    w.key("value");
    w.integer(v);
    w.raw(',');
    w.key("display");
    std::size_t n = 0;
    if (p != Param::Expression && p != Param::WindowScale) n = text::tooltipTo(p, v, law, buf, sizeof buf);
    w.string(std::string_view(buf, n));
    w.raw(',');
    w.key("typed");
    n = (isDrawbar(p) || isKnob(p) || isTrim(p)) ? text::shownValueTo(p, v, buf, sizeof buf) : 0;
    w.string(std::string_view(buf, n));
    if (p == Param::US || p == Param::LS) {
      w.raw(',');
      w.key("buttons");
      w.raw('[');
      for (int b = 0; b < 4; ++b) {
        if (b > 0) w.raw(',');
        n = text::selectorButtonTooltipTo(p, b, v, buf, sizeof buf);
        w.string(std::string_view(buf, n));
      }
      w.raw(']');
    }
  }

  void queueParam(Param p, Source src) {
    msg.clear();
    msg.raw("{\"t\":\"param\",");
    msg.key("field");
    msg.string(paramInfo(p).key);
    msg.raw(',');
    writeParamFields(msg, p, mirror.get(p));
    msg.raw(',');
    msg.key("source");
    msg.string(sourceName(src));
    msg.raw('}');
    queue(msg.view());
  }

  void queueSimple(const char* type, const char* key, int64_t v, bool asBool) {
    msg.clear();
    msg.raw("{\"t\":");
    msg.string(type);
    msg.raw(',');
    msg.key(key);
    if (asBool) msg.boolean(v != 0);
    else msg.integer(v);
    msg.raw('}');
    queue(msg.view());
  }

  void queueSlotName(int slot) {
    const NamedRegistration& r = mirror.bank[slot - 1];
    msg.clear();
    msg.raw("{\"t\":\"slot_name\",");
    msg.key("slot");
    msg.integer(slot);
    msg.raw(',');
    msg.key("name");
    msg.string(std::string_view(r.name, r.nameLen));
    msg.raw('}');
    queue(msg.view());
  }

  void queuePanelName() {
    msg.clear();
    msg.raw("{\"t\":\"panel_name\",");
    msg.key("name");
    msg.string(std::string_view(mirror.panel.name, mirror.panel.nameLen));
    msg.raw('}');
    queue(msg.view());
  }

  void writeStatusItems(json::Writer& w) {
    w.raw('[');
    bool first = true;
    for (int k = 0; k < 3; ++k) {
      if (!status[k].active) continue;
      if (!first) w.raw(',');
      first = false;
      w.raw('{');
      w.key("kind");
      w.string(statusName(k));
      w.raw(',');
      w.key("text");
      w.string(status[k].text);
      w.raw('}');
    }
    w.raw(']');
  }

  void queueStatus() {
    msg.clear();
    msg.raw("{\"t\":\"status\",");
    msg.key("items");
    writeStatusItems(msg);
    msg.raw('}');
    queue(msg.view());
  }

  void queueNotice(std::string_view t) {
    msg.clear();
    msg.raw("{\"t\":\"notice\",");
    msg.key("text");
    msg.string(capText(t, kTextBytes));
    msg.raw('}');
    queue(msg.view());
  }

  void raiseNotice(std::string_view t) {
    if (connected) {
      queueNotice(t);
    } else {   // shown when the UI next connects; only the latest is kept (§5.3)
      pendingNotice.assign(capText(t, kTextBytes));
    }
  }

  void queueSnapshot() {
    msg.clear();
    msg.raw("{\"t\":\"snapshot\",");
    msg.key("platform");
    msg.string(platformName(platform));
    msg.raw(',');
    msg.key("params");
    msg.raw('{');
    for (int i = 0; i < kNumParams; ++i) {
      const Param p = paramAt(i);
      if (i > 0) msg.raw(',');
      msg.key(paramInfo(p).key);
      msg.raw('{');
      writeParamFields(msg, p, mirror.get(p));
      msg.raw('}');
    }
    msg.raw("},");
    msg.key("edited");
    msg.boolean(mirror.edited != 0);
    msg.raw(',');
    msg.key("slot");
    msg.integer(mirror.currentSlot);
    msg.raw(',');
    msg.key("panel_name");
    msg.string(std::string_view(mirror.panel.name, mirror.panel.nameLen));
    msg.raw(',');
    msg.key("slots");
    msg.raw('[');
    for (int s = 0; s < kNumSlots; ++s) {
      if (s > 0) msg.raw(',');
      msg.string(std::string_view(mirror.bank[s].name, mirror.bank[s].nameLen));
    }
    msg.raw("],");
    msg.key("status");
    writeStatusItems(msg);
    if (!pendingNotice.empty()) {
      msg.raw(',');
      msg.key("notice");
      msg.string(pendingNotice);
      pendingNotice.clear();
    }
    msg.raw('}');
    queue(msg.view());
  }

  // Export after the snapshot round trip, so every command the UI sent before the export has been applied.
  void doExport(RequestKind kind) {
    std::string name, content;
    if (kind == RequestKind::ExportBank) {
      name = files::kBankExportName;
      content = files::writeBank(mirror.bank);
    } else {
      name = files::registrationExportName(mirror.panel);
      content = files::writeRegistration(mirror.panel);
    }
    if (platform != Platform::Web) {
      host.saveFile(name, content);
      return;
    }
    std::vector<char> buf(content.size() * 2 + name.size() * 2 + 64);
    json::Writer w(buf.data(), buf.size());
    w.raw("{\"t\":\"download\",");
    w.key("name");
    w.string(name);
    w.raw(',');
    w.key("text");
    w.string(content);
    w.raw('}');
    if (!connected) return;
    flushBatch();
    host.sendToUi(w.view());
  }

  void snapshotEnd(int32_t token) {
    bool sendUi = token == 0;   // a snapshot the platform requested itself (resync): the UI resyncs too
    if (token != 0) {
      while (nRequests > 0 && static_cast<int32_t>(requests[0].token - token) <= 0) {
        const Request r = requests[0];
        for (int i = 1; i < nRequests; ++i) requests[i - 1] = requests[i];
        --nRequests;
        if (r.kind == RequestKind::Ui) sendUi = true;
        else if (r.kind == RequestKind::ExportBank || r.kind == RequestKind::ExportRegistration) doExport(r.kind);
      }
    }
    if (sendUi && connected) queueSnapshot();
  }

  void handleEvent(const Event& e) {
    switch (e.type) {
      case EventType::SnapshotBegin:
        inSnapshot = true;
        break;
      case EventType::SnapshotEnd:
        inSnapshot = false;
        snapshotEnd(e.value);
        break;
      case EventType::ParamChanged: {
        if (index(e.param) >= kNumParams) break;
        mirror.set(e.param, e.value);
        if (inSnapshot) break;
        queueParam(e.param, e.source);
        if (e.param == Param::TrimDrawbarLaw) {   // every drawbar's display string changes
          for (int f = 0; f < kNumDrawbars; ++f) queueParam(upperDrawbar(f), e.source);
          for (int f = 0; f < kNumDrawbars; ++f) queueParam(lowerDrawbar(f), e.source);
        }
        break;
      }
      case EventType::EditedChanged:
        mirror.edited = e.value != 0 ? 1 : 0;
        if (!inSnapshot) queueSimple("edited", "value", e.value, true);
        break;
      case EventType::CurrentSlot:
        if (e.value < 1 || e.value > kNumSlots) break;
        mirror.currentSlot = static_cast<uint8_t>(e.value);
        if (!inSnapshot) queueSimple("slot", "slot", e.value, false);
        break;
      case EventType::SlotName: {
        if (e.value < 1 || e.value > kNumSlots) break;
        NamedRegistration r;
        panel::readSlotEvent(e, r);
        NamedRegistration& m = mirror.bank[e.value - 1];
        const bool nameChanged = m.nameLen != r.nameLen || std::memcmp(m.name, r.name, r.nameLen) != 0;
        m = r;
        if (!inSnapshot && nameChanged) queueSlotName(e.value);
        break;
      }
      case EventType::PanelName:
        mirror.panel.nameLen = e.textLen <= kNameMaxChars ? e.textLen : static_cast<uint8_t>(kNameMaxChars);
        std::memset(mirror.panel.name, 0, sizeof mirror.panel.name);
        std::memcpy(mirror.panel.name, e.text, mirror.panel.nameLen);
        if (!inSnapshot) queuePanelName();
        break;
      case EventType::Notice: {
        char buf[text::kMaxDisplayBytes];
        const std::size_t n = text::noticeTextTo(static_cast<NoticeKind>(e.value), e.value2, buf, sizeof buf);
        if (n > 0) raiseNotice(std::string_view(buf, n));
        break;
      }
      case EventType::EventsLost:
        inSnapshot = false;
        requestSnapshot(connected ? RequestKind::Ui : RequestKind::Mirror);
        break;
      case EventType::StateChanged:
      case EventType::GestureBegin:
      case EventType::GestureEnd:
      case EventType::None:
        break;
    }
  }

  // --- UI -> core ---
  bool stringField(const json::Node& root, const char* key, char* out, std::size_t cap, std::size_t& n) {
    const json::Node* v = doc.member(root, key);
    if (v == nullptr || v->type != json::Type::String) return false;
    n = doc.decodeStringTo(*v, out, cap);
    return true;
  }
  bool intField(const json::Node& root, const char* key, int& out) {
    const json::Node* v = doc.member(root, key);
    int64_t x = 0;
    if (v == nullptr || !doc.toInt(*v, x)) return false;
    out = x < -1000000 ? -1000000 : (x > 1000000 ? 1000000 : static_cast<int>(x));
    return true;
  }
  bool paramField(const json::Node& root, Param& p) {
    char key[32];
    std::size_t n = 0;
    if (!stringField(root, "field", key, sizeof key - 1, n)) return false;
    key[n] = '\0';
    return paramFromKey(key, p);
  }

  void handleUiMessage(std::string_view json);

  void importFile(std::string_view fileName, const uint8_t* bytes, std::size_t len) {
    const std::string_view base = text::baseName(fileName);
    if (bytes == nullptr && len > 0) {
      raiseNotice(text::couldNotRead(base));
      return;
    }
    const files::ParseResult r = files::parse(base, bytes, len);
    if (!r.ok) {
      raiseNotice(text::notVtx3File(base));
      return;
    }
    if (r.kind == files::FileKind::Registration) {
      Command c;
      c.type = CommandType::LoadRegistration;
      c.source = Source::File;
      c.payload.reg = r.reg;
      send(c);
      raiseNotice(text::loadedFile(base));
      return;
    }
    send(Command::simple(CommandType::LoadBankBegin, 0, 0, Source::File));
    for (int s = 1; s <= kNumSlots; ++s) {
      Command c = Command::simple(CommandType::LoadBankPart, s, 0, Source::File);
      c.payload.reg = r.bank[s - 1];
      send(c);
    }
    send(Command::simple(CommandType::LoadBankCommit, 0, 0, Source::File));
    raiseNotice(text::bankLoadedFrom(base));
  }

  Instrument& inst;
  Platform platform;
  BridgeHost& host;
  std::unique_ptr<char[]> batchBuf;
  std::unique_ptr<char[]> msgBuf;
  json::Writer batch;
  json::Writer msg;
  int batchCount = 0;
  bool connected = false;
  bool inSnapshot = false;
  CoreState mirror{};
  Request requests[kMaxRequests]{};
  int nRequests = 0;
  int32_t nextToken = 1;
  std::vector<Command> outbox;
  std::size_t outboxHead = 0;
  Status status[3];
  std::string pendingNotice;
  json::Document doc;
};

void Bridge::Impl::handleUiMessage(std::string_view json) {
  if (!doc.parse(json, 16)) return;
  const json::Node& root = doc.root();
  if (root.type != json::Type::Object) return;
  char t[32];
  std::size_t tn = 0;
  if (!stringField(root, "t", t, sizeof t, tn)) return;
  const std::string_view type(t, tn);
  Param p = Param::U1;
  int a = 0, b = 0;

  if (type == "hello") {
    connected = true;
    requestSnapshot(RequestKind::Ui);
  } else if (type == "set") {
    if (paramField(root, p) && intField(root, "value", a)) send(Command::setParam(p, a, Source::Panel));
  } else if (type == "gesture") {
    char phase[16];
    std::size_t n = 0;
    if (!paramField(root, p) || !stringField(root, "phase", phase, sizeof phase, n)) return;
    const std::string_view ph(phase, n);
    if (ph != "begin" && ph != "end") return;
    Command c = Command::simple(ph == "begin" ? CommandType::GestureBegin : CommandType::GestureEnd);
    c.param = p;
    send(c);
  } else if (type == "type") {
    char typed[256];
    std::size_t n = 0;
    if (!paramField(root, p) || !stringField(root, "text", typed, sizeof typed, n)) return;
    int v = 0;
    if (text::parseTyped(p, std::string_view(typed, n), v)) send(Command::setParam(p, v, Source::Panel));
  } else if (type == "reset_trim") {
    if (paramField(root, p) && isTrim(p)) {
      Command c = Command::simple(CommandType::ResetTrim);
      c.param = p;
      send(c);
    }
  } else if (type == "reset_all_trims") {
    send(Command::simple(CommandType::ResetAllTrims));
  } else if (type == "select_slot") {
    if (intField(root, "slot", a)) send(Command::simple(CommandType::SelectSlot, a, 0, Source::Panel));
  } else if (type == "prev_slot") {
    send(Command::simple(CommandType::SelectPrevSlot));
  } else if (type == "next_slot") {
    send(Command::simple(CommandType::SelectNextSlot));
  } else if (type == "store") {
    send(Command::simple(CommandType::Store));
  } else if (type == "store_here") {
    if (intField(root, "slot", a)) send(Command::simple(CommandType::StoreHere, a));
  } else if (type == "rename") {
    char raw[Command::kMaxTextBytes];
    std::size_t n = 0;
    if (intField(root, "slot", a) && stringField(root, "text", raw, sizeof raw, n)) send(Command::rename(a, raw, n));
  } else if (type == "copy_slot") {
    if (intField(root, "from", a) && intField(root, "to", b)) send(Command::simple(CommandType::CopySlot, a, b));
  } else if (type == "import") {
    const json::Node* name = doc.member(root, "name");
    const json::Node* data = doc.member(root, "data");
    if (name == nullptr || name->type != json::Type::String || data == nullptr || data->type != json::Type::String)
      return;
    std::string fileName, b64;
    doc.decodeString(*name, fileName);
    doc.decodeString(*data, b64);
    std::vector<uint8_t> bytes;
    if (!base64Decode(b64, bytes)) {
      raiseNotice(text::couldNotRead(text::baseName(fileName)));
      return;
    }
    importFile(fileName, bytes.data(), bytes.size());
  } else if (type == "file_read_error") {
    const json::Node* name = doc.member(root, "name");
    if (name == nullptr || name->type != json::Type::String) return;
    std::string fileName;
    doc.decodeString(*name, fileName);
    raiseNotice(text::couldNotRead(text::baseName(fileName)));
  } else if (type == "open_file") {
    host.openFileDialog();
  } else if (type == "export") {
    char what[16];
    std::size_t n = 0;
    if (!stringField(root, "what", what, sizeof what, n)) return;
    const std::string_view w(what, n);
    if (w == "bank") requestSnapshot(RequestKind::ExportBank);
    else if (w == "registration") requestSnapshot(RequestKind::ExportRegistration);
  } else if (type == "key") {
    const json::Node* on = doc.member(root, "on");
    if (!intField(root, "note", a) || on == nullptr) return;
    if (on->type != json::Type::True && on->type != json::Type::False) return;
    send(Command::keyboardNote(a, on->type == json::Type::True));
  } else if (type == "footswitch") {
    send(Command::simple(CommandType::KeyboardFootswitch, 0, 0, Source::Keyboard));
  } else if (type == "release_keys") {
    send(Command::simple(CommandType::ReleaseKeyboardKeys));
  } else if (type == "devices") {
    host.openDeviceSettings();
  }
  // "midi_enable" (web page only) and unknown messages: ignored.
}

// ---------------------------------------------------------------------------------------------------------

Bridge::Bridge(Instrument& instrument, Platform platform, BridgeHost& host)
    : impl_(new Impl(instrument, platform, host)) {}

Bridge::~Bridge() = default;

void Bridge::handleUiMessage(std::string_view json) { impl_->handleUiMessage(json); }

void Bridge::importFile(std::string_view fileName, const uint8_t* bytes, std::size_t len) {
  impl_->importFile(fileName, bytes, len);
}

void Bridge::fileReadError(std::string_view fileName) {
  impl_->raiseNotice(text::couldNotRead(text::baseName(fileName)));
}

void Bridge::handleEvent(const Event& e) { impl_->handleEvent(e); }

void Bridge::flush() {
  impl_->drainOutbox();
  impl_->flushBatch();
}

void Bridge::uiConnected() {
  impl_->connected = true;
  impl_->requestSnapshot(Impl::RequestKind::Ui);
}

void Bridge::uiDisconnected() {
  impl_->connected = false;
  impl_->batchCount = 0;
  impl_->batch.clear();
}

bool Bridge::connected() const { return impl_->connected; }

void Bridge::notice(std::string_view text) { impl_->raiseNotice(text); }

void Bridge::setStatus(StatusKind kind, bool active, std::string_view text) {
  const int k = static_cast<int>(kind);
  if (k < 0 || k > 2) return;
  Impl::Status& s = impl_->status[k];
  const std::string_view t = capText(text, kTextBytes);
  if (s.active == active && (!active || s.text == t)) return;
  s.active = active;
  if (active) s.text.assign(t);
  else s.text.clear();
  impl_->queueStatus();
}

}  // namespace vtx3

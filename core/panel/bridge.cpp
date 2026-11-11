// UI bridge codec (docs/ARCHITECTURE.md "UI bridge protocol"). Zero stub with the final interface; filled by
// slice S6/S7.
#include "vcx3/bridge.h"

namespace vcx3 {

struct Bridge::Impl {
  Impl(Instrument& i, Platform p, BridgeHost& h) : inst(i), platform(p), host(h) {}
  Instrument& inst;
  Platform platform;
  BridgeHost& host;
};

Bridge::Bridge(Instrument& instrument, Platform platform, BridgeHost& host)
    : impl_(new Impl(instrument, platform, host)) {}

Bridge::~Bridge() = default;

void Bridge::handleUiMessage(std::string_view) {}

void Bridge::importFile(std::string_view, const uint8_t*, std::size_t) {}

void Bridge::handleEvent(const Event&) {}

void Bridge::uiConnected() {}

void Bridge::uiDisconnected() {}

void Bridge::notice(std::string_view) {}

void Bridge::setStatus(StatusKind, bool, std::string_view) {}

}  // namespace vcx3

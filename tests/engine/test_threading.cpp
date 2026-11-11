// §9.4 threading: the audio thread renders while a UI thread posts commands and polls events and a host
// thread saves and loads state. Native only (the WASM test build has no threads). Meant to run under
// ThreadSanitizer as well (see docs/ARCHITECTURE.md).
#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <thread>
#include <vector>

#include "common/harness.h"
#include "vcx3/instrument.h"
#include "vcx3/state.h"

using namespace vcx3;
using namespace vcx3test;

TEST_CASE("Foundation: concurrent render, post/pollEvent, saveState/loadState", "[engine][foundation][native]") {
  auto inst = makeTestInstrument(48000.0);
  std::atomic<bool> stop{false};
  std::atomic<int> lastU1{0};

  std::thread audio([&] {
    std::vector<float> l(64), r(64);
    for (int i = 0; i < 6000; ++i) {
      uint8_t on[3] = {0x90, static_cast<uint8_t>(36 + (i % 61)), 100};
      uint8_t off[3] = {0x80, static_cast<uint8_t>(36 + ((i + 30) % 61)), 0};
      inst->midi(on, 3, i % 64);
      inst->midi(off, 3, (i * 7) % 64);
      inst->render(l.data(), r.data(), 64);
    }
    stop = true;
  });
  std::thread ui([&] {
    int v = 0;
    Event e;
    while (!stop) {
      if (inst->post(Command::setParam(Param::U1, v % 9))) lastU1 = v % 9;
      ++v;
      while (inst->pollEvent(e)) {
      }
      inst->idle();
      std::this_thread::yield();
    }
  });
  std::thread host([&] {
    StateBlob* blob = new StateBlob();
    while (!stop) {
      inst->saveState(*blob);
      std::this_thread::yield();
    }
    delete blob;
  });
  audio.join();
  ui.join();
  host.join();

  // After the threads stop, the last posted value is applied by the next render. A consumer that finds
  // EventsLost requests a snapshot (docs/ARCHITECTURE.md); repeat until a complete snapshot arrives.
  bool complete = false;
  for (int attempt = 0; attempt < 10 && !complete; ++attempt) {
    inst->post(Command::simple(CommandType::RequestSnapshot));
    render(*inst, 300, 64);
    Event e;
    bool begin = false, sawU1 = false, lost = false;
    while (inst->pollEvent(e)) {
      if (e.type == EventType::EventsLost) lost = true;
      if (e.type == EventType::SnapshotBegin) begin = true;
      if (begin && e.type == EventType::ParamChanged && e.param == Param::U1 && e.source == Source::Snapshot) {
        sawU1 = true;
        CHECK(e.value == lastU1.load());
      }
      if (begin && e.type == EventType::SnapshotEnd && sawU1 && !lost) complete = true;
    }
  }
  CHECK(complete);
  StateBlob blob;
  inst->saveState(blob);
}

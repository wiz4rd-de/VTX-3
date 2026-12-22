// The standalone's state-file logic (SPEC F-1, F-7, R-D2) with VTX3_STATE_DIR and a simulated clock: the
// standalone-specific parts of AC-F1.1 and AC-F7.1.
#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>

#include "StateFile.h"
#include "plugin_support.h"
#include "vtx3/text.h"

using vtx3::Command;
using vtx3::CommandType;
using vtx3::Param;
using vtx3::Source;
using vtx3plug::Processor;
using vtx3plug::SaveSchedule;
using vtx3plug::StateFile;
using vtx3plug::StateKeeper;
using namespace vtx3plugtest;
namespace fs = std::filesystem;

namespace {

void setStateDirEnv(const fs::path& dir) {
#if JUCE_WINDOWS
  _putenv_s("VTX3_STATE_DIR", dir.u8string().c_str());
#else
  setenv("VTX3_STATE_DIR", dir.u8string().c_str(), 1);
#endif
}

fs::path pathOf(const juce::File& f) { return fs::u8path(f.getFullPathName().toStdString()); }

std::vector<uint8_t> readAll(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

void writeAll(const fs::path& p, const std::string& bytes) {
  std::ofstream out(p, std::ios::binary);
  out << bytes;
}

// The standalone app's wiring of processor, state file and clock (StandaloneApp.cpp), without devices.
struct Rig {
  Processor proc{Processor::Kind::Standalone};
  int64_t now = 0;
  std::vector<std::string> notices;
  std::vector<std::pair<bool, std::string>> statuses;
  std::vector<std::string> ui;
  std::unique_ptr<StateKeeper> keeper;

  Rig() {
    StateKeeper::Hooks h;
    h.load = [this](const std::vector<uint8_t>& b) { return proc.loadStateBytes(b.data(), b.size()); };
    h.save = [this] { return proc.saveStateBytes(); };
    h.notice = [this](const std::string& t) {
      notices.push_back(t);
      proc.bridge().notice(t);
    };
    h.status = [this](bool on, const std::string& t) {
      statuses.emplace_back(on, t);
      proc.bridge().setStatus(vtx3::StatusKind::CouldNotSaveState, on, t);
    };
    keeper = std::make_unique<StateKeeper>(StateFile(vtx3plug::stateDirectory()), std::move(h));
    proc.onStateChanged = [this] { keeper->changed(now); };
    proc.onPump = [this] { keeper->tick(now); };
    proc.onUiMessage = [this](const std::string& m) { ui.push_back(m); };
    keeper->startup();
    proc.pump();
  }
  // Message-thread ticks at 60 Hz of simulated time (no audio: the core applies input in idle()).
  void advance(int64_t ms) {
    for (int64_t t = 0; t < ms; t += 16) {
      now += 16;
      proc.pump();
    }
  }
  void quit() {
    proc.quiesce();
    keeper->quit(now);
  }
  bool uiShows(const std::string& needle) const {
    for (const auto& m : ui)
      if (m.find(needle) != std::string::npos) return true;
    return false;
  }
};

}  // namespace

TEST_CASE("AC-F1.1 standalone: test builds read the state directory from VTX3_STATE_DIR", "[plugin][standalone]") {
  const fs::path dir = pathOf(freshTempDir("statedir"));
  setStateDirEnv(dir);
  CHECK(vtx3plug::stateDirectory() == dir);
  StateFile f(dir);
  CHECK(f.statePath() == dir / "state.bin");
  CHECK(f.badPath() == dir / "state.bad");
}

TEST_CASE("AC-F1.1 standalone: a state saved on slot 5 returns at the next start", "[plugin][standalone]") {
  const fs::path dir = pathOf(freshTempDir("slot5"));
  setStateDirEnv(dir);
  std::vector<uint8_t> savedState;
  {
    Rig first;
    CHECK_FALSE(fs::exists(dir / "state.bin"));  // first run: nothing to load
    first.proc.handleUiMessage(R"({"t":"select_slot","slot":5})");
    first.advance(100);
    REQUIRE(first.proc.getCurrentProgram() == 4);
    first.quit();
    savedState = stateOf(first.proc);
  }
  REQUIRE(fs::exists(dir / "state.bin"));
  Rig second;
  CHECK(second.proc.getCurrentProgram() == 4);
  CHECK(stateOf(second.proc) == savedState);
  CHECK(second.notices.empty());
  CHECK_FALSE(fs::exists(dir / "state.bad"));
}

TEST_CASE("AC-F1.1 standalone: a corrupt state.bin is renamed to state.bad and the reset notice shows",
          "[plugin][standalone]") {
  const fs::path dir = pathOf(freshTempDir("corrupt"));
  setStateDirEnv(dir);
  writeAll(dir / "state.bad", "an older bad state");
  writeAll(dir / "state.bin", "VTX3 this is not a valid state blob");
  Rig rig;
  CHECK_FALSE(fs::exists(dir / "state.bin"));
  REQUIRE(fs::exists(dir / "state.bad"));
  const auto bad = readAll(dir / "state.bad");
  CHECK(std::string(bad.begin(), bad.end()) == "VTX3 this is not a valid state blob");  // replaces the older one
  CHECK(rig.proc.getCurrentProgram() == 0);                   // first-run state: slot 1
  CHECK(rig.proc.coreValue(Param::KeyboardPlay) == 1);
  rig.proc.handleUiMessage(R"({"t":"hello","v":1})");
  rig.advance(50);
  CHECK(rig.uiShows("State was reset."));
}

TEST_CASE("AC-F1.1 standalone: an unreadable state.bin is moved aside with the reset notice", "[plugin][standalone]") {
  const fs::path dir = pathOf(freshTempDir("unreadable"));
  setStateDirEnv(dir);
  fs::create_directories(dir / "state.bin");  // exists but cannot be read as a file
  Rig rig;
  CHECK_FALSE(fs::exists(dir / "state.bin"));
  CHECK(fs::exists(dir / "state.bad"));
  REQUIRE(rig.notices.size() == 1);
  CHECK(rig.notices[0] == vtx3::text::noticeText(vtx3::NoticeKind::StateReset, 0));
  CHECK(rig.notices[0] == "State was reset.");
}

TEST_CASE("AC-F7.1 standalone: a drawbar edit and a STORE, quit within 1 s, return at the next start",
          "[plugin][standalone]") {
  const fs::path dir = pathOf(freshTempDir("store-quit"));
  setStateDirEnv(dir);
  std::vector<uint8_t> before;
  {
    Rig rig;
    rig.proc.handleUiMessage(R"({"t":"set","field":"u_8","value":3})");
    rig.proc.handleUiMessage(R"({"t":"store"})");
    rig.advance(400);
    CHECK_FALSE(fs::exists(dir / "state.bin"));  // not due yet (1 s after the last change)
    rig.quit();                                   // quit at 0.4 s
    before = stateOf(rig.proc);
    CHECK(rig.proc.coreValue(Param::U3) == 3);
  }
  REQUIRE(fs::exists(dir / "state.bin"));
  Rig again;
  CHECK(stateOf(again.proc) == before);
  CHECK(again.proc.coreValue(Param::U3) == 3);
  // The stored slot 1 carries the edit too: selecting it again keeps the drawbar.
  again.proc.handleUiMessage(R"({"t":"select_slot","slot":1})");
  again.advance(50);
  CHECK(again.proc.coreValue(Param::U3) == 3);
}

TEST_CASE("AC-F7.1 standalone: saves 1 s after the last change and at least every 5 s while changes continue",
          "[plugin][standalone]") {
  SaveSchedule s;
  CHECK_FALSE(s.due(0));
  s.changed(0);
  CHECK_FALSE(s.due(999));
  CHECK(s.due(1000));
  s.saved();
  CHECK_FALSE(s.due(5000));
  // A change every 300 ms: never 1 s quiet, so the 5 s bound applies.
  int64_t t = 10000;
  s.changed(t);
  int64_t firstSave = -1;
  for (int64_t now = t; now <= t + 8000; now += 100) {
    if (now % 300 == 0) s.changed(now);
    if (s.due(now)) {
      firstSave = now;
      break;
    }
  }
  CHECK(firstSave == t + 5000);

  // Through the processor: a change is saved 1 s later without quitting.
  const fs::path dir = pathOf(freshTempDir("timing"));
  setStateDirEnv(dir);
  Rig rig;
  rig.proc.handleUiMessage(R"({"t":"set","field":"perc_vol","value":17})");
  rig.advance(900);
  CHECK_FALSE(fs::exists(dir / "state.bin"));
  rig.advance(200);
  CHECK(fs::exists(dir / "state.bin"));
  CHECK(readAll(dir / "state.bin") == stateOf(rig.proc));
  CHECK_FALSE(fs::exists(rig.keeper->file().tempPath()));
}

TEST_CASE("AC-F7.1 standalone: a failed write keeps the previous state.bin and shows the status line and message",
          "[plugin][standalone]") {
  const fs::path dir = pathOf(freshTempDir("fail"));
  setStateDirEnv(dir);
  Rig rig;
  rig.proc.handleUiMessage(R"({"t":"set","field":"perc_vol","value":17})");
  rig.advance(1100);
  REQUIRE(fs::exists(dir / "state.bin"));
  const auto good = readAll(dir / "state.bin");

  // The temporary file cannot be created (a directory occupies its path).
  fs::create_directories(rig.keeper->file().tempPath());
  rig.proc.handleUiMessage(R"({"t":"hello","v":1})");
  rig.proc.handleUiMessage(R"({"t":"set","field":"perc_vol","value":18})");
  rig.advance(1100);
  CHECK(readAll(dir / "state.bin") == good);  // previous state intact
  CHECK(rig.keeper->failing());
  REQUIRE(rig.notices.size() == 1);
  const std::string prefix = "Could not save state: ";
  CHECK(rig.notices[0].rfind(prefix, 0) == 0);
  CHECK(rig.notices[0].size() > prefix.size());
  REQUIRE(!rig.statuses.empty());
  CHECK(rig.statuses.back().first);
  CHECK(rig.statuses.back().second == rig.notices[0]);
  CHECK(rig.uiShows(R"("kind":"save_failed")"));

  // Still failing: retried on the same schedule, no second notice, the status stays.
  rig.proc.handleUiMessage(R"({"t":"set","field":"perc_vol","value":19})");
  rig.advance(2500);
  CHECK(rig.notices.size() == 1);
  CHECK(rig.keeper->failing());
  CHECK(readAll(dir / "state.bin") == good);

  // The obstacle goes away: the retry succeeds and the status message clears.
  fs::remove_all(rig.keeper->file().tempPath());
  rig.advance(1100);
  CHECK_FALSE(rig.keeper->failing());
  CHECK_FALSE(rig.statuses.back().first);
  CHECK(readAll(dir / "state.bin") == stateOf(rig.proc));
}

TEST_CASE("AC-F7.1 standalone: a state directory that cannot be created fails with the OS reason and keeps running",
          "[plugin][standalone]") {
  const fs::path base = pathOf(freshTempDir("nodir"));
  writeAll(base / "file", "x");
  setStateDirEnv(base / "file" / "VTX-3");
  Rig rig;
  rig.proc.handleUiMessage(R"({"t":"set","field":"perc_vol","value":17})");
  rig.advance(1100);
  REQUIRE(rig.notices.size() == 1);
  CHECK(rig.notices[0].rfind("Could not save state: ", 0) == 0);
  CHECK(rig.keeper->failing());
  CHECK(rig.proc.coreValue(Param::PV) == 17);  // VTX-3 keeps running
  rig.quit();                                  // the quit save fails too, without a second notice
  CHECK(rig.notices.size() == 1);
}

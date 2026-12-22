// Standalone state persistence (SPEC F-1, F-7, R-D2): `state.bin` in the per-OS directory (test builds:
// VTX3_STATE_DIR), `state.bad` for a state that failed to load, saving 1 s after the last change, at least
// every 5 s during continuous changes and on quit, through a temporary file renamed over `state.bin`.
// Independent of the GUI so that tests drive it with a simulated clock.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace vtx3plug {

// R-D2: ~/Library/Application Support/VTX-3 (macOS), %APPDATA%\VTX-3 (Windows), ~/.config/VTX-3 (Linux); test
// builds (VTX3_STANDALONE_TEST_BUILD) use $VTX3_STATE_DIR when it is set.
std::filesystem::path stateDirectory();

class StateFile {
public:
  explicit StateFile(std::filesystem::path dir);

  const std::filesystem::path& dir() const { return dir_; }
  std::filesystem::path statePath() const { return dir_ / "state.bin"; }
  std::filesystem::path badPath() const { return dir_ / "state.bad"; }
  // The temporary file of this process (two standalone processes may save at the same time, §3).
  std::filesystem::path tempPath() const;

  enum class Read { Missing, Ok, Unreadable };
  // Reads at most maxBytes of state.bin.
  Read read(std::vector<uint8_t>& out, std::size_t maxBytes) const;
  // Renames state.bin to state.bad, replacing an older state.bad (F-1).
  void moveToBad() const;
  // Creates the directory if missing, writes the temporary file and renames it over state.bin (F-7).
  // Returns "" on success, else the operating system's error text. state.bin is untouched on failure.
  std::string write(const std::vector<uint8_t>& bytes) const;

private:
  std::filesystem::path dir_;
};

// F-7 timing: due 1 s after the last change, or 5 s after the first unsaved change while changes continue.
// A failed save is retried on the same schedule (as if the failure were a new change).
class SaveSchedule {
public:
  static constexpr int64_t kQuietMs = 1000;
  static constexpr int64_t kMaxMs = 5000;

  void changed(int64_t nowMs);
  bool due(int64_t nowMs) const;
  bool pending() const { return dirty_; }
  void saved() { dirty_ = false; }
  void failed(int64_t nowMs);

private:
  bool dirty_ = false;
  int64_t first_ = 0;
  int64_t last_ = 0;
};

// Ties StateFile and SaveSchedule to the core: F-1 at startup, F-7 afterwards, with the notice and the
// status message of a failing save (§5.3, §5.5).
class StateKeeper {
public:
  struct Hooks {
    // Loads state bytes into the core; false when they fail §4.7 (the core then resets with the notice).
    std::function<bool(const std::vector<uint8_t>&)> load;
    // The current state blob.
    std::function<std::vector<uint8_t>()> save;
    // A notice (§5.3) and the "Could not save state" status message (on/off, text).
    std::function<void(const std::string&)> notice;
    std::function<void(bool, const std::string&)> status;
  };

  StateKeeper(StateFile file, Hooks hooks);

  // F-1: loads state.bin. A state.bin that cannot be read or fails §4.7 is renamed to state.bad and the
  // first-run state stays, with the notice "State was reset.".
  void startup();
  // A value saved in state changed (the core's StateChanged event).
  void changed(int64_t nowMs) { schedule_.changed(nowMs); }
  // Timer: saves when due.
  void tick(int64_t nowMs);
  // On quit: saves now.
  void quit(int64_t nowMs) { save(nowMs); }

  bool failing() const { return failing_; }
  bool pending() const { return schedule_.pending(); }
  const StateFile& file() const { return file_; }

private:
  void save(int64_t nowMs);

  StateFile file_;
  Hooks hooks_;
  SaveSchedule schedule_;
  bool failing_ = false;
  std::string failText_;
};

}  // namespace vtx3plug

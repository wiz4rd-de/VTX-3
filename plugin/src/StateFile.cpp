#include "StateFile.h"

#include <cerrno>
#include <cstdio>
#include <system_error>

#include <juce_core/juce_core.h>

#include "vtx3/event.h"
#include "vtx3/state.h"
#include "vtx3/text.h"

#if JUCE_WINDOWS
 #include <process.h>
#else
 #include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace vtx3plug {

namespace {

fs::path fromJuce(const juce::String& s) { return fs::u8path(s.toStdString()); }

std::FILE* openFile(const fs::path& p, bool write) {
#if JUCE_WINDOWS
  return _wfopen(p.c_str(), write ? L"wb" : L"rb");
#else
  return std::fopen(p.c_str(), write ? "wb" : "rb");
#endif
}

std::string errnoText(int e) { return std::generic_category().message(e); }

long processId() {
#if JUCE_WINDOWS
  return static_cast<long>(_getpid());
#else
  return static_cast<long>(getpid());
#endif
}

}  // namespace

fs::path stateDirectory() {
#if VTX3_STANDALONE_TEST_BUILD
  const juce::String env = juce::SystemStats::getEnvironmentVariable("VTX3_STATE_DIR", {});
  if (env.isNotEmpty()) return fromJuce(env);
#endif
#if JUCE_MAC
  const juce::File base =
      juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Application Support");
#elif JUCE_WINDOWS
  const juce::File base = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
#else
  const juce::File base("~/.config");
#endif
  return fromJuce(base.getChildFile("VTX-3").getFullPathName());
}

// ---------------------------------------------------------------------------------------------------------

StateFile::StateFile(fs::path dir) : dir_(std::move(dir)) {}

fs::path StateFile::tempPath() const { return dir_ / ("state.bin.tmp-" + std::to_string(processId())); }

StateFile::Read StateFile::read(std::vector<uint8_t>& out, std::size_t maxBytes) const {
  out.clear();
  std::error_code ec;
  const fs::file_status st = fs::status(statePath(), ec);
  if (st.type() == fs::file_type::not_found) return Read::Missing;
  if (ec || st.type() != fs::file_type::regular) return Read::Unreadable;
  std::FILE* f = openFile(statePath(), false);
  if (f == nullptr) return Read::Unreadable;
  out.resize(maxBytes);
  const std::size_t n = std::fread(out.data(), 1, maxBytes, f);
  const bool bad = std::ferror(f) != 0;
  std::fclose(f);
  if (bad) {
    out.clear();
    return Read::Unreadable;
  }
  out.resize(n);
  return Read::Ok;
}

void StateFile::moveToBad() const {
  std::error_code ec;
  fs::rename(statePath(), badPath(), ec);
  if (ec) {
    fs::remove_all(badPath(), ec);
    fs::rename(statePath(), badPath(), ec);
  }
}

std::string StateFile::write(const std::vector<uint8_t>& bytes) const {
  std::error_code ec;
  fs::create_directories(dir_, ec);
  if (ec) return ec.message();
  if (!fs::is_directory(dir_, ec)) return std::make_error_code(std::errc::not_a_directory).message();
  const fs::path tmp = tempPath();
  errno = 0;
  std::FILE* f = openFile(tmp, true);
  if (f == nullptr) return errnoText(errno != 0 ? errno : EIO);
  const std::size_t n = bytes.empty() ? 0 : std::fwrite(bytes.data(), 1, bytes.size(), f);
  int err = (n != bytes.size() || std::fflush(f) != 0) ? (errno != 0 ? errno : EIO) : 0;
  if (std::fclose(f) != 0 && err == 0) err = errno != 0 ? errno : EIO;
  if (err != 0) {
    fs::remove(tmp, ec);
    return errnoText(err);
  }
  fs::rename(tmp, statePath(), ec);
  if (ec) {
    const std::string why = ec.message();
    std::error_code ignored;
    fs::remove(tmp, ignored);
    return why;
  }
  return {};
}

// ---------------------------------------------------------------------------------------------------------

void SaveSchedule::changed(int64_t nowMs) {
  if (!dirty_) first_ = nowMs;
  dirty_ = true;
  last_ = nowMs;
}

bool SaveSchedule::due(int64_t nowMs) const {
  return dirty_ && (nowMs - last_ >= kQuietMs || nowMs - first_ >= kMaxMs);
}

void SaveSchedule::failed(int64_t nowMs) {
  dirty_ = true;
  first_ = nowMs;
  last_ = nowMs;
}

// ---------------------------------------------------------------------------------------------------------

StateKeeper::StateKeeper(StateFile file, Hooks hooks) : file_(std::move(file)), hooks_(std::move(hooks)) {}

void StateKeeper::startup() {
  std::vector<uint8_t> bytes;
  // One byte more than a blob can hold: a longer file is not a readable state (StateBlob::kCapacity).
  switch (file_.read(bytes, vtx3::StateBlob::kCapacity + 1)) {
    case StateFile::Read::Missing:
      return;  // first run: the first-run state stays (R-D4)
    case StateFile::Read::Ok:
      if (!hooks_.load(bytes)) file_.moveToBad();  // the core reset with the notice
      return;
    case StateFile::Read::Unreadable:
      file_.moveToBad();
      hooks_.notice(vtx3::text::noticeText(vtx3::NoticeKind::StateReset, 0));
      return;
  }
}

void StateKeeper::tick(int64_t nowMs) {
  if (schedule_.due(nowMs)) save(nowMs);
}

void StateKeeper::save(int64_t nowMs) {
  const std::string err = file_.write(hooks_.save());
  if (err.empty()) {
    schedule_.saved();
    if (failing_) {
      failing_ = false;
      failText_.clear();
      hooks_.status(false, {});
    }
    return;
  }
  schedule_.failed(nowMs);
  const std::string text = vtx3::text::couldNotSaveState(err);
  if (!failing_) {
    failing_ = true;
    hooks_.notice(text);  // once, when saving starts failing (F-7)
  }
  if (text != failText_) {
    failText_ = text;
    hooks_.status(true, text);
  }
}

}  // namespace vtx3plug

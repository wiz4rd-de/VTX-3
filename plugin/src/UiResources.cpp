#include "UiResources.h"

#include <map>
#include <mutex>
#include <vector>

#include "Vtx3UiData.h"

namespace vtx3plug::ui {

namespace {

struct Bundle {
  std::map<juce::String, std::vector<std::byte>> files;
};

const Bundle& bundle() {
  static Bundle b;
  static std::once_flag once;
  std::call_once(once, [] {
    juce::MemoryInputStream in(vtx3_ui::ui_bundle_zip, static_cast<size_t>(vtx3_ui::ui_bundle_zipSize), false);
    juce::ZipFile zip(in);
    for (int i = 0; i < zip.getNumEntries(); ++i) {
      const juce::ZipFile::ZipEntry* e = zip.getEntry(i);
      if (e == nullptr || e->filename.endsWithChar('/')) continue;
      std::unique_ptr<juce::InputStream> s(zip.createStreamForEntry(i));
      if (s == nullptr) continue;
      juce::MemoryBlock data;
      s->readIntoMemoryBlock(data);
      const auto* p = static_cast<const std::byte*>(data.getData());
      b.files[e->filename] = std::vector<std::byte>(p, p + data.getSize());
    }
  });
  return b;
}

}  // namespace

juce::String mimeTypeFor(const juce::String& path) {
  const juce::String ext = path.fromLastOccurrenceOf(".", false, false).toLowerCase();
  if (ext == "html" || ext == "htm") return "text/html";
  if (ext == "js" || ext == "mjs") return "text/javascript";
  if (ext == "css") return "text/css";
  if (ext == "json" || ext == "map") return "application/json";
  if (ext == "woff2") return "font/woff2";
  if (ext == "woff") return "font/woff";
  if (ext == "svg") return "image/svg+xml";
  if (ext == "wasm") return "application/wasm";
  if (ext == "txt") return "text/plain";
  return "application/octet-stream";
}

std::optional<juce::WebBrowserComponent::Resource> resource(const juce::String& path) {
  juce::String p = path.upToFirstOccurrenceOf("?", false, false).upToFirstOccurrenceOf("#", false, false);
  p = juce::URL::removeEscapeChars(p);
  while (p.startsWithChar('/')) p = p.substring(1);
  if (p.isEmpty()) p = "index.html";
  const Bundle& b = bundle();
  const auto it = b.files.find(p);
  if (it == b.files.end()) return std::nullopt;
  return juce::WebBrowserComponent::Resource{it->second, mimeTypeFor(p)};
}

int fileCount() { return static_cast<int>(bundle().files.size()); }

}  // namespace vtx3plug::ui

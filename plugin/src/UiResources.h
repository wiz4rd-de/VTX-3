// The UI bundle (ui/dist) embedded in the binary as one zip (plugin/cmake/pack_ui.cmake) and served to the
// WebBrowserComponent through JUCE's resource provider (SPEC §9.4): no HTTP server, no file paths.
#pragma once

#include <optional>

#include <juce_gui_extra/juce_gui_extra.h>

namespace vtx3plug::ui {

// The resource for a request path of the resource provider ("/" = index.html; query and fragment ignored).
// Thread-safe; the archive is unpacked once, on first use.
std::optional<juce::WebBrowserComponent::Resource> resource(const juce::String& path);

// MIME type by file extension.
juce::String mimeTypeFor(const juce::String& path);

// Number of files in the embedded bundle (tests).
int fileCount();

}  // namespace vtx3plug::ui

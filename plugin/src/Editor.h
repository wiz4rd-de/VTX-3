// The editor: one WebBrowserComponent showing the embedded Svelte UI (SPEC §9.4), connected to the core's
// bridge codec through JUCE's native integration (event "vtx3" in both directions, docs/ARCHITECTURE.md
// §12). Zoom as SPEC §4.4; the §5.6 fallback label when the platform's web view is missing.
#pragma once

#include <memory>
#include <string_view>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

namespace vtx3plug {

class Processor;

class Editor final : public juce::AudioProcessorEditor {
public:
  explicit Editor(Processor& p);
  ~Editor() override;

  void paint(juce::Graphics& g) override;
  void resized() override;

  // One JSON message to the UI.
  void sendToUi(std::string_view json);
  // A zoom percentage was selected in Settings (0 = Fit, which keeps the current size).
  void zoomSelected(int percent);
  // Sets the window to a scale (per mille) without treating it as a manual resize.
  void applyScale(int perMille);
  // Single / Dual changed (F-6): the window takes the width of the mode's canvas at the same scale.
  void modeChanged();
  // Half a second after a mode change: takes the size the host really granted. (Public for the tests, which run
  // no message loop.)
  void settle();
  // True while the editor itself sets its size (as opposed to the host or the window frame).
  bool applyingSize() const { return applyingSize_; }

  bool hasWebView() const { return browser_ != nullptr; }

  static const char* fallbackText() {
    return "VTX-3 needs Microsoft Edge WebView2 / WebKitGTK to show its panel.";
  }

private:
  void applyLimits();
  void setOwnSize(int w, int h);
  void setScale(int perMille);

  Processor& proc_;
  std::unique_ptr<juce::WebBrowserComponent> browser_;
  juce::Label fallback_;
  bool dual_;
  bool applyingSize_ = false;
  int settling_ = 0;  // mode changes whose new size the host may not have answered yet
  int scale_ = 1000;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Editor)
};

}  // namespace vtx3plug

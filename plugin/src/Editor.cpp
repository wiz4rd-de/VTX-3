#include "Editor.h"

#include "Processor.h"
#include "UiResources.h"
#include "Zoom.h"

namespace vtx3plug {

namespace {

const juce::Colour kBody{0xff1a1816};      // --body (§11)
const juce::Colour kLegend{0xffece8dc};    // --legend
constexpr const char* kEventId = "vtx3";   // native integration event, both directions (§12)

// Room left for the window's title bar or the host's frame when deciding whether a scale fits the screen.
constexpr int kFrameAllowance = 48;

juce::WebBrowserComponent::Options webViewOptions(Processor& proc) {
  using Options = juce::WebBrowserComponent::Options;
  Options o = Options{}
                  .withNativeIntegrationEnabled()
                  .withEventListener(kEventId,
                                     [&proc](const juce::var& payload) { proc.handleUiMessage(payload.toString()); })
                  .withResourceProvider([](const juce::String& path) { return ui::resource(path); });
#if JUCE_WINDOWS
  o = o.withBackend(Options::Backend::webview2)
          .withWinWebView2Options(Options::WinWebView2{}
                                      .withUserDataFolder(juce::File::getSpecialLocation(juce::File::tempDirectory)
                                                              .getChildFile("VTX-3-WebView2"))
                                      .withBackgroundColour(kBody)
                                      .withStatusBarDisabled()
                                      .withBuiltInErrorPageDisabled());
#endif
  return o;
}

// §5.6: is the platform's web view present? (WebView2 runtime on Windows, WebKitGTK on Linux.)
bool webViewAvailable(const juce::WebBrowserComponent::Options& o) {
#if JUCE_LINUX || JUCE_BSD
  juce::DynamicLibrary gtk, webkit;
  return juce::WebBrowserComponent::areOptionsSupported(o) && gtk.open("libgtk-3.so.0") &&
         (webkit.open("libwebkit2gtk-4.1.so.0") || webkit.open("libwebkit2gtk-4.0.so.37"));
#else
  return juce::WebBrowserComponent::areOptionsSupported(o);
#endif
}

juce::Rectangle<int> screenArea() {
  if (const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    return d->userBounds.toNearestIntEdges();
  return {0, 0, zoom::kCanvasW, zoom::kCanvasH + kFrameAllowance};
}

}  // namespace

Editor::Editor(Processor& p) : AudioProcessorEditor(p), proc_(p) {
  setOpaque(true);
  const auto options = webViewOptions(proc_);
  if (webViewAvailable(options)) {
    browser_ = std::make_unique<juce::WebBrowserComponent>(options);
    addAndMakeVisible(*browser_);
  } else {
    fallback_.setText(fallbackText(), juce::dontSendNotification);
    fallback_.setJustificationType(juce::Justification::centred);
    fallback_.setColour(juce::Label::textColourId, kLegend);
    fallback_.setFont(juce::FontOptions(18.0f));
    addAndMakeVisible(fallback_);
  }

  // §4.4 / §5.1: fixed aspect ratio, 700 x 240 ... 2800 x 960. No corner resizer: the native web view
  // would cover it; the host's or the standalone window's frame resizes the editor.
  setResizable(true, false);
  setResizeLimits(zoom::kMinW, zoom::kMinH, zoom::kMaxW, zoom::kMaxH);
  getConstrainer()->setFixedAspectRatio(static_cast<double>(zoom::kCanvasW) / zoom::kCanvasH);

  // The window reopens at its last scale; on the very first open, Fit picks 100 % or the largest step
  // that fits the screen. The chosen scale is saved in state (WindowScale).
  const juce::Rectangle<int> area = screenArea();
  const int saved = proc_.coreValue(vtx3::Param::WindowScale);
  const int s = zoom::openingScale(saved, proc_.coreValue(vtx3::Param::Zoom), area.getWidth(),
                                   area.getHeight() - kFrameAllowance);
  applyScale(s);
  if (saved != s) proc_.postCommand(vtx3::Command::setParam(vtx3::Param::WindowScale, s));

  proc_.editorOpened(*this);
  if (browser_ != nullptr) browser_->goToURL(juce::WebBrowserComponent::getResourceProviderRoot());
}

Editor::~Editor() { proc_.editorClosed(*this); }

void Editor::paint(juce::Graphics& g) { g.fillAll(kBody); }

void Editor::resized() {
  if (browser_ != nullptr) browser_->setBounds(getLocalBounds());
  fallback_.setBounds(getLocalBounds().reduced(16));
  if (applyingSize_) return;
  // A resize by hand sets the scale directly and selects Fit (§4.4). The constrainer keeps a resize by hand
  // within the limits; anything else (a window being torn down or hidden) is not a choice of scale.
  if (!isShowing() || getWidth() < zoom::kMinW || getHeight() < zoom::kMinH || getWidth() > zoom::kMaxW ||
      getHeight() > zoom::kMaxH)
    return;
  const int s = zoom::scaleForWidth(getWidth());
  if (s == scale_) return;
  scale_ = s;
  proc_.postCommand(vtx3::Command::setParam(vtx3::Param::WindowScale, s));
  if (proc_.coreValue(vtx3::Param::Zoom) != vtx3::kZoomFit)
    proc_.postCommand(vtx3::Command::setParam(vtx3::Param::Zoom, vtx3::kZoomFit));
}

void Editor::sendToUi(std::string_view json) {
  if (browser_ != nullptr)
    browser_->emitEventIfBrowserIsVisible(kEventId, juce::var(juce::String::fromUTF8(json.data(), static_cast<int>(json.size()))));
}

void Editor::zoomSelected(int percent) {
  if (percent == vtx3::kZoomFit) return;  // Fit keeps the window as it is
  const int s = percent * 10;
  applyScale(s);
  if (proc_.coreValue(vtx3::Param::WindowScale) != s)
    proc_.postCommand(vtx3::Command::setParam(vtx3::Param::WindowScale, s));
}

void Editor::applyScale(int perMille) {
  if (perMille <= 0) return;
  const zoom::Size z = zoom::sizeFor(perMille);
  scale_ = zoom::scaleForWidth(z.w);
  applyingSize_ = true;
  setSize(z.w, z.h);
  applyingSize_ = false;
}

}  // namespace vtx3plug

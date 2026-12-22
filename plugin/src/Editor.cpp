#include "Editor.h"

#include "Processor.h"
#include "UiResources.h"
#include "Zoom.h"

namespace vtx3plug {

namespace {

const juce::Colour kBody{0xff141110};      // --body (§11)
const juce::Colour kLegend{0xffece9e1};    // --legend
constexpr const char* kEventId = "vtx3";   // native integration event, both directions (§12)

// Room left for the window's title bar or the host's frame when deciding whether a scale fits the screen.
constexpr int kFrameAllowance = 48;

// Time a host gets to answer a new editor size before the editor looks at what it was given.
constexpr int kSettleMs = 500;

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

// Room for the editor on a display (nullptr: unknown).
juce::Rectangle<int> screenArea(const juce::Displays::Display* d) {
  if (d == nullptr) return {0, 0, zoom::kCanvasWDual, zoom::kCanvasH};
  return d->userBounds.toNearestIntEdges().withTrimmedBottom(kFrameAllowance);
}

bool isDual(const Processor& p) { return p.coreValue(vtx3::Param::Mode) == 1; }

}  // namespace

Editor::Editor(Processor& p) : AudioProcessorEditor(p), proc_(p), dual_(isDual(p)) {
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

  // §4.4 / §5.1: fixed aspect ratio of the mode's canvas, 50 ... 200 %. No corner resizer: the native web view
  // would cover it; the host's or the standalone window's frame resizes the editor.
  setResizable(true, false);
  applyLimits();

  // The window reopens at its last scale; on the very first open, Fit picks 100 % or the largest step
  // that fits the screen. The chosen scale is saved in state (WindowScale).
  const juce::Rectangle<int> area = screenArea(juce::Desktop::getInstance().getDisplays().getPrimaryDisplay());
  const int saved = proc_.coreValue(vtx3::Param::WindowScale);
  const int s = zoom::openingScale(saved, proc_.coreValue(vtx3::Param::Zoom), area.getWidth(),
                                   area.getHeight(), dual_);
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
  if (applyingSize_ || settling_ > 0) return;
  // A resize by hand sets the scale directly and selects Fit (§4.4). The constrainer keeps a resize by hand
  // within the limits; anything else (a window being torn down or hidden) is not a choice of scale.
  const zoom::Size min = zoom::sizeFor(zoom::kMinScale, dual_), max = zoom::sizeFor(zoom::kMaxScale, dual_);
  if (!isShowing() || getWidth() < min.w || getHeight() < min.h || getWidth() > max.w || getHeight() > max.h) return;
  const int s = zoom::scaleForWidth(getWidth(), dual_);
  if (s != scale_) setScale(s);
}

// A scale that was not picked as a percentage: saved, and Fit is selected.
void Editor::setScale(int perMille) {
  scale_ = perMille;
  proc_.postCommand(vtx3::Command::setParam(vtx3::Param::WindowScale, perMille));
  if (proc_.coreValue(vtx3::Param::Zoom) != vtx3::kZoomFit)
    proc_.postCommand(vtx3::Command::setParam(vtx3::Param::Zoom, vtx3::kZoomFit));
}

void Editor::modeChanged() {
  const bool dual = isDual(proc_);
  if (dual == dual_) return;
  dual_ = dual;
  // Dual is wider: if it does not fit on this screen at the current scale, it opens at a smaller one.
  const juce::Rectangle<int> area =
      screenArea(juce::Desktop::getInstance().getDisplays().getDisplayForRect(getScreenBounds()));
  const int s = zoom::modeChangeScale(scale_, area.getWidth(), area.getHeight(), dual_);
  if (s != scale_) setScale(s);
  applyLimits();
  applyScale(s);
  ++settling_;
  juce::Timer::callAfterDelay(kSettleMs, [safe = juce::Component::SafePointer<Editor>(this)] {
    if (safe != nullptr) safe->settle();
  });
}

// A host may refuse the new size, or grant only part of it. The panel then scales into the area the host left it
// (the page keeps its aspect ratio, §5.1) instead of being cut off, and the saved scale stays as it was.
void Editor::settle() {
  if (--settling_ > 0) return;
  const auto* parent = getParentComponent();
  if (parent == nullptr || !isShowing()) return;
  const juce::Rectangle<int> room = getLocalArea(parent, parent->getLocalBounds());
  if (room.getWidth() < getWidth() - 1 || room.getHeight() < getHeight() - 1)
    setOwnSize(room.getWidth(), room.getHeight());
}

void Editor::applyLimits() {
  const zoom::Size min = zoom::sizeFor(zoom::kMinScale, dual_), max = zoom::sizeFor(zoom::kMaxScale, dual_);
  // Changing the limits re-applies them to the current size, which is not a resize by hand.
  const juce::ScopedValueSetter<bool> own(applyingSize_, true);
  if (auto* c = getConstrainer()) c->setFixedAspectRatio(0.0);
  setResizeLimits(min.w, min.h, max.w, max.h);
  getConstrainer()->setFixedAspectRatio(static_cast<double>(zoom::canvasW(dual_)) / zoom::kCanvasH);
}

void Editor::setOwnSize(int w, int h) {
  const juce::ScopedValueSetter<bool> own(applyingSize_, true);
  setSize(w, h);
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
  const zoom::Size z = zoom::sizeFor(perMille, dual_);
  scale_ = zoom::scaleForWidth(z.w, dual_);
  setOwnSize(z.w, z.h);
}

}  // namespace vtx3plug

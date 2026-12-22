// Editor support: §4.4 zoom arithmetic, the embedded UI bundle (§9.4, AC-SC3), and editor close (R-K2).
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstring>

#include "Editor.h"
#include "UiResources.h"
#include "Zoom.h"
#include "plugin_support.h"

using namespace vtx3plug;
using vtx3plugtest::pumpIdle;

TEST_CASE("Zoom (SPEC 4.4): percentage x the mode's canvas, fixed limits, Fit on first open", "[plugin][zoom]") {
  constexpr bool kSingle = false, kDual = true;
  CHECK(zoom::sizeFor(1000, kSingle).w == 852);
  CHECK(zoom::sizeFor(1000, kSingle).h == 480);
  CHECK(zoom::sizeFor(500, kSingle).w == 426);
  CHECK(zoom::sizeFor(2000, kSingle).w == 1704);
  CHECK(zoom::sizeFor(1000, kDual).w == 1400);
  CHECK(zoom::sizeFor(1000, kDual).h == 480);
  CHECK(zoom::sizeFor(500, kDual).w == 700);
  CHECK(zoom::sizeFor(500, kDual).h == 240);
  CHECK(zoom::sizeFor(2000, kDual).w == 2800);
  CHECK(zoom::sizeFor(2000, kDual).h == 960);
  CHECK(zoom::sizeFor(1200, kDual).w == 1680);
  CHECK(zoom::sizeFor(1200, kDual).h == 576);
  CHECK(zoom::sizeFor(3000, kDual).w == 2800);  // clamped
  // First open with Fit: 100 % if it fits, else the largest 10 % step that fits, never below 50 %.
  CHECK(zoom::firstOpenScale(2560, 1400, kDual) == 1000);
  CHECK(zoom::firstOpenScale(1400, 480, kDual) == 1000);
  CHECK(zoom::firstOpenScale(1366, 720, kDual) == 900);
  CHECK(zoom::firstOpenScale(1366, 720, kSingle) == 1000);
  CHECK(zoom::firstOpenScale(1024, 700, kDual) == 700);
  CHECK(zoom::firstOpenScale(300, 200, kDual) == 500);
  // A manual resize sets the scale from the width.
  CHECK(zoom::scaleForWidth(2100, kDual) == 1500);
  CHECK(zoom::scaleForWidth(1234, kDual) == 881);
  CHECK(zoom::scaleForWidth(1278, kSingle) == 1500);
  CHECK(zoom::scaleForWidth(100, kDual) == 500);
  // The window reopens at its last scale; a zoom percentage without a saved scale; else first-open Fit.
  CHECK(zoom::openingScale(1234, 0, 1366, 720, kDual) == 1234);
  CHECK(zoom::openingScale(0, 150, 1366, 720, kDual) == 1500);
  CHECK(zoom::openingScale(0, 0, 1366, 720, kDual) == 900);
  // A mode change keeps the scale; Dual opens at the next 10 % step that fits when the screen is too narrow.
  CHECK(zoom::modeChangeScale(1000, 1920, 1032, kDual) == 1000);
  CHECK(zoom::modeChangeScale(1234, 1920, 1032, kDual) == 1234);
  CHECK(zoom::modeChangeScale(1500, 1920, 1032, kDual) == 1300);
  CHECK(zoom::modeChangeScale(1000, 1366, 720, kDual) == 900);
  CHECK(zoom::modeChangeScale(1000, 300, 200, kDual) == 500);
  CHECK(zoom::modeChangeScale(1300, 300, 200, kSingle) == 1300);
}

TEST_CASE("AC-SC3 the embedded UI bundle is served by the resource provider", "[plugin][ui]") {
  REQUIRE(ui::fileCount() > 0);
  const auto index = ui::resource("/");
  REQUIRE(index.has_value());
  CHECK(index->mimeType == "text/html");
  const std::string html(reinterpret_cast<const char*>(index->data.data()), index->data.size());
  CHECK(html.find("<title>VTX-3</title>") != std::string::npos);
  // Every asset the page references is in the bundle, with a usable MIME type.
  for (const char* needle : {"src=\"./", "href=\"./"}) {
    for (std::size_t pos = html.find(needle); pos != std::string::npos; pos = html.find(needle, pos + 1)) {
      const std::size_t start = pos + std::strlen(needle);
      const std::string path = html.substr(start, html.find('"', start) - start);
      const auto r = ui::resource("/" + juce::String(path));
      INFO(path);
      REQUIRE(r.has_value());
      CHECK(r->mimeType != "application/octet-stream");
    }
  }
  CHECK(ui::resource("/index.html?x=1").has_value());
  CHECK_FALSE(ui::resource("/does-not-exist.js").has_value());
  // The web build's files (web/build.sh -> ui/public -> ui/dist) are never embedded (plugin/CMakeLists.txt).
  for (const char* webOnly : {"/vtx3-core.js", "/vtx3-core.wasm", "/vtx3-core.wasm.map", "/vtx3-web.js",
                              "/vtx3-web-engine.js", "/vtx3-web-midi.js", "/vtx3-web-store.js"}) {
    INFO(webOnly);
    CHECK_FALSE(ui::resource(webOnly).has_value());
  }
  CHECK(ui::mimeTypeFor("a.js") == "text/javascript");
  CHECK(ui::mimeTypeFor("a.css") == "text/css");
  CHECK(ui::mimeTypeFor("a.woff2") == "font/woff2");
  CHECK(ui::mimeTypeFor("a.svg") == "image/svg+xml");
}

TEST_CASE("R-K2 closing the editor releases computer-keyboard notes and leaves the engine running", "[plugin]") {
  Processor p(Processor::Kind::Plugin);
  p.prepareToPlay(48000.0, 512);
  p.handleUiMessage(R"({"t":"set","field":"u_8","value":8})");
  p.handleUiMessage(R"({"t":"key","note":60,"on":true})");
  juce::AudioBuffer<float> buf(2, 512);
  juce::MidiBuffer midi;
  float peak = 0.0f;
  for (int i = 0; i < 20; ++i) {
    p.processBlock(buf, midi);
    p.pump();
    peak = std::max(peak, buf.getMagnitude(0, 512));
  }
  REQUIRE(peak > 0.001f);  // the keyboard note sounds
#if !(JUCE_LINUX || JUCE_BSD)
  {
    // (On Linux the web view runs in a child process that a test executable cannot host.)
    std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditorAndMakeActive());
    REQUIRE(editor != nullptr);
    CHECK(editor->getWidth() >= zoom::sizeFor(zoom::kMinScale, false).w);
    CHECK(std::abs(editor->getWidth() * 480 - editor->getHeight() * 852) <= 852);
  }  // closed
#else
  p.postCommand(vtx3::Command::simple(vtx3::CommandType::ReleaseKeyboardKeys));  // what closing posts
#endif
  p.pump();
  for (int i = 0; i < 20; ++i) {
    p.processBlock(buf, midi);
    p.pump();
  }
  CHECK(buf.getMagnitude(0, 512) < 1.0e-4f);  // released (only filter tails remain); the engine kept rendering
  // MIDI still plays after the editor closed.
  midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);
  p.processBlock(buf, midi);
  midi.clear();
  peak = 0.0f;
  for (int i = 0; i < 20; ++i) {
    p.processBlock(buf, midi);
    peak = std::max(peak, buf.getMagnitude(0, 512));
  }
  CHECK(peak > 0.001f);
}

#if !(JUCE_LINUX || JUCE_BSD)
TEST_CASE("Zoom (SPEC 4.4): the editor applies a selected percentage, a manual resize selects Fit, reopen at last scale",
          "[plugin][zoom]") {
  Processor p(Processor::Kind::Plugin);
  REQUIRE(p.coreValue(vtx3::Param::WindowScale) == 0);
  {
    std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditorAndMakeActive());
    editor->addToDesktop(0);
    editor->setVisible(true);
    pumpIdle(p);
    // First open with Fit: a 10 % step that fits the screen, recorded as the window scale.
    const int first = p.coreValue(vtx3::Param::WindowScale);
    CHECK(first >= 500);
    CHECK(first % 100 == 0);
    CHECK(editor->getWidth() == zoom::sizeFor(first, false).w);

    // A percentage selected in Settings sets the size immediately.
    p.handleUiMessage(R"({"t":"set","field":"zoom","value":120})");
    pumpIdle(p);
    CHECK(editor->getWidth() == 1022);  // 1022.4
    CHECK(editor->getHeight() == 576);
    CHECK(p.coreValue(vtx3::Param::Zoom) == 120);
    CHECK(p.coreValue(vtx3::Param::WindowScale) == 1200);

    // Resizing by hand sets the scale directly and selects Fit.
    editor->setSize(1278, 720);
    pumpIdle(p);
    CHECK(p.coreValue(vtx3::Param::WindowScale) == 1500);
    CHECK(p.coreValue(vtx3::Param::Zoom) == vtx3::kZoomFit);

    // Teardown sizes are not a choice of scale.
    editor->setVisible(false);
    editor->setSize(10, 10);
    pumpIdle(p);
    CHECK(p.coreValue(vtx3::Param::WindowScale) == 1500);
  }
  // The window reopens at its last scale (saved in state).
  juce::MemoryBlock state;
  p.getStateInformation(state);
  Processor q(Processor::Kind::Plugin);
  q.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
  pumpIdle(q);
  std::unique_ptr<juce::AudioProcessorEditor> reopened(q.createEditorAndMakeActive());
  CHECK(reopened->getWidth() == 1278);
  CHECK(reopened->getHeight() == 720);
}

TEST_CASE("AC-F6.2 the window is narrow in Single and widens in Dual at the same scale", "[plugin][zoom]") {
  Processor p(Processor::Kind::Plugin);
  p.postCommand(vtx3::Command::setParam(vtx3::Param::WindowScale, 600));
  pumpIdle(p);
  std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditorAndMakeActive());
  editor->addToDesktop(0);
  editor->setVisible(true);
  pumpIdle(p);
  CHECK(editor->getWidth() == 511);  // 0.6 x 852 = 511.2
  CHECK(editor->getHeight() == 288);
  p.handleUiMessage(R"({"t":"set","field":"mode","value":1})");
  pumpIdle(p);
  CHECK(editor->getWidth() == 840);
  CHECK(editor->getHeight() == 288);
  CHECK(p.coreValue(vtx3::Param::WindowScale) == 600);
  p.handleUiMessage(R"({"t":"set","field":"mode","value":0})");
  pumpIdle(p);
  CHECK(editor->getWidth() == 511);
  CHECK(editor->getHeight() == 288);
  CHECK(p.coreValue(vtx3::Param::WindowScale) == 600);
}

TEST_CASE("AC-F6.2 a host that keeps its window size gets the whole panel scaled into it", "[plugin][zoom]") {
  Processor p(Processor::Kind::Plugin);
  p.postCommand(vtx3::Command::setParam(vtx3::Param::WindowScale, 600));
  pumpIdle(p);
  juce::Component host;  // never follows the editor
  host.setSize(511, 288);
  std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditorAndMakeActive());
  host.addAndMakeVisible(*editor);
  host.addToDesktop(0);
  host.setVisible(true);
  pumpIdle(p);
  p.handleUiMessage(R"({"t":"set","field":"mode","value":1})");
  pumpIdle(p);
  dynamic_cast<Editor&>(*editor).settle();
  pumpIdle(p);
  CHECK(editor->getWidth() == 511);
  CHECK(editor->getHeight() == 288);
  CHECK(p.coreValue(vtx3::Param::WindowScale) == 600);  // not taken for a resize by hand
  p.handleUiMessage(R"({"t":"set","field":"mode","value":0})");
  pumpIdle(p);
  CHECK(editor->getWidth() == 511);
  CHECK(editor->getHeight() == 288);
}
#endif

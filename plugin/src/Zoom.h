// Desktop zoom (SPEC §4.4 "Zoom", §5.1): window size = scale x canvas, fixed aspect ratio, 50 ... 200 %. The
// canvas is 852 x 480 in Single and 1400 x 480 in Dual (`dual` below). Scales are in per mille (the core's WindowScale param: 0 = no window opened yet, else
// 500..2000); Zoom percentages are 50..200 in steps of 10, 0 = Fit.
#pragma once

namespace vtx3plug::zoom {

constexpr int kCanvasWSingle = 852;
constexpr int kCanvasWDual = 1400;
constexpr int kCanvasH = 480;
constexpr int canvasW(bool dual) { return dual ? kCanvasWDual : kCanvasWSingle; }
constexpr int kMinScale = 500, kMaxScale = 2000;   // per mille

struct Size { int w, h; };

// Window content size at `perMille` (clamped to 50..200 %).
Size sizeFor(int perMille, bool dual);

// First open with Fit (§4.4): 100 % if the canvas fits in availW x availH, otherwise the largest 10 % step
// that fits; never below 50 %.
int firstOpenScale(int availW, int availH, bool dual);

// The scale a window of width w stands for after a manual resize (the aspect ratio is fixed), clamped.
int scaleForWidth(int w, bool dual);

// The scale the window opens at: the last window scale saved in state; with none saved yet the zoom
// percentage when one is selected, else the first-open Fit scale.
int openingScale(int savedWindowScale, int zoomPercent, int availW, int availH, bool dual);

// The scale after a change to Single or Dual (F-6): unchanged if the new size fits in availW x availH or is the
// narrower one, otherwise the largest 10 % step below it that fits; never below 50 %.
int modeChangeScale(int perMille, int availW, int availH, bool dual);

}  // namespace vtx3plug::zoom

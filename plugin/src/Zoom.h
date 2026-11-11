// Desktop zoom (SPEC §4.4 "Zoom", §5.1): window size = scale x 1400 x 480, fixed aspect ratio, 700 x 240 ...
// 2800 x 960. Scales are in per mille (the core's WindowScale param: 0 = no window opened yet, else
// 500..2000); Zoom percentages are 50..200 in steps of 10, 0 = Fit.
#pragma once

namespace vcx3plug::zoom {

constexpr int kCanvasW = 1400;
constexpr int kCanvasH = 480;
constexpr int kMinW = 700, kMinH = 240, kMaxW = 2800, kMaxH = 960;
constexpr int kMinScale = 500, kMaxScale = 2000;   // per mille

struct Size { int w, h; };

// Window content size at `perMille` (clamped to 50..200 %).
Size sizeFor(int perMille);

// First open with Fit (§4.4): 100 % if 1400 x 480 fits in availW x availH, otherwise the largest 10 % step
// that fits; never below 50 %.
int firstOpenScale(int availW, int availH);

// The scale a window of width w stands for after a manual resize (the aspect ratio is fixed), clamped.
int scaleForWidth(int w);

// The scale the window opens at: the last window scale saved in state; with none saved yet the zoom
// percentage when one is selected, else the first-open Fit scale.
int openingScale(int savedWindowScale, int zoomPercent, int availW, int availH);

}  // namespace vcx3plug::zoom

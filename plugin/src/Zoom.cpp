#include "Zoom.h"

namespace vtx3plug::zoom {

namespace {

int clampScale(int s) { return s < kMinScale ? kMinScale : (s > kMaxScale ? kMaxScale : s); }

// round(a / b) for positive integers, halves away from zero (§2).
int divRound(long long a, long long b) { return static_cast<int>((2 * a + b) / (2 * b)); }

}  // namespace

Size sizeFor(int perMille, bool dual) {
  const int s = clampScale(perMille);
  return {divRound(static_cast<long long>(canvasW(dual)) * s, 1000), divRound(static_cast<long long>(kCanvasH) * s, 1000)};
}

namespace {

int largestStep(int from, int availW, int availH, bool dual) {
  for (int s = from; s > kMinScale; s -= 100) {
    const Size z = sizeFor(s, dual);
    if (z.w <= availW && z.h <= availH) return s;
  }
  return kMinScale;
}

}  // namespace

int firstOpenScale(int availW, int availH, bool dual) { return largestStep(1000, availW, availH, dual); }

int scaleForWidth(int w, bool dual) {
  return clampScale(divRound(static_cast<long long>(w) * 1000, canvasW(dual)));
}

int openingScale(int savedWindowScale, int zoomPercent, int availW, int availH, bool dual) {
  if (savedWindowScale > 0) return clampScale(savedWindowScale);
  if (zoomPercent > 0) return clampScale(zoomPercent * 10);
  return firstOpenScale(availW, availH, dual);
}

int modeChangeScale(int perMille, int availW, int availH, bool dual) {
  const int s = clampScale(perMille);
  const Size z = sizeFor(s, dual);
  if (!dual || (z.w <= availW && z.h <= availH)) return s;
  return largestStep((s - 1) / 100 * 100, availW, availH, dual);
}

}  // namespace vtx3plug::zoom

#include "Zoom.h"

namespace vtx3plug::zoom {

namespace {

int clampScale(int s) { return s < kMinScale ? kMinScale : (s > kMaxScale ? kMaxScale : s); }

// round(a / b) for positive integers, halves away from zero (§2).
int divRound(long long a, long long b) { return static_cast<int>((2 * a + b) / (2 * b)); }

}  // namespace

Size sizeFor(int perMille) {
  const int s = clampScale(perMille);
  return {divRound(static_cast<long long>(kCanvasW) * s, 1000), divRound(static_cast<long long>(kCanvasH) * s, 1000)};
}

int firstOpenScale(int availW, int availH) {
  for (int s = 1000; s > kMinScale; s -= 100) {
    const Size z = sizeFor(s);
    if (z.w <= availW && z.h <= availH) return s;
  }
  return kMinScale;
}

int scaleForWidth(int w) { return clampScale(divRound(static_cast<long long>(w) * 1000, kCanvasW)); }

int openingScale(int savedWindowScale, int zoomPercent, int availW, int availH) {
  if (savedWindowScale > 0) return clampScale(savedWindowScale);
  if (zoomPercent > 0) return clampScale(zoomPercent * 10);
  return firstOpenScale(availW, availH);
}

}  // namespace vtx3plug::zoom

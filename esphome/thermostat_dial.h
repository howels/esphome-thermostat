#pragma once
// One map for both dials. 16°C sits at 135° and 30°C at 45°.
// The knob is centred on the 222px stroke centreline.
#include <cmath>

inline float dial_span_deg(float v) {
  if (v < 16.f)
    v = 16.f;
  if (v > 30.f)
    v = 30.f;
  float a = 135.f + (v - 16.f) / 14.f * 270.f;
  if (a >= 360.f)
    a -= 360.f;
  return a;
}

inline void dial_knob_xy(float v, int &x, int &y) {
  float rad = dial_span_deg(v) * 3.14159265f / 180.f;
  x = (int) lroundf(cosf(rad) * 222.f);
  y = (int) lroundf(sinf(rad) * 222.f);
}

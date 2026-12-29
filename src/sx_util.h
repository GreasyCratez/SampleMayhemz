// Sample Mayhemz: small shared helpers. SPDX-License-Identifier: MIT
#pragma once
#include "dsp/math.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace sx {
constexpr float kPi = 3.14159265358979f;
inline float clampf(float x, float lo, float hi) { return x < hi ? (x > lo ? x : lo) : hi; }   // NaN comes out as hi
inline float sat(float x) { return clampf(x, 0.0f, 1.0f); }
inline float frac(float x) { return x - std::floor(x); }
inline double dfrac(double x) { return x - std::floor(x); }
inline float sine(float p) { p -= std::floor(p); return mpc::dsp::fastSin01(p); }
inline float tanhish(float x) { x = clampf(x, -3.0f, 3.0f); return x * (27 + x * x) / (27 + 9 * x * x); }
inline float lim(float x) { return x > 1 ? 1 + 0.5f * tanhish((x - 1) * 2) : x < -1 ? -1 + 0.5f * tanhish((x + 1) * 2) : x; }
// the output ceiling: untouched under 0.7, never over 0.89
inline float ceil89(float x) {
    const float a = std::fabs(x);
    if (a <= 0.7f) return x;
    const float y = 0.7f + 0.19f * tanhish((a - 0.7f) / 0.19f);
    return x < 0 ? -std::min(y, 0.89f) : std::min(y, 0.89f);
}
inline uint32_t mix32(uint32_t v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; v ^= v >> 16; return v; }
inline float hash01(int64_t step, uint32_t salt) { return float(mix32(uint32_t(step) * 2654435761u + salt) >> 8) * (1.0f / 16777216.0f); }
struct Rng {
    uint32_t s = 0x2545F491u;
    float uni() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return float(s >> 8) * (1.0f / 16777216.0f); }
    float bi() { return 2.0f * uni() - 1.0f; }
};
inline float hermite(float a, float b, float c, float d, float f) {
    const float c1 = 0.5f * (c - a), c2 = a - 2.5f * b + 2 * c - 0.5f * d, c3 = 0.5f * (d - a) + 1.5f * (b - c);
    return ((c3 * f + c2) * f + c1) * f + b;
}
struct Svf {                                            // trapezoidal state variable filter
    float a = 0, b = 0, low = 0, band = 0, high = 0;
    void run(float x, float g, float k) { const float d = 1 / (1 + g * (g + k)); band = (a + g * (x - b)) * d; low = b + g * band; high = x - k * band - low; a = 2 * band - a; b = 2 * low - b; }
    void clear() { a = b = low = band = high = 0; }
};
}  // namespace sx

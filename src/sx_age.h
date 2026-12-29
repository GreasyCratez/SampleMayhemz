// Sample Mayhemz: ageing, from new to ruined. SPDX-License-Identifier: MIT
//
// amount 0 leaves the sound exactly as it is. Noise and crackle follow the loudness of what goes in, so silence stays silent.
#pragma once
#include "sx_util.h"
#include <vector>

namespace sx {
class Ager {
  public:
    static constexpr int SIZE = 4096, MASK = SIZE - 1;
    Ager() : line_(size_t(SIZE) * 2) {}
    void clear() {
        std::fill(line_.begin(), line_.end(), 0.0f);
        w_ = 0; follow_ = 0; lp_[0] = lp_[1] = hp_[0] = hp_[1] = hz_[0] = hz_[1] = 0; wow_ = flut_ = 0; drop_ = 1; dropT_ = 0; click_ = 0; held_ = 0; hl_ = hr_ = 0; on_ = false; blend_ = 0;
    }
    // wear: how worn (bandwidth, saturation, noise, dropouts). warp: how much the speed wanders. tape: cassette, not disc.
    void run(float* L, float* R, int n, float sr, float wear, float warp, float noise, bool tape) {
        wear = sat(wear); warp = sat(warp) * sat(wear * 3); noise = sat(noise);
        const float want = wear > 0.0005f ? 1.0f : 0.0f;
        if (want == 0 && blend_ <= 0) {                  // out of the way: only the delay line stays filled
            for (int i = 0; i < n; ++i) { line_[size_t(w_) * 2] = L[i]; line_[size_t(w_) * 2 + 1] = R[i]; w_ = (w_ + 1) & MASK; }
            follow_ = 0; on_ = false;
            return;
        }
        if (!on_) { lp_[0] = hp_[0] = L[0]; lp_[1] = hp_[1] = R[0]; lp_[0] = L[0]; lp_[1] = R[0]; hp_[0] = hp_[1] = 0; on_ = true; }
        const float top = std::min(0.45f * sr, 18000.0f * std::pow(tape ? 0.16f : 0.2f, wear)), low = 20.0f * std::pow(tape ? 5.0f : 12.0f, wear);
        const float a = 1 - std::exp(-2 * kPi * top / sr), h = 1 - std::exp(-2 * kPi * low / sr), drive = 1 + (tape ? 5.0f : 2.5f) * wear * wear;
        const float steps = wear > 0.7f ? std::exp2(12 - 7 * (wear - 0.7f) / 0.3f) : 1.0f;
        const float rateW = (tape ? 0.9f : 0.55f) / sr, rateF = (tape ? 8.7f : 4.1f) / sr, depth = warp * 0.0035f * sr, fl = warp * (tape ? 0.00022f : 0.00008f) * sr;
        const float makeup = 1.0f / (0.6f + 0.4f * drive), base = 2.0f + depth * 1.05f + fl, step = 1.0f / (0.01f * sr), hiss = noise * wear * wear * (tape ? 0.09f : 0.035f);
        for (int i = 0; i < n; ++i) {
            blend_ = sat(blend_ + (want > 0 ? step : -step));
            const float inL = L[i], inR = R[i];
            line_[size_t(w_) * 2] = inL; line_[size_t(w_) * 2 + 1] = inR;
            wow_ = frac(wow_ + rateW); flut_ = frac(flut_ + rateF);
            const float d = (base + depth * sine(wow_) + fl * sine(flut_)) * blend_;
            const int k = int(d);
            const float f = d - float(k);
            auto rd = [&](int c) { const float x0 = line_[size_t((w_ - k) & MASK) * 2 + size_t(c)], x1 = line_[size_t((w_ - k - 1) & MASK) * 2 + size_t(c)]; return x0 + f * (x1 - x0); };
            float l = rd(0), r = rd(1);
            w_ = (w_ + 1) & MASK;
            lp_[0] += a * (l - lp_[0]); lp_[1] += a * (r - lp_[1]);
            hp_[0] += h * (lp_[0] - hp_[0]); hp_[1] += h * (lp_[1] - hp_[1]);
            l = tanhish((lp_[0] - hp_[0]) * drive) * makeup;
            r = tanhish((lp_[1] - hp_[1]) * drive) * makeup;
            const float m = std::fabs(inL) + std::fabs(inR);
            follow_ = m > follow_ ? follow_ + 0.05f * (m - follow_) : follow_ * (1 - 6.0f / sr);
            if (follow_ < 1e-4f) follow_ = 0;
            const float gate = sat(follow_ * 14);
            if (wear > 0.35f) {                          // dropouts, only when it is properly worn
                if (--dropT_ <= 0) { dropT_ = int(sr * (0.05f + 0.6f * rng_.uni())); dropTo_ = rng_.uni() < (wear - 0.35f) * 0.6f ? 0.15f : 1.0f; }
                drop_ += 0.004f * (dropTo_ - drop_);
                l *= drop_; r *= drop_;
            }
            if (wear > 0.7f) {                           // the last stretch: fewer and fewer steps, a slower clock
                const float t = (wear - 0.7f) / 0.3f, q = steps;
                held_ += 1 - 0.8f * t;
                if (held_ >= 1) { held_ -= 1; hl_ = std::floor(l * q + 0.5f) / q; hr_ = std::floor(r * q + 0.5f) / q; }
                l = hl_; r = hr_;
            }
            if (gate > 0) {
                const float nz = rng_.bi();
                hz_[0] += 0.5f * (nz - hz_[0]);
                const float n0 = (nz - hz_[0]) * hiss * gate;
                if (!tape && rng_.uni() < (1.0f + 30.0f * wear) / sr) click_ = rng_.bi() * (0.05f + 0.3f * wear) * noise;
                click_ *= 0.93f;
                l += n0 + click_ * gate; r += n0 * 0.8f + click_ * gate;
            }
            L[i] = inL + blend_ * (l - inL);
            R[i] = inR + blend_ * (r - inR);
        }
    }

  private:
    std::vector<float> line_;
    int w_ = 0, dropT_ = 0;
    float follow_ = 0, lp_[2] = {}, hp_[2] = {}, hz_[2] = {}, wow_ = 0, flut_ = 0, drop_ = 1, dropTo_ = 1, click_ = 0, held_ = 0, hl_ = 0, hr_ = 0, blend_ = 0;
    bool on_ = false;
    Rng rng_;
};
}  // namespace sx

// Sample Mayhemz: how four corner sounds become one. No allocation after the constructor.
//
// SPDX-License-Identifier: MIT
//
// The pad: A top left, B top right, C bottom left, D bottom right.
//   Fade    equal power by distance
//   Morph   block spectra (1024, twice overlapped): each corner is split into its overall shape (envelope) and its
//           fine structure; both are mixed by distance and put back together. At a corner it is that sound.
//   Vocode  left to right: the rhythm sound dry, its loudness and colour on the tone sound, the tone sound dry.
//           Top: A speaks through B. Bottom: C through D.
//   Slices  every sixteenth belongs to one corner, chosen by distance, the same way every bar
//   Bands   in the middle each corner owns one of four bands (A low ... D high); towards a corner it takes all
// (Grains is in the engine: it needs the samples themselves.)  The spectral modes need 35 ms; the engine reads that far
// ahead in the loops, so they stay in time.
#pragma once
#include "sx_params.h"
#include "sx_util.h"
#include <vector>

namespace sx {
inline void corners(float x, float y, float* p) {
    x = sat(x); y = sat(y);
    p[0] = (1 - x) * y; p[1] = x * y; p[2] = (1 - x) * (1 - y); p[3] = x * (1 - y);
}

class Spectral {
  public:
    static constexpr int N = 1024, HOP = 512, H2 = N / 2 + 1, DELAY = N + HOP;
    Spectral() : in_(size_t(4 * 2 * N)), frame_(size_t(4 * 2 * N)), re_(size_t(4 * N)), im_(size_t(4 * N)), env_(size_t(4 * H2)), root_(size_t(4 * H2)), outRe_(N), outIm_(N), ola_(size_t(2 * 4 * N)) {
        for (int i = 0; i < N; ++i) {
            win_[i] = float(std::sin(3.14159265358979 * (i + 0.5) / N));
            int r = 0;
            for (int b = 0; b < 10; ++b) r |= ((i >> b) & 1) << (9 - b);
            rev_[i] = r;
        }
        for (int i = 0; i < N / 2; ++i) { cs_[i] = float(std::cos(6.283185307179586 * i / N)); sn_[i] = float(-std::sin(6.283185307179586 * i / N)); }
        clear();
    }
    void clear() {
        std::fill(in_.begin(), in_.end(), 0.0f);
        std::fill(ola_.begin(), ola_.end(), 0.0f);
        pos_ = 0; t_ = 0; live_ = false;
    }
    // one frame in, one frame out
    void tick(const float (*cl)[2], float x, float y, bool vocode, float& outL, float& outR) {
        for (int c = 0; c < 4; ++c) { in_[size_t(c * 2 * N + pos_)] = cl[c][0]; in_[size_t(c * 2 * N + N + pos_)] = cl[c][1]; }
        pos_ = (pos_ + 1) & (N - 1);
        const int at = int(t_ & (4 * N - 1));
        outL = ola_[size_t(at)]; outR = ola_[size_t(4 * N + at)];
        ola_[size_t(at)] = ola_[size_t(4 * N + at)] = 0;
        ++t_;
        const int phase = int(t_ & (HOP - 1));
        if ((phase & 63) == 0) stage(phase / 64, x, y, vocode);
    }

  private:
    std::vector<float> in_, frame_, re_, im_, env_, root_, outRe_, outIm_, ola_;
    float win_[N], cs_[N / 2], sn_[N / 2], p_[4] = {}, mx_ = 0, my_ = 0;
    int rev_[N], pos_ = 0;
    int64_t t_ = 0, start_ = 0;
    bool live_ = false, voc_ = false, use_[4] = {};

    void fft(float* re, float* im, bool inverse, bool ordered = false) const {
        if (!ordered) for (int i = 0; i < N; ++i) { const int j = rev_[i]; if (j > i) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); } }
        for (int len = 2; len <= N; len <<= 1) {
            const int half = len >> 1, step = N / len;
            for (int i = 0; i < N; i += len)
                for (int k = 0; k < half; ++k) {
                    const float wr = cs_[k * step], wi = inverse ? -sn_[k * step] : sn_[k * step];
                    const int a = i + k, b = a + half;
                    const float tr = wr * re[b] - wi * im[b], ti = wr * im[b] + wi * re[b];
                    re[b] = re[a] - tr; im[b] = im[a] - ti; re[a] += tr; im[a] += ti;
                }
        }
    }

    void stage(int s, float x, float y, bool vocode) {
        if (s == 0) {                                    // take the frame
            live_ = true; voc_ = vocode; mx_ = sat(x); my_ = sat(y); start_ = t_;
            corners(x, y, p_);
            for (int c = 0; c < 4; ++c) use_[c] = vocode || p_[c] > 1e-4f;
            for (int c = 0; c < 4; ++c)
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < N; ++i) frame_[size_t((c * 2 + ch) * N + i)] = in_[size_t((c * 2 + ch) * N + ((pos_ + i) & (N - 1)))] * win_[i];
            return;
        }
        if (!live_) return;
        if (s >= 1 && s <= 4) {                          // one corner's spectrum (left in the real part, right in the imaginary)
            const int c = s - 1;
            if (!use_[c]) return;
            float* re = &re_[size_t(c * N)]; float* im = &im_[size_t(c * N)]; float* env = &env_[size_t(c * H2)];
            const float* a = &frame_[size_t(c * 2 * N)];
            for (int i = 0; i < N; ++i) { re[rev_[i]] = a[i]; im[rev_[i]] = a[N + i]; }
            fft(re, im, false, true);
            float mag[H2];
            for (int k = 0; k < H2; ++k) {
                const int m = (N - k) & (N - 1);
                mag[k] = std::sqrt(0.25f * (re[k] * re[k] + im[k] * im[k] + re[m] * re[m] + im[m] * im[m]));   // sqrt((|L|^2+|R|^2)/2)
            }
            // the overall shape: the square root of the magnitudes, averaged over 17 bins
            float acc = 0;
            constexpr int W = 8;
            float root[H2];
            for (int k = 0; k < H2; ++k) root[k] = std::sqrt(mag[k]);
            for (int k = -W; k <= W; ++k) acc += root[std::abs(k)];
            for (int k = 0; k < H2; ++k) {
                const float v = std::max(0.0f, acc) * (1.0f / (2 * W + 1));
                env[k] = v * v + 0.002f;
                root_[size_t(c * H2 + k)] = v + 0.002f / (2 * v + 0.05f);      // the root of env
                const int add = k + W + 1, sub = k - W;
                acc += root[add < H2 ? add : 2 * (H2 - 1) - add] - root[std::abs(sub)];
            }
            return;
        }
        if (s == 5) { combine(); return; }
        if (s == 6) { fft(outRe_.data(), outIm_.data(), true); return; }
        if (s == 7) {                                    // add it where it belongs: DELAY after the frame began
            const float scale = 1.0f / N;                // sine window twice, half overlapped: sums to 1
            const int64_t to = start_ - N + DELAY;
            for (int i = 0; i < N; ++i) {
                const int at = int((to + i) & (4 * N - 1));
                ola_[size_t(at)] += outRe_[size_t(i)] * win_[i] * scale;
                ola_[size_t(4 * N + at)] += outIm_[size_t(i)] * win_[i] * scale;
            }
        }
    }

    void combine() {
        float g[4], wDryA = 0, wV = 0, wDryB = 0;
        float total = 0;
        for (int c = 0; c < 4; ++c) total += p_[c] * p_[c];
        const float norm = 1.0f / std::sqrt(std::max(1e-6f, total));
        for (int c = 0; c < 4; ++c) g[c] = p_[c] * norm;
        if (voc_) {
            wDryA = std::sqrt(std::max(0.0f, 1 - 2 * mx_));
            wDryB = std::sqrt(std::max(0.0f, 2 * mx_ - 1));
            wV = std::sqrt(std::max(0.0f, 1 - std::fabs(2 * mx_ - 1)));
        }
        const float top = my_, bot = 1 - my_;
        for (int b = 0; b <= N / 2; ++b) {               // one gain for a frequency and its mirror
            const int k1 = b, k2 = (N - b) & (N - 1);
            const int reps = k1 == k2 ? 1 : 2;
            if (!voc_) {
                float shape = 0, m[4];
                for (int c = 0; c < 4; ++c) if (use_[c]) shape += p_[c] * root_[size_t(c * H2 + b)];
                shape *= shape;
                for (int c = 0; c < 4; ++c) m[c] = use_[c] ? g[c] * shape / env_[size_t(c * H2 + b)] : 0.0f;
                for (int q = 0; q < reps; ++q) {
                    const int k = q ? k2 : k1;
                    float r = 0, i = 0;
                    for (int c = 0; c < 4; ++c) { if (!use_[c]) continue; r += re_[size_t(c * N + k)] * m[c]; i += im_[size_t(c * N + k)] * m[c]; }
                    outRe_[size_t(k)] = r;
                    outIm_[size_t(k)] = i;
                }
            } else {
                const float modEnv = top * env_[size_t(b)] + bot * env_[size_t(2 * H2 + b)];
                const float carEnv = top * env_[size_t(H2 + b)] + bot * env_[size_t(3 * H2 + b)];
                const float v = wV * std::min(40.0f, modEnv / carEnv);
                for (int q = 0; q < reps; ++q) {
                    const int k = q ? k2 : k1;
                    const size_t a = size_t(k), cc = size_t(2 * N + k), bb = size_t(N + k), d = size_t(3 * N + k);
                    const float carR = top * re_[bb] + bot * re_[d], carI = top * im_[bb] + bot * im_[d];
                    outRe_[size_t(k)] = wDryA * (top * re_[a] + bot * re_[cc]) + wDryB * carR + v * carR;
                    outIm_[size_t(k)] = wDryA * (top * im_[a] + bot * im_[cc]) + wDryB * carI + v * carI;
                }
            }
        }
    }
};

// four bands that add back up to the input exactly
struct Bands4 {
    float z[3][2][2] = {};
    void clear() { std::memset(z, 0, sizeof z); }
    void run(float x, int ch, const float* a, float* out) {
        float rest = x;
        for (int k = 0; k < 3; ++k) {
            z[k][ch][0] += a[k] * (rest - z[k][ch][0]);
            z[k][ch][1] += a[k] * (z[k][ch][0] - z[k][ch][1]);
            out[k] = z[k][ch][1];
            rest -= out[k];
        }
        out[3] = rest;
    }
};
}  // namespace sx

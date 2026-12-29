// Sample Mayhemz: the one reader every sound comes through. Overlapping grains, two at a time, half a grain apart.
//
// SPDX-License-Identifier: MIT
//
// "nominal" is where the timeline says the sound should be, "inc" how fast a grain reads (the pitch). Each new grain is
// anchored on the timeline, so a loop can never drift. When the timeline and the pitch differ (time stretch) the start of
// the grain is moved by up to 10 ms to where it lines up with the grain before it (waveform similarity), which keeps
// the pitch. When they agree the grains are one continuous read, exactly.
#pragma once
#include "sx_sample.h"
#include "sx_util.h"

// these sums may be added in any order (the compiler can then do four at once)
#if defined(__clang__)
#define SX_SUM_FAST _Pragma("clang fp reassociate(on)")
#else
#define SX_SUM_FAST
#endif

namespace sx {
// a stretch of a loaded sound, looped or played once
struct Span {
    const Sample* s = nullptr;
    double lo = 0, len = 1;
    bool loop = true;
    bool wrap(double& p) const {
        if (loop) { if (p >= lo && p < lo + len) return true; p -= lo; p -= std::floor(p / len) * len; p += lo; return true; }
        return p >= lo && p < lo + len;
    }
    void at(double p, float& l, float& r) const {
        if (!s || !wrap(p)) { l = r = 0; return; }
        const int n = s->frames, k = std::min(n - 1, std::max(0, int(p)));
        const float f = float(p - k);
        if (k > 0 && k + 2 < n) {                        // away from the ends: nothing to look after
            const float* x = s->L.data() + k;
            if (f == 0.0f) {                             // on a frame: nothing to work out
                l = x[0];
                r = s->R.empty() ? l : s->R[size_t(k)];
                if (!loop) edge(p, l, r);
                return;
            }
            l = hermite(x[-1], x[0], x[1], x[2], f);
            if (s->R.empty()) r = l;
            else { const float* y = s->R.data() + k; r = hermite(y[-1], y[0], y[1], y[2], f); }
            if (!loop) edge(p, l, r);
            return;
        }
        const int a = k > 0 ? k - 1 : 0, c = k + 1 < n ? k + 1 : (loop ? 0 : k), d = k + 2 < n ? k + 2 : c;
        l = hermite(s->L[size_t(a)], s->L[size_t(k)], s->L[size_t(c)], s->L[size_t(d)], f);
        r = s->R.empty() ? l : hermite(s->R[size_t(a)], s->R[size_t(k)], s->R[size_t(c)], s->R[size_t(d)], f);
        if (!loop) edge(p, l, r);
    }
    void edge(double p, float& l, float& r) const {      // no hard edge at either end of a one-shot
        const float e = float(std::min(p - lo, lo + len - p)) * (1.0f / 48);
        if (e < 1) { l *= e; r *= e; }
    }
    float mono(double p) const {
        if (!s || !wrap(p)) return 0;
        return s->mono[size_t(std::min(s->frames - 1, std::max(0, int(p))))];
    }
};

class Reader {
  public:
    void prepare(float sr) { hop_ = std::max(64, int(sr * 0.0175f)); inv_ = 0.5f / float(hop_); }
    void start() { count_ = 0; g_[0] = g_[1] = G(); fresh_ = true; }

    // adds n frames of the sound into L, R with a gain ramp; nominal is the timeline's place at the first frame
    template <class Src>
    void run(const Src& src, double nominal, double timeRate, double inc, float* L, float* R, int n) {
        const float toT = inv_ * 2.0f;
        for (int i = 0; i < n;) {
            if (count_ <= 0) spawn(src, nominal + timeRate * i, timeRate, inc);
            const int m = std::min(n - i, count_);       // as far as the next new grain
            for (auto& g : g_) {
                if (!g.on) continue;
                const int k = std::min(m, 2 * hop_ - g.age);
                double pos = g.anchor + g.inc * g.age;
                for (int q = 0; q < k; ++q, pos += g.inc) {
                    float t = float(g.age + q) * toT;    // a smooth step up and down: two, half a grain
                    if (t > 1) t = 2 - t;                // apart, make exactly 1
                    const float w = t * t * (3 - 2 * t);
                    float a, b;
                    src.at(pos, a, b);
                    L[i + q] += w * a;
                    R[i + q] += w * b;
                }
                g.age += k;
                if (g.age >= 2 * hop_) g.on = false;
            }
            count_ -= m;
            i += m;
        }
    }
    int hop() const { return hop_; }

  private:
    struct G { double anchor = 0, inc = 1; int age = 0; bool on = false; };
    G g_[2];
    int hop_ = 772, count_ = 0, next_ = 0;
    float inv_ = 1.0f / 1544;
    bool fresh_ = true;

    template <class Src>
    void spawn(const Src& src, double nominal, double timeRate, double inc) {
        count_ = hop_;
        if (fresh_) {                                    // the very first grain starts at its peak: the attack is whole
            G& g = g_[next_ ^= 1];
            g = G{nominal - inc * hop_, inc, hop_, true};
            if (inc == 1.0 || inc == -1.0) g.anchor = std::floor(g.anchor + 0.5);
        }
        const G prev = g_[next_];
        double anchor = nominal + (timeRate - inc) * hop_;
        if (!fresh_ && prev.on && std::fabs(timeRate - inc) > 1e-7) anchor += match(src, anchor, prev.anchor + prev.inc * prev.age, inc);
        if (fresh_) anchor = nominal;
        fresh_ = false;
        if (inc == 1.0 || inc == -1.0) anchor = std::floor(anchor + 0.5);   // read frame for frame (the usual case)
        g_[next_ ^= 1] = G{anchor, inc, 0, true};
    }

    // How far to move "anchor" so that the sound there continues what sounds at "want". First a rough look on every 8th
    // frame of a copy of the neighbourhood, then every frame next to the best.
    template <class Src>
    double match(const Src& src, double anchor, double want, double inc) {
        constexpr int D = 8, M = 48, REACH = 64, SPAN = 2 * REACH + 2 * M;
                float ref[M], area[SPAN];
        const double s2 = inc * (double(hop_) / M);
        double e = 0;
        for (int k = 0; k < M; ++k) { ref[k] = src.mono(want + s2 * k); e += double(ref[k]) * ref[k]; }
        if (e < 1e-8) return 0;
        const int reach = hop_ * 4 / 7, shifts = reach / D, stride = std::max(1, int(s2 / D + 0.5));
        const int count = std::min(SPAN, 2 * shifts + M * stride + 1);
        for (int i = 0; i < count; ++i) area[i] = src.mono(anchor + double((i - shifts) * D));
        double best = 0, top = -1e30;
        const double keep = 1e-5 * std::sqrt(e) / reach;  // a tie goes to the place on the timeline
        for (int sh = 0; sh <= 2 * shifts; ++sh) {
            float c = 0, p = 1e-9f;
            const int top_k = std::min(M, (count - sh + stride - 1) / stride);
            { SX_SUM_FAST for (int k = 0; k < top_k; ++k) { const float v = area[sh + k * stride]; c += ref[k] * v; p += v * v; } }
            const double d = double((sh - shifts) * D), v = c / std::sqrt(p) - std::fabs(d) * keep;
            if (v > top) { top = v; best = d; }
        }
        const double from = best;
        top = -1e30;
        for (int d = -D + 1; d < D; ++d) {
            float fine[M];
            for (int k = 0; k < M; ++k) fine[k] = src.mono(anchor + from + d + s2 * k);
            float c = 0, p = 1e-9f;
            { SX_SUM_FAST for (int k = 0; k < M; ++k) { c += ref[k] * fine[k]; p += fine[k] * fine[k]; } }
            const double v = c / std::sqrt(p) - std::fabs(from + d) * keep;
            if (v > top) { top = v; best = from + d; }
        }
        return best;
    }
};
}  // namespace sx

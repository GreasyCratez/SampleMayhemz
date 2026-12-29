// Sample Mayhemz: one mangle slot. 21 effects that share one ring of recorded sound. Grown from Mayhemz' mh_fx.h (MIT).
//
// SPDX-License-Identifier: MIT
//
// The slot records what passes into its ring, so an effect can play what sounded just BEFORE the finger came down. The
// record, loop and frozen effects stop the recording while they run; Skip, Half Speed and Reverse keep it running.
// run() works on at most 32 frames at a time. No allocation after the constructor.
#pragma once
#include "sx_age.h"
#include "sx_params.h"
#include "sx_util.h"
#include <vector>

namespace sx {
struct Now {
    float sr = 44100, x = 0.5f, y = 0.5f;
    double beat = 0, perSample = 0;                      // song place in quarter notes, and how far one sample goes
    bool on = false, struck = false;
};

class FxSlot {
  public:
    static constexpr int SIZE = 1 << 18, MASK = SIZE - 1;
    FxSlot() : ring_(size_t(SIZE) * 2) {}
    void wipe() { std::fill(ring_.begin(), ring_.end(), 0.0f); w_ = 0; written_ = 0; clearLight(); }
    void clearLight() {
        for (auto& f : sv_) f.clear();
        ager_.clear();
        phase_ = held_ = heldL_ = heldR_ = 0; gate_ = 1; delay_ = 0; speed_ = 1; vel_ = 0; pos_ = 0; anchor_ = 0; x0_ = 0; t_ = 0; run_ = false; fade_ = 0; old_ = 0; span_ = 1; lastStep_ = -1; stick_ = false; back_ = 0; lastRead_[0] = lastRead_[1] = 0; tail_ = 0; outL_ = outR_ = 0; lastD_ = 1;
        for (auto& g : grain_) g = Grain();
    }
    int type = 0;

    void run(const float* inL, const float* inR, float* L, float* R, int n, const Now& c) {
        const float sr = c.sr, x = c.x, y = c.y, top = 0.45f * sr;
        auto g = [&](float f) { return std::tan(kPi * clampf(f, 20.0f, top) / sr); };
        const float beatLen = c.perSample > 0 ? float(1 / c.perSample) : 0.5f * sr;     // samples in a quarter note
        const float maxLen = float(SIZE - 4096);
        const bool engaged = c.on || run_;
        if (c.struck) run_ = false;
        switch (type) {
        case fDJFilter: {                                // the middle is open; left closes from the top, right from the bottom
            const float d = 2 * x - 1, a = std::fabs(d);
            const int mode = d < 0 ? 0 : 1;
            float f, k = 1.9f - 1.75f * y;
            if (a < 0.03f) { f = mode ? 20.0f : top; k = 1.9f; }
            else f = mode ? 20 * std::exp2(a * 8.8f) : 18000 * std::exp2(-a * 8.6f);
            const float gg = g(f), trim = 1 - 0.35f * y;
            for (int i = 0; i < n; i++) for (int s = 0; s < 2; s++) {
                const float in = s ? inR[i] : inL[i];
                Svf &p = sv_[s], &q = sv_[2 + s];
                p.run(in, gg, 1.6f); const float m = mode == 0 ? p.low : p.high;
                q.run(m, gg, k);
                (s ? R : L)[i] = tanhish((mode == 0 ? q.low : q.high) * trim * 0.8f) * 1.25f;
            }
            record(inL, inR, n);
            break; }
        case fVowel: {
            static const float F[5][3] = {{730, 1090, 2440}, {530, 1840, 2480}, {270, 2290, 3010}, {570, 840, 2410}, {300, 870, 2240}};
            const float at = x * 3.999f; const int v = int(at); const float t = at - float(v), size = std::exp2((y - 0.5f) * 1.4f); float gg[3];
            for (int q = 0; q < 3; q++) gg[q] = g((F[v][q] + (F[v + 1][q] - F[v][q]) * t) * size);
            for (int i = 0; i < n; i++) for (int s = 0; s < 2; s++) {
                const float in = s ? inR[i] : inL[i]; float o = 0.12f * in; static const float lev[3] = {0.40f, 0.34f, 0.24f};
                for (int q = 0; q < 3; q++) { Svf& f = sv_[s * 3 + q]; f.run(in, gg[q], 0.14f); o += f.band * lev[q]; }
                (s ? R : L)[i] = tanhish(o);
            }
            record(inL, inR, n);
            break; }
        case fCrush: {
            const float inc = std::exp2(-x * 6.6f), q = std::exp2(15 - 13.2f * y), iq = 1 / q;
            for (int i = 0; i < n; i++) { held_ += inc; if (held_ >= 1) { held_ -= 1; heldL_ = std::floor(inL[i] * q + 0.5f) * iq; heldR_ = std::floor(inR[i] * q + 0.5f) * iq; } L[i] = heldL_; R[i] = heldR_; }
            record(inL, inR, n);
            break; }
        case fRing: {
            const float inc = 20 * std::exp2(x * 7.6f) / sr;
            for (int i = 0; i < n; i++) { phase_ = frac(phase_ + inc); const float m = 1 - y + y * 1.35f * sine(phase_); L[i] = inL[i] * m; R[i] = inR[i] * m; }
            record(inL, inR, n);
            break; }
        case fGate: case fChop: {
            static const float len[8] = {2, 1, 0.75f, 0.5f, 1 / 3.0f, 0.25f, 1 / 6.0f, 0.125f};
            static const uint16_t pat[8] = {0x5555, 0x7777, 0x9249, 0xDBDB, 0x8989, 0xB5B5, 0xF0AA, 0x93A5};
            const float slew = 1 - std::exp(-1 / (0.0012f * sr));
            const bool chop = type == fChop;
            const double l = chop ? 0.25 : len[std::min(7, int(x * 8))];
            for (int i = 0; i < n; i++) {
                const double q = (c.beat + c.perSample * i) / l;
                const float p = float(q - std::floor(q));
                float to;
                if (chop) {
                    const int step = int(int64_t(std::floor(q)) & 15);
                    to = (pat[std::min(7, int(x * 8))] >> (15 - step)) & 1 ? (p < 1.0f - 0.75f * y ? 1.0f : 0.0f) : 0.0f;
                } else to = p < 0.92f - 0.8f * y ? 1.0f : 0.0f;
                gate_ += slew * (to - gate_);
                L[i] = inL[i] * gate_; R[i] = inR[i] * gate_;
            }
            record(inL, inR, n);
            break; }
        case fVinylAge: case fCassetteAge: {
            for (int i = 0; i < n; i++) { L[i] = inL[i]; R[i] = inR[i]; }
            ager_.run(L, R, n, sr, 0.25f + 0.75f * x, y, 1.0f, type == fCassetteAge);
            record(inL, inR, n);
            break; }
        case fScratch: case fShuttle: {                  // the recording stands still and the finger moves it
            if (!engaged) { pass(inL, inR, L, R, n); break; }
            if (!run_) { run_ = true; span_ = std::min(beatLen, maxLen * 0.45f); pos_ = -span_; vel_ = type == fShuttle ? 0.0f : 0.0f; x0_ = x; t_ = 0; anchor_ = -span_; }
            const bool sc = type == fScratch;
            const float freq = sc ? 3.0f * std::exp2(y * 3.4f) : 6.0f, w = 2 * kPi * freq / sr, tone = g(400 * std::exp2(y * 5.6f));
            const float wantSpeed = (x - 0.5f) * 4;
            for (int i = 0; i < n; i++) {
                if (sc) {                                // a heavy platter pulled towards where the finger is
                    const float target = clampf(anchor_ + (x - x0_) * 2 * span_, -maxLen, -2.0f);
                    vel_ += w * w * (target - pos_) - 1.6f * w * vel_;
                } else vel_ += w * (wantSpeed - vel_);
                pos_ += vel_;
                if (sc) pos_ = clampf(pos_, -maxLen, -1.0f);
                else { if (pos_ > -2) pos_ -= span_ * 2; if (pos_ < -span_ * 2 - 2) pos_ += span_ * 2; }
                const float loud = sat(std::fabs(vel_) * 6);       // a record held still is silent
                float a = at(0, pos_) * loud, b = at(1, pos_) * loud;
                if (!sc) { sv_[0].run(a, tone, 1.2f); sv_[1].run(b, tone, 1.2f); a = sv_[0].low; b = sv_[1].low; }
                L[i] = a; R[i] = b;
            }
            break; }
        case fTapeStop: {
            if (c.struck) { speed_ = 1; delay_ = 1; }
            const float k = 1 - std::exp(-3.2f / ((0.12f + 2.6f * x * x) * sr)), end = y < 0.04f ? 0.0f : y * 0.96f;
            for (int i = 0; i < n; i++) {
                put(inL[i], inR[i]);
                if (!c.on) { L[i] = back(0, std::max(1.0f, delay_)); R[i] = back(1, std::max(1.0f, delay_)); continue; }
                speed_ += k * (end - speed_); delay_ = std::min(delay_ + 1 - speed_, maxLen);
                const float v = sat(speed_ * 14 - 0.05f), room = sat((maxLen - delay_) * 0.001f);
                L[i] = back(0, delay_) * v * room; R[i] = back(1, delay_) * v * room;
            }
            break; }
        case fRewind: {
            if (!engaged) { pass(inL, inR, L, R, n); break; }
            static const float beats[5] = {0.5f, 1, 2, 3, 4};
            const float len = std::min(maxLen, beats[std::min(4, int(y * 5))] * beatLen), fast = 1 + x * 6;
            if (!run_) { run_ = true; pos_ = -1; speed_ = 1; fade_ = 0; }
            for (int i = 0; i < n; i++) {
                speed_ += (fast - speed_) * (2.0f / sr);
                const float a = at(0, pos_), b = at(1, pos_);
                L[i] = a; R[i] = b;
                cross(L[i], R[i], -speed_);
                pos_ -= speed_;
                if (pos_ < -len) jump(pos_ + len - 2);
            }
            break; }
        case fStutter: case fSliceRepeat: {
            if (!engaged) { pass(inL, inR, L, R, n); break; }
            float len, from;
            static const float st[7] = {1, 0.5f, 0.25f, 0.125f, 0.0625f, 0.03125f, 0.015625f}, sl[4] = {0.5f, 0.25f, 0.125f, 0.0625f};
            if (type == fStutter) { len = st[std::min(6, int(x * 7))] * beatLen; from = -len; }
            else {                                       // one of the eight eighths of the last bar
                len = sl[std::min(3, int(y * 4))] * beatLen;
                from = -4 * beatLen + float(std::min(7, int(x * 8))) * 0.5f * beatLen;
            }
            len = clampf(len, 96.0f, maxLen * 0.25f);
            from = std::max(from, -maxLen);
            if (!run_) { run_ = true; t_ = 0; fade_ = 0; pos_ = from; span_ = len; back_ = 0; lastRead_[0] = from; }
            if (std::fabs(len - span_) > 1 || std::fabs(from - float(lastRead_[0])) > 1) { span_ = len; lastRead_[0] = from; t_ = std::fmod(t_, len); jump(from + t_); }
            for (int i = 0; i < n; i++) {
                const float rate = type == fStutter ? std::exp2(-y * float(std::min(back_, 12)) * (1.0f / 12)) : 1.0f;
                L[i] = at(0, pos_); R[i] = at(1, pos_);
                cross(L[i], R[i], rate);
                pos_ += rate; t_ += rate;
                if (t_ >= span_) { t_ -= span_; ++back_; jump(float(lastRead_[0]) + t_); }
            }
            break; }
        case fSkip: {                                    // a scratched disc: it sticks, or jumps back, in tempo
            static const float len[6] = {1, 0.5f, 0.25f, 0.1875f, 0.125f, 0.0625f};
            const double l = len[std::min(5, int(x * 6))];
            for (int i = 0; i < n; i++) {
                put(inL[i], inR[i]);
                const int64_t step = int64_t(std::floor((c.beat + c.perSample * i) / l));
                bool cut = false;
                if (step != lastStep_) {
                    lastStep_ = step;
                    const float r = hash01(step, 0x51C1u);
                    const bool was = stick_;
                    stick_ = c.on && r < 0.62f;
                    if (stick_) {
                        // stick on a short piece, or (lower on the pad) jump further back
                        span_ = std::max(64.0f, sr * (0.028f + 0.05f * hash01(step, 7u)));
                        back_ = std::min(int(maxLen) / 2, int(span_ + 2 + (1 - y) * float(int(hash01(step, 9u) * 4)) * float(l) * beatLen));
                        t_ = 0;
                    } else back_ = 0;
                    cut = was || stick_;
                }
                float d = 1;
                if (stick_) { const float m = std::fmod(t_, span_); d = float(back_) - m; cut = cut || (m < 1 && t_ >= 1); t_ += 1; }
                float a = back(0, d), b = back(1, d);
                smooth(a, b, cut, 96);
                L[i] = a; R[i] = b;
            }
            break; }
        case fFreeze: case fGrainShift: case fStretch: {
            if (!engaged) { pass(inL, inR, L, R, n); break; }
            if (!run_) { run_ = true; span_ = 0; pos_ = -std::min(2 * beatLen, maxLen * 0.5f); t_ = 0; for (int q = 0; q < 4; q++) { grain_[q].at = float(q) * (type == fFreeze ? 0.25f : 0.5f); grain_[q].from = -1; } }
            const bool fr = type == fFreeze, st = type == fStretch;
            const float span = (fr ? 0.16f : st ? 0.03f + 0.09f * y : 0.012f * std::exp2((1 - x) * 4.6f)) * sr, inc = 1 / span;
            const float gg = fr ? g(200 * std::exp2(y * 6.6f)) : 0, slow = 1.0f / (1.0f + 7 * x);
            const int voices = fr ? 4 : 2;
            const float length = std::min(2 * beatLen, maxLen * 0.5f);
            if (span_ > 0 && span_ != span) for (auto& v : grain_) if (v.from != -1) v.from += v.at * (span_ - span);
            span_ = span;
            for (int i = 0; i < n; i++) {
                if (st) { pos_ += slow; if (pos_ >= -span - 4) pos_ -= length; }
                float a = 0, b = 0;
                for (int q = 0; q < voices; q++) {
                    Grain& v = grain_[q];
                    if (v.from == -1) { if (!fr) v.at = float(q) * 0.5f; fresh(v, x, y, span, sr, st); }
                    const float win = 0.5f - 0.5f * sine(v.at + 0.25f), p = v.from + v.at * span;
                    a += win * at(0, p); b += win * at(1, p);
                    v.at += inc;
                    if (v.at >= 1) { v.at -= 1; fresh(v, x, y, span, sr, st); }
                }
                if (fr) { a *= 0.72f; b *= 0.72f; sv_[0].run(a, gg, 1.2f); sv_[1].run(b, gg, 1.2f); a = sv_[0].low; b = sv_[1].low; }
                L[i] = a; R[i] = b;
            }
            break; }
        case fHalfSpeed: {
            static const float beats[3] = {1, 2, 4};
            const double len = beats[std::min(2, int(x * 3))];
            const float speed = 0.25f + 0.75f * sat(y);
            for (int i = 0; i < n; i++) {
                put(inL[i], inR[i]);
                const double q = (c.beat + c.perSample * i) / len;
                const float p = float(q - std::floor(q)) * float(len) * beatLen;        // samples into the cycle
                const float d = clampf(p * (1 - speed), 1.0f, maxLen);
                const bool cut = std::fabs(d - lastD_) > 8;
                lastD_ = d;
                float a = back(0, d), b = back(1, d);
                smooth(a, b, cut, 128);
                L[i] = a; R[i] = b;
            }
            break; }
        case fReverse: {
            static const float beats[4] = {2, 1, 0.5f, 0.25f};
            const float len = clampf(beats[std::min(3, int(x * 4))] * beatLen, 512.0f, maxLen * 0.45f);
            for (int i = 0; i < n; i++) {
                put(inL[i], inR[i]);
                phase_ += 1 / len; if (phase_ >= 1) phase_ -= 1;
                const float p2 = frac(phase_ + 0.5f), f = 0.5f - 0.5f * sine(phase_ + 0.25f);
                const float a = f * back(0, 2 * phase_ * len + 1) + (1 - f) * back(0, 2 * p2 * len + 1), b = f * back(1, 2 * phase_ * len + 1) + (1 - f) * back(1, 2 * p2 * len + 1);
                const float wet = 0.3f + 0.7f * y;
                L[i] = inL[i] + wet * (a - inL[i]); R[i] = inR[i] + wet * (b - inR[i]);
            }
            break; }
        case fEchoOut: {                                 // the source is cut; what was there echoes away
            static const float beats[6] = {0.25f, 1 / 3.0f, 0.5f, 0.75f, 1, 1.5f};
            const float want = std::min(maxLen, beats[std::min(5, int(x * 6))] * beatLen), fb = 0.35f + 0.6f * y;
            if (!c.on) { pass(inL, inR, L, R, n); delay_ = 0; break; }
            if (delay_ <= 0 || std::fabs(want - delay_) > 1) delay_ = want;
            for (int i = 0; i < n; i++) {
                const float a = back(0, delay_), b = back(1, delay_);
                const float wl = a * fb, wr = b * fb;
                put(wl, wr);
                L[i] = a; R[i] = b;
            }
            break; }
        default: pass(inL, inR, L, R, n);
        }
        if (!c.on && !keeps()) run_ = false;
    }
    void letGo() { run_ = false; fade_ = 0; }
    void quietRecord(const float* L, const float* R, int n) { record(L, R, n); }

  private:
    struct Grain { float at = 0, from = -1; };
    std::vector<float> ring_;
    Svf sv_[6];
    Ager ager_;
    Grain grain_[4];
    Rng rng_;
    int w_ = 0, back_ = 0;
    int64_t written_ = 0, lastStep_ = -1;
    float phase_ = 0, held_ = 0, heldL_ = 0, heldR_ = 0, gate_ = 1, delay_ = 0, speed_ = 1, vel_ = 0, pos_ = 0, anchor_ = 0, x0_ = 0, t_ = 0, fade_ = 0, old_ = 0, span_ = 1, lastD_ = 1, offL_ = 0, offR_ = 0, outL_ = 0, outR_ = 0, tail_ = 0, step_ = 0;
    double lastRead_[2] = {};
    bool run_ = false, stick_ = false;

    // the effects that hold the recording still while they sound (they go on until the engine has faded them out)
    bool keeps() const { return type == fScratch || type == fShuttle || type == fRewind || type == fStutter || type == fSliceRepeat || type == fFreeze || type == fGrainShift || type == fStretch; }
    void put(float l, float r) { ring_[size_t(w_) * 2] = l; ring_[size_t(w_) * 2 + 1] = r; w_ = (w_ + 1) & MASK; }
    void record(const float* L, const float* R, int n) { for (int i = 0; i < n; i++) put(L[i], R[i]); }
    void pass(const float* inL, const float* inR, float* L, float* R, int n) { for (int i = 0; i < n; i++) { L[i] = inL[i]; R[i] = inR[i]; put(inL[i], inR[i]); } }
    float back(int s, float d) const { d = clampf(d, 1.0f, float(SIZE - 4)); const int k = int(d); const float f = d - float(k); const float a = ring_[size_t((w_ - k) & MASK) * 2 + size_t(s)], b = ring_[size_t((w_ - k - 1) & MASK) * 2 + size_t(s)]; return a + f * (b - a); }
    float at(int s, float p) const { return back(s, -p); }           // p < 0: a place in the stopped recording
    // after a cut the difference to what sounded last dies away, so no edge is ever heard
    void smooth(float& a, float& b, bool cut, int len) {
        if (cut) { offL_ = outL_ - a; offR_ = outR_ - b; tail_ = 1; step_ = 1.0f / float(len); }
        if (tail_ > 0) { a += offL_ * tail_ * tail_; b += offR_ * tail_ * tail_; tail_ -= step_; }
        outL_ = a; outR_ = b;
    }
    void jump(float to) { old_ = pos_; pos_ = to; fade_ = 128; }     // an old and a new reader cross over: no click
    void cross(float& a, float& b, float rate) {
        if (fade_ <= 0) return;
        const float t = fade_ * (1.0f / 128);
        a += t * (at(0, old_) - a); b += t * (at(1, old_) - b);
        old_ += rate; fade_ -= 1;
    }
    void fresh(Grain& v, float x, float y, float span, float sr, bool st) {
        const float r = 0.5f + 0.5f * rng_.bi();
        v.from = st ? pos_ - span * 0.5f : -span - 2 - (type == fFreeze ? r * (0.02f + 0.5f * x) * sr : (1 - y) * 1.5f * sr);
        if (v.from == -1) v.from = -2;
    }
};
}  // namespace sx

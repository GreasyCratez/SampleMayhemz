// Sample Mayhemz: the sound path.
//
// SPDX-License-Identifier: MIT
//
//   8 slots -> DECK: the four corner sounds (each with an optional second one, its Layer), locked to the song -> BLEND (sx_blend.h; Grains here) -> (Keys: six pitched
//   readers of the blend) -> + slot and cue voices -> MANGLE A -> MANGLE B (sx_fx.h) -> Tail echo -> Age -> volume, ceiling
//
// Everything is worked out on a grid of 32 samples counted from the start, so the block size does not change the sound.
// No allocation, locks, files or logging: every buffer is made in the constructor.
#pragma once
#include "sx_blend.h"
#include "sx_fx.h"
#include "sx_reader.h"
#include <vector>

namespace sx {
constexpr int TICK = 32, VOICES = 4, KEYV = 6, GRAINS = 16;

struct SlotCtl { int mode = 1, sync = 2, beats = 0, tune = 0, rev = 0, choke = 0; float start = 0, end = 1, level = 0.8f, pan = 0; };
struct MangleCtl { int type = 0, axes = 0, flip = 0, when = 0; float depth = 1; };
struct Ctl {
    float sr = 44100;
    int blend = bMorph, corner[4] = {0, 1, 2, 3}, layer[4] = {-1, -1, -1, -1}, cues = 0, keys = 0, touchStarts = 1, padsMove = 1;
    float bx = 0, by = 1, x = 0.5f, y = 0.5f;            // where the blend point and the mangle point are
    bool on = false, finger = false;                     // mangle engaged; something is touching
    float rise = 8, release = 40, glide = 40, tail = 0, tailBeats = 0.75f, tone = 0.6f, wide = 0.5f, age = 0, wow = 0.5f, noise = 0.5f, chaos = 0, volume = 1;
    double bpm = 120, ppq = 0;
    bool playing = false;
    SlotCtl s[8];
    MangleCtl m[2];
};

class Engine {
  public:
    static constexpr int TSIZE = 1 << 17, TMASK = TSIZE - 1, KSIZE = 1 << 15, KMASK = KSIZE - 1;
    Ctl c;

    Engine() : line_(size_t(TSIZE) * 2), kring_(size_t(KSIZE) * 2) {}
    void prepare(float sr) { c.sr = sr; for (auto& r : deck_) r.prepare(sr); for (auto& v : voice_) v.r.prepare(sr); for (auto& k : key_) k.r.prepare(sr); wipe(); }
    void wipe() {
        for (auto& f : fx_) f.wipe();
        std::fill(line_.begin(), line_.end(), 0.0f); std::fill(kring_.begin(), kring_.end(), 0.0f);
        spec_.clear(); ager_.clear(); light();
    }
    // stops everything that sounds (safe in the callback)
    void light() {
        for (int k = 0; k < 2; ++k) { fx_[k].clearLight(); fx_[k].type = 0; env_[k] = 0; swap_[k] = 1; was_[k] = false; dep_[k] = c.m[k].depth; }
        allOff(); again_ = false; touchOwn_ = touch_ = ownKey_ = false; deckEnv_ = 0; flush_ = 0; ring_ = 0; feed_ = loud_ = tl_ = tr_ = hl_ = hr_ = 0; tapA_ = 0; tapX_ = 1; for (auto& v : voice_) v.on = false; for (auto& k : key_) k.on = false; for (auto& g : grain_) g.on = false;
        x_ = c.x; y_ = c.y; bx_ = c.bx; by_ = c.by; age_ = c.age; lastMode_ = c.blend; modeGain_ = 1;
    }
    void allOff() {
        latched_ = false; oneShot_ = false; held_ = 0; std::memset(heldNote_, 0, sizeof heldNote_); std::memset(keyNote_, 0, sizeof keyNote_); keyCount_ = 0;
        for (auto& v : voice_) if (v.on) v.gate = false, v.stop = true;
        for (auto& k : key_) k.gate = false;
    }
    // ---- samples -------------------------------------------------------------------------------------------------
    void offer(const Sample* const* set) { for (int i = 0; i < 8; ++i) nxt_[i] = set[i]; }
    bool settled() const { for (int i = 0; i < 8; ++i) if (cur_[i] != nxt_[i]) return false; return true; }
    const Sample* sample(int slot) const { return cur_[slot]; }

    // ---- playing -------------------------------------------------------------------------------------------------
    // returns the corner the blend point should move to, or -1
    int noteOn(int note, int vel) {
        const float v = 0.3f + 0.7f * float(vel) / 127.0f;
        if (c.keys) {
            if (!keyNote_[note & 127]) { keyNote_[note & 127] = 1; ++keyCount_; }
            if (!deckOn()) beginDeck();
            deckVel_ = 1;
            int at = -1;
            for (int i = 0; i < KEYV && at < 0; ++i) if (key_[i].on && key_[i].note == note) at = i;
            for (int i = 0; i < KEYV && at < 0; ++i) if (!key_[i].on) at = i;
            if (at < 0) { at = 0; for (int i = 1; i < KEYV; ++i) if (key_[i].born < key_[at].born) at = i; }
            Key& k = key_[at];
            if (!k.on) { k.r.start(); k.env = 0; }
            k.on = true; k.gate = true; k.note = note; k.vel = v; k.born = ++born_;
            k.ratio = std::exp2((note - 60) / 12.0);
            return -1;
        }
        const int pad = ((note - 36) % 16 + 16) % 16;
        if (pad >= 8) { cueOn(note, pad - 8, v); return -1; }
        lastSlot_ = pad;
        const SlotCtl& s = c.s[pad];
        int corner = -1;
        for (int j = 3; j >= 0; --j) if (c.corner[j] == pad) corner = j;
        choke(s.choke, pad);
        if (corner < 0) {
            if (s.mode == 1) { for (auto& o : voice_) if (o.on && !o.stop && o.slot == pad && o.cue < 0) { o.stop = true; return -1; } }
            startVoice(note, pad, -1, v);
            return -1;
        }
        const bool was = deckOn();
        deckVel_ = v;
        if (s.mode == 1) {
            if (latched_ && deckSlot_ == pad) { latched_ = false; return -1; }
            deckSlot_ = pad; oneShot_ = false;
            if (!was) beginDeck();
            latched_ = true;
        } else if (s.mode == 2) {
            deckSlot_ = pad;
            if (!was) beginDeck();
            if (!heldNote_[note & 127]) { heldNote_[note & 127] = 1; ++held_; }
        } else {
            deckSlot_ = pad; latched_ = false;
            beginDeck();
            oneShot_ = oneShotWanted_ = true;
        }
        return c.padsMove ? corner : -1;
    }
    void noteOff(int note) {
        if (keyNote_[note & 127]) { keyNote_[note & 127] = 0; --keyCount_; for (auto& k : key_) if (k.on && k.note == note) k.gate = false; }
        if (heldNote_[note & 127]) { heldNote_[note & 127] = 0; --held_; }
        for (auto& v : voice_) if (v.on && v.note == note && v.gated) v.stop = true;
    }
    void transportStopped() { latched_ = false; for (auto& v : voice_) if (v.on && v.loop) v.stop = true; }
    void touch(bool down) {
        if (down && !touch_ && c.touchStarts && !deckOn()) {
            deckVel_ = 1; beginDeck(); touchOwn_ = true; touchAge_ = 0;
            if (c.keys) { noteOn(60, 100); ownKey_ = true; }
        }
        if (!down) { touchOwn_ = false; if (ownKey_) { ownKey_ = false; noteOff(60); } }
        touch_ = down;
    }
    bool deckOn() const { return latched_ || held_ > 0 || oneShot_ || keyCount_ > 0 || touchOwn_; }
    int deckSlot() const { return deckSlot_; }
    int lastSlot() const { return lastSlot_; }

    // ---- what the display wants -------------------------------------------------------------------------------------
    float px() const { return x_; }
    float py() const { return y_; }
    float blendX() const { return liveBx_; }
    float blendY() const { return liveBy_; }
    bool sounding() const { return !idle_; }
    double playPos(int slot) const {                     // 0..1 of the file, or -1
        if (deckEnv_ > 0) for (int j = 0; j < 8; ++j) if ((j < 4 ? c.corner[j] : lay_[j - 4]) == slot && cur_[slot]) return pos_[j] / std::max(1, cur_[slot]->frames);
        for (auto& v : voice_) if (v.on && v.slot == slot && cur_[slot]) return v.pos / std::max(1, cur_[slot]->frames);
        return -1;
    }

    // n <= TICK - (samples so far % TICK)
    void run(float* L, float* R, int n) {
        const float sr = c.sr;
        if ((count_ % TICK) == 0) control();
        std::fill(L, L + n, 0.0f);
        std::fill(R, R + n, 0.0f);
        swapSamples(n);
        float dl[TICK] = {}, dr[TICK] = {};
        const bool deck = runDeck(dl, dr, n);
        // keys: the blend goes into a short memory and is read back at each key's pitch
        bool keys = false;
        if (c.keys) {
            const int64_t w0 = kw_;
            for (int i = 0; i < n; ++i) { kring_[size_t(kw_ & KMASK) * 2] = dl[i]; kring_[size_t(kw_ & KMASK) * 2 + 1] = dr[i]; ++kw_; }
            for (auto& k : key_) {
                if (!k.on) continue;
                keys = true;
                const RingSrc src{kring_.data()};
                const double lag = std::fabs(k.ratio - 1) * k.r.hop() + k.r.hop() * 4 / 7 + 8;
                float a[TICK] = {}, b[TICK] = {};
                k.r.run(src, double(w0) - lag, 1.0, k.ratio, a, b, n);
                const float up = 1.0f / (0.003f * sr), down = 1.0f / (0.08f * sr);
                for (int i = 0; i < n; ++i) {
                    k.env = sat(k.env + (k.gate ? up : -down));
                    L[i] += a[i] * k.env * k.vel * 0.7f;
                    R[i] += b[i] * k.env * k.vel * 0.7f;
                }
                if (!k.gate && k.env <= 0) k.on = false;
            }
        } else {
            for (auto& k : key_) k.on = false;
            for (int i = 0; i < n; ++i) { L[i] += dl[i]; R[i] += dr[i]; }
        }
        bool voices = false;
        for (auto& v : voice_) voices = runVoice(v, L, R, n) || voices;
        const bool fx = mangle(L, R, n);
        if (touchOwn_) touchAge_ += float(n);
        const bool rang = echo(L, R, n);
        ager_.run(L, R, n, sr, age_, c.wow, c.noise, false);
        for (int i = 0; i < n; ++i) {
            vol_ += 0.004f * (c.volume - vol_);
            if (std::fabs(c.volume - vol_) < 1e-5f) vol_ = c.volume;
            L[i] = ceil89(L[i] * vol_);
            R[i] = ceil89(R[i] * vol_);
        }
        count_ += n;
        idle_ = !deck && !keys && !voices && !fx && !rang;
    }
    int toGrid() const { return TICK - int(count_ % TICK); }

  private:
    struct RingSrc {
        const float* d;
        void at(double p, float& l, float& r) const {
            const double fl = std::floor(p); const int64_t k = int64_t(fl); const float f = float(p - fl);
            auto s = [&](int64_t i, int c) { return d[size_t(i & KMASK) * 2 + size_t(c)]; };
            l = hermite(s(k - 1, 0), s(k, 0), s(k + 1, 0), s(k + 2, 0), f);
            r = hermite(s(k - 1, 1), s(k, 1), s(k + 1, 1), s(k + 2, 1), f);
        }
        float mono(double p) const { const size_t i = size_t(int64_t(std::floor(p)) & KMASK) * 2; return 0.5f * (d[i] + d[i + 1]); }
    };
    struct Voice { Reader r; bool on = false, gate = false, gated = false, loop = false, stop = false; int slot = 0, note = 0, cue = -1; float vel = 1, env = 0, gl = 0, gr = 0; double t = 0, start = 0, pos = 0; uint32_t born = 0; };
    struct Key { Reader r; bool on = false, gate = false; int note = 60; float vel = 1, env = 0; double ratio = 1; uint32_t born = 0; };
    struct Grain { bool on = false; int slot = 0, age = 0, len = 0; double from = 0, inc = 1; Span span; float gl = 0, gr = 0; };

    // one slot's sound as a place in its file, and how fast it moves
    struct Line { Span span; double nominal = 0, rate = 0, inc = 0; float gl = 0, gr = 0; bool ok = false; };

    // beat: where the timeline is (quarter notes); sec: the same in seconds (for Sync Off)
    Line line(int slot, double beat, double sec) const {
        Line l;
        const Sample* s = cur_[slot];
        if (!s) return l;
        const SlotCtl& q = c.s[slot];
        const double lo = std::floor(std::min(double(q.start), 0.995) * s->frames), len = std::max(64.0, (std::max(q.end, q.start + 0.005f) - std::min(q.start, 0.995f)) * double(s->frames));
        const double len2 = std::min(len, double(s->frames) - lo);
        const double srr = s->rate / c.sr, tune = std::exp2(q.tune / 12.0), beats = beatsOf(slot);
        double phase;
        if (q.sync == 0) { l.rate = srr; phase = dfrac(sec * s->rate / len2); }
        else { l.rate = len2 * c.bpm / (beats * 60.0 * c.sr); phase = dfrac(beat / beats); }
        l.inc = q.sync == 1 ? l.rate * tune : srr * tune;
        double at = phase * len2;
        if (q.rev) { at = len2 - at; l.rate = -l.rate; l.inc = -l.inc; }
        l.span = Span{s, lo, len2, true};
        l.nominal = lo + at;
        gains(slot, l.gl, l.gr);
        l.ok = true;
        return l;
    }
    double beatsOf(int slot) const {
        static constexpr float fixed[] = {0, 1, 2, 4, 8, 16, 32};
        const SlotCtl& q = c.s[slot];
        if (q.beats > 0) return fixed[std::min(6, q.beats)];
        const Sample* s = cur_[slot];
        return s ? std::max(0.25, s->beats * double(std::max(0.005f, q.end - q.start))) : 4.0;
    }
    void gains(int slot, float& gl, float& gr) const {
        const SlotCtl& q = c.s[slot];
        const Sample* s = cur_[slot];
        const float lv = q.level / 0.8f, g = 0.8f * lv * lv * (s ? s->gain : 1), p = clampf(q.pan, -1, 1);
        gl = g * std::min(1.0f, 1 - p); gr = g * std::min(1.0f, 1 + p);
    }

    void beginDeck() {
        if (deckEnv_ > 0) { again_ = true; return; }
        startDeck();
    }
    void startDeck() {
        again_ = false;
        startBeat_ = c.ppq + jump_; freeBeat_ = 0; freeSec_ = 0; oneShot_ = false;
        for (auto& r : deck_) r.start();
        spec_.clear(); inRamp_ = 0; flush_ = 0; for (auto& b : band_) b.clear();
    }

    void control() {
        const float sr = c.sr, k = 1 - std::exp(-float(TICK) * 1000 / (c.glide * sr));
        // chaos: a new idea every half beat
        const int64_t step = int64_t(std::floor((c.playing ? c.ppq : double(count_) * c.bpm / (60.0 * sr)) * 2.0));
        float ox = 0, oy = 0, obx = 0, oby = 0;
        if (c.chaos > 0.001f) {
            ox = (hash01(step, 11) - 0.5f) * c.chaos; oy = (hash01(step, 12) - 0.5f) * c.chaos;
            obx = (hash01(step, 13) - 0.5f) * 1.6f * c.chaos; oby = (hash01(step, 14) - 0.5f) * 1.6f * c.chaos;
            jump_ = c.chaos > 0.5f && hash01(step, 15) < (c.chaos - 0.5f) ? std::floor(hash01(step, 16) * 8) * 0.5 : 0.0;
        } else jump_ = 0;
        const bool began = c.on && !lastOn_; lastOn_ = c.on;
        if (began) { x_ = c.x; y_ = c.y; } else { x_ += k * (c.x - x_); y_ += k * (c.y - y_); }
        bx_ += k * (c.bx - bx_); by_ += k * (c.by - by_);
        fxX_ = sat(x_ + ox); fxY_ = sat(y_ + oy); liveBx_ = sat(bx_ + obx); liveBy_ = sat(by_ + oby);
        age_ += 0.05f * (c.age - age_); if (std::fabs(c.age - age_) < 0.001f) age_ = c.age;
    }

    void swapSamples(int n) {
        const float step = float(n) / (0.006f * c.sr);
        for (int s = 0; s < 8; ++s) {
            fade0_[s] = fade_[s];
            if (cur_[s] == nxt_[s]) { fade_[s] = sat(fade_[s] + step); continue; }
            if (!cur_[s]) { cur_[s] = nxt_[s]; fade_[s] = fade0_[s] = 0; continue; }
            const bool used = deckEnv_ > 0 || usesVoice(s);
            fade_[s] = used ? sat(fade_[s] - step) : 0;
            if (fade_[s] <= 0) {
                cur_[s] = nxt_[s];
                fade0_[s] = 0;
                for (int j = 0; j < 4; ++j) { if (c.corner[j] == s) deck_[j].start(); if (lay_[j] == s) deck_[4 + j].start(); }
                for (auto& v : voice_) if (v.on && v.slot == s) v.on = false;
                for (auto& g : grain_) if (g.slot == s) g.on = false;
            }
        }
    }
    float fadeAt(int s, int i, int n) const { return fade0_[s] + (fade_[s] - fade0_[s]) * float(i + 1) / float(n); }
    bool usesVoice(int s) const { for (auto& v : voice_) if (v.on && v.slot == s) return true; return false; }

    bool runDeck(float* L, float* R, int n) {
        const float sr = c.sr;
        const double per = c.bpm / (60.0 * sr);
        // the deck's clock: the song when it plays, else from the moment it was started
        double beat = c.playing ? c.ppq : freeBeat_;
        double sec = c.playing ? c.ppq * 60.0 / c.bpm : freeSec_;
        freeBeat_ += per * n; freeSec_ += n / double(sr);
        if (oneShot_ && !again_) {
            const double since = c.playing ? c.ppq - startBeat_ : beat;
            beat = since; sec = since * 60.0 / c.bpm;
            const Sample* s = cur_[deckSlot_];
            const double want = c.s[deckSlot_].sync == 0 && s ? std::max(0.005f, c.s[deckSlot_].end - c.s[deckSlot_].start) * s->frames / s->rate * c.bpm / 60.0 : beatsOf(deckSlot_);
            if (since + per * n >= want || since < -0.01) oneShot_ = false;
        }
        if (again_ && deckEnv_ <= 0) { const bool one = oneShotWanted_; startDeck(); oneShot_ = one; }
        const bool on = deckOn();
        if (!on && deckEnv_ <= 0) {
            if (flush_ <= 0) return false;
            flush_ -= n;
            if (flush_ <= 0) { spec_.clear(); return false; }
        }
        beat += jump_;
        if (c.blend != lastMode_ && ((count_ % TICK) == 0) && (modeGain_ <= 0 || deckEnv_ <= 0)) { modeGain_ = deckEnv_ <= 0 ? 1.0f : 0.0f; lastMode_ = c.blend; spec_.clear(); inRamp_ = 0; for (auto& b : band_) b.clear(); for (auto& g : grain_) g.on = false; }
        const int mode = lastMode_;
        if (mode == bMorph || mode == bVocode) { beat += Spectral::DELAY * per; sec += Spectral::DELAY / double(sr); }
        const float kg = 1 - std::exp(-1 / (0.005f * sr));
        float cl[4][TICK], cr[4][TICK];
        Line ln[4], ll[4];
        for (int j = 0; j < 4; ++j) {
            ln[j] = line(c.corner[j], beat, sec);
            std::fill(cl[j], cl[j] + n, 0.0f); std::fill(cr[j], cr[j] + n, 0.0f);
            if (!ln[j].ok) { pos_[j] = 0; continue; }
            pos_[j] = ln[j].nominal;
            if (deckEnv_ <= 0) { gs_[j][0] = ln[j].gl; gs_[j][1] = ln[j].gr; }
            if (mode == bGrains) continue;
            deck_[j].run(ln[j].span, ln[j].nominal, ln[j].rate, ln[j].inc, cl[j], cr[j], n);
            const int slot = c.corner[j];
            for (int i = 0; i < n; ++i) {
                gs_[j][0] += kg * (ln[j].gl - gs_[j][0]); gs_[j][1] += kg * (ln[j].gr - gs_[j][1]);
                const float f = fadeAt(slot, i, n);
                cl[j][i] *= gs_[j][0] * f; cr[j][i] *= gs_[j][1] * f;
            }
        }
        for (int j = 0; j < 4; ++j) layer(j, ll[j], beat, sec, mode, cl[j], cr[j], n);
        float p[4];
        corners(liveBx_, liveBy_, p);
        const float duck = 1.0f / (0.003f * sr), kw = 1 - std::exp(-1 / (0.004f * sr)), up = 1.0f / (0.002f * sr), down = 1.0f / (0.012f * sr);
        float mixL[TICK] = {}, mixR[TICK] = {};
        switch (mode) {
        case bFade:
            for (int j = 0; j < 4; ++j) {
                const float want = std::sqrt(p[j]);
                for (int i = 0; i < n; ++i) { w_[j] += kw * (want - w_[j]); mixL[i] += w_[j] * cl[j][i]; mixR[i] += w_[j] * cr[j][i]; }
            }
            break;
        case bMorph: case bVocode:
            for (int i = 0; i < n; ++i) {
                float in[4][2];
                inRamp_ = sat(inRamp_ + 1.0f / (0.004f * sr));
                for (int j = 0; j < 4; ++j) { in[j][0] = cl[j][i] * inRamp_; in[j][1] = cr[j][i] * inRamp_; }
                spec_.tick(in, liveBx_, liveBy_, mode == bVocode, mixL[i], mixR[i]);
            }
            break;
        case bSlices: {
            for (int i = 0; i < n; ++i) {
                const int64_t st = int64_t(std::floor((beat + per * i) * 4));
                if (st != sliceStep_) {
                    sliceStep_ = st;
                    const float r = hash01(((st % 64) + 64) % 64, 0x511CE5u);
                    float acc = 0; slice_ = 3;
                    for (int j = 0; j < 4; ++j) { acc += p[j]; if (r < acc) { slice_ = j; break; } }
                }
                for (int j = 0; j < 4; ++j) { w_[j] += kw * ((j == slice_ ? 1.0f : 0.0f) - w_[j]); mixL[i] += w_[j] * cl[j][i]; mixR[i] += w_[j] * cr[j][i]; }
            }
            break; }
        case bBands: {
            float a[3];
            static const float cross[3] = {180, 900, 3600};
            for (int k = 0; k < 3; ++k) a[k] = 1 - std::exp(-2 * kPi * cross[k] / sr);
            const float centre = 16 * liveBx_ * (1 - liveBx_) * liveBy_ * (1 - liveBy_);
            for (int j = 0; j < 4; ++j) {
                // bottom to top: C D (low), A B: the low band belongs to A, then B, C, D
                float g[4];
                for (int b = 0; b < 4; ++b) g[b] = (1 - centre) * std::sqrt(p[j]) + centre * (b == j ? 1.0f : 0.0f);
                for (int i = 0; i < n; ++i) {
                    float bl[4], br[4];
                    band_[j].run(cl[j][i], 0, a, bl); band_[j].run(cr[j][i], 1, a, br);
                    for (int b = 0; b < 4; ++b) { bw_[j][b] += kw * (g[b] - bw_[j][b]); mixL[i] += bw_[j][b] * bl[b]; mixR[i] += bw_[j][b] * br[b]; }
                }
            }
            break; }
        case bGrains: grains(ln, ll, p, mixL, mixR, n); break;
        default: break;
        }
        for (int i = 0; i < n; ++i) {
            deckEnv_ = sat(deckEnv_ + (on && !again_ ? up : again_ ? -duck : -down));
            modeGain_ = sat(modeGain_ + (c.blend == lastMode_ ? 1.0f : -1.0f) / (0.008f * sr));
            const float g = deckEnv_ * deckVel_ * modeGain_;
            L[i] = mixL[i] * g; R[i] = mixR[i] * g;
        }
        if (on) flush_ = int(sr * 0.06f);
        return true;
    }

    // A corner's second sound: read beside the first and added to it, so every blend mode takes the two as one sound.
    // Another slot (or Off) fades the old one out before the new one starts.
    void layer(int j, Line& l, double beat, double sec, int mode, float* L, float* R, int n) {
        const int want = c.layer[j];
        float* g = gs_[4 + j];
        if (lay_[j] != want && (deckEnv_ <= 0 || ((count_ % TICK) == 0 && (lay_[j] < 0 || layOn_[j] <= 0)))) {
            lay_[j] = want; layOn_[j] = deckEnv_ <= 0 ? 1.0f : 0.0f;
            deck_[4 + j].start();
            if (want >= 0) gains(want, g[0], g[1]);
        }
        const int slot = lay_[j];
        if (slot < 0) return;
        l = line(slot, beat, sec);
        const float sr = c.sr, step = (slot == want ? 1.0f : -1.0f) / (0.008f * sr), kg = 1 - std::exp(-1 / (0.005f * sr));
        if (!l.ok) { pos_[4 + j] = 0; layOn_[j] = sat(layOn_[j] + step * n); return; }
        pos_[4 + j] = l.nominal;
        if (deckEnv_ <= 0) { g[0] = l.gl; g[1] = l.gr; }
        if (mode == bGrains) { layOn_[j] = sat(layOn_[j] + step * n); return; }
        float a[TICK] = {}, b[TICK] = {};
        deck_[4 + j].run(l.span, l.nominal, l.rate, l.inc, a, b, n);
        for (int i = 0; i < n; ++i) {
            g[0] += kg * (l.gl - g[0]); g[1] += kg * (l.gr - g[1]);
            layOn_[j] = sat(layOn_[j] + step);
            const float f = fadeAt(slot, i, n) * layOn_[j];
            L[i] += a[i] * g[0] * f; R[i] += b[i] * g[1] * f;
        }
    }

    // grains drawn from the corners, the nearer the more of them, each at its corner's place in time
    void grains(const Line* ln, const Line* ll, const float* p, float* L, float* R, int n) {
        const float sr = c.sr;
        if ((count_ % TICK) == 0 && --grainIn_ <= 0) {
            grainIn_ = std::max(1, int(sr * 0.016f / TICK));
            const float r = rng_.uni();
            float acc = 0; int j = 3;
            for (int k = 0; k < 4; ++k) { acc += p[k]; if (r < acc) { j = k; break; } }
            if (ln[j].ok) grain(ln[j], c.corner[j], 1);
            if (ll[j].ok) grain(ll[j], lay_[j], layOn_[j]);
        }
        for (auto& g : grain_) {
            if (!g.on) continue;
            const float inv = 0.5f / g.len;
            for (int i = 0; i < n && g.on; ++i) {
                const float s = sine(g.age * inv), win = s * s * 0.62f * fadeAt(g.slot, i, n);     // a sound being swapped fades its grains too
                float a, b;
                g.span.at(g.from + g.inc * g.age, a, b);
                L[i] += win * a * g.gl; R[i] += win * b * g.gr;
                if (++g.age >= g.len) g.on = false;
            }
        }
    }

    void grain(const Line& l, int slot, float gain) {
        for (auto& g : grain_) {
            if (g.on) continue;
            g.on = true; g.slot = slot; g.age = 0; g.len = int(c.sr * 0.08f); g.inc = l.inc; g.span = l.span; g.gl = l.gl * gain; g.gr = l.gr * gain;
            g.from = l.nominal + rng_.bi() * 0.018 * l.span.s->rate;
            break;
        }
    }

    void choke(int group, int slot) {
        if (group <= 0) return;
        for (auto& v : voice_) if (v.on && v.slot != slot && c.s[v.slot].choke == group) v.stop = true;
        if (deckSlot_ != slot && c.s[deckSlot_].choke == group) { latched_ = false; oneShot_ = false; held_ = 0; std::memset(heldNote_, 0, sizeof heldNote_); }
    }
    void startVoice(int note, int slot, int cue, float vel) {
        // the same pad again, or another cue of the same sound: the old one fades out while the new one starts
        for (auto& o : voice_) if (o.on && o.slot == slot && (o.cue == cue || (cue >= 0 && o.cue >= 0))) o.stop = true;
        int sounding = 0;
        Voice* oldest = nullptr;
        for (auto& o : voice_) if (o.on && !o.stop) { ++sounding; if (!oldest || o.born < oldest->born) oldest = &o; }
        if (sounding >= VOICES && oldest) oldest->stop = true;
        Voice* v = nullptr;
        for (auto& o : voice_) if (!o.on) { v = &o; break; }
        if (!v) { v = &voice_[0]; for (auto& o : voice_) if (o.env < v->env) v = &o; }
        const SlotCtl& s = c.s[slot];
        v->on = true; v->stop = false; v->slot = slot; v->note = note; v->cue = cue; v->vel = vel; v->env = 0; v->t = 0; v->born = ++born_;
        v->loop = cue < 0 && s.mode == 1; v->gated = s.mode == 2; v->start = c.ppq; v->r.start();
    }
    void cueOn(int note, int cue, float vel) { if (cur_[lastSlot_]) startVoice(note, lastSlot_, cue, vel); }

    bool runVoice(Voice& v, float* L, float* R, int n) {
        if (!v.on) return false;
        const float sr = c.sr;
        const Sample* s = cur_[v.slot];
        if (!s) { v.on = false; return false; }
        const SlotCtl& q = c.s[v.slot];
        const double sec = v.t / sr, beat = v.t * c.bpm / (60.0 * sr);
        Line l = line(v.slot, v.loop ? (c.playing ? c.ppq + jump_ : beat) : beat, v.loop ? (c.playing ? c.ppq * 60.0 / c.bpm : sec) : sec);
        double done = 0;
        if (!v.loop) {                                   // once through, from the start (or from a cue to the next)
            const double a = l.span.lo, len = l.span.len;
            double from = 0, to = 1;
            if (v.cue >= 0) {
                from = c.cues ? s->cue[v.cue] : v.cue / 8.0;
                to = v.cue >= 7 ? 1.0 : c.cues ? s->cue[v.cue + 1] : (v.cue + 1) / 8.0;
                if (c.cues) { from = clampf(float((from * s->frames - a) / len), 0, 1); to = clampf(float((to * s->frames - a) / len), 0, 1); }
            }
            const double rate = std::fabs(l.rate), span = std::max(32.0, (to - from) * len), at = v.t * rate;
            done = at + rate * n - span;
            const double p = from * len + at;
            l.nominal = q.rev ? a + len - p : a + p;
            l.span = Span{s, a + (q.rev ? len - from * len - span : from * len), span, false};
        }
        v.pos = l.nominal;
        float x[TICK] = {}, y[TICK] = {};
        v.r.run(l.span, l.nominal, l.rate, l.inc, x, y, n);
        const float up = 1.0f / (0.0015f * sr), down = 1.0f / (0.006f * sr);
        const float kg = 1 - std::exp(-1 / (0.005f * sr));
        if (v.t == 0) { v.gl = l.gl; v.gr = l.gr; }
        for (int i = 0; i < n; ++i) {
            v.env = sat(v.env + (v.stop ? -down : up));
            v.gl += kg * (l.gl - v.gl); v.gr += kg * (l.gr - v.gr);
            const float f = v.env * v.vel * fadeAt(v.slot, i, n);
            L[i] += x[i] * v.gl * f; R[i] += y[i] * v.gr * f;
        }
        v.t += n;
        if ((v.stop && v.env <= 0) || done > 0) v.on = false;
        return true;
    }

    // ---- the two mangle slots (after Mayhemz): Rise when the finger comes down, Release when it lifts ----------------
    bool mangle(float* L, float* R, int n) {
        const float sr = c.sr, up = float(n) * 1000 / (c.rise * sr), down = float(n) * 1000 / (c.release * sr), sw = float(n) / (0.006f * sr);
        bool any = false;
        for (int s = 0; s < 2; s++) {
            const MangleCtl& q = c.m[s];
            const bool past = q.type == fScratch || q.type == fShuttle || q.type == fRewind || q.type == fStutter || q.type == fSliceRepeat || q.type == fFreeze || q.type == fGrainShift || q.type == fStretch || q.type == fEchoOut;
            const bool early = past && touchOwn_ && touchAge_ < std::min(2.0f * sr, float(60 * sr / c.bpm));
            const bool on = q.type != fOff && !early && (q.when == 1 || (q.when == 0 && c.on)), struck = on && !was_[s]; was_[s] = on;
            const bool change = fx_[s].type != q.type; const float from = env_[s] * swap_[s];
            if (change && from <= 0) { fx_[s].clearLight(); fx_[s].type = q.type; }
            const bool ready = fx_[s].type == q.type, fresh = change && ready;
            swap_[s] = sat(swap_[s] + (ready ? sw : -sw)); env_[s] = sat(env_[s] + (on ? up : -down));
            const float to = env_[s] * swap_[s], want = q.depth, d0 = dep_[s];
            dep_[s] += 0.12f * (want - dep_[s]); if (std::fabs(want - dep_[s]) < 1e-5f) dep_[s] = want;
            if (!fx_[s].type || (from <= 0 && to <= 0)) { fx_[s].letGo(); fx_[s].quietRecord(L, R, n); continue; }
            any = true;
            Now now; now.sr = sr; now.on = on; now.struck = struck || (fresh && on); now.beat = c.playing ? c.ppq : double(count_) * c.bpm / (60.0 * sr); now.perSample = c.bpm / (60.0 * sr);
            float a = fxX_, b = fxY_;
            if (q.axes == 1) std::swap(a, b); else if (q.axes == 2) b = 0.5f; else if (q.axes == 3) a = 0.5f;
            if (q.flip & 1) a = 1 - a;
            if (q.flip & 2) b = 1 - b;
            now.x = sat(a); now.y = sat(b);
            float oL[TICK], oR[TICK];
            fx_[s].run(L, R, oL, oR, n, now);
            for (int i = 0; i < n; i++) {
                const float t = float(i + 1) / float(n), w = (from + (to - from) * t) * (d0 + (dep_[s] - d0) * t);
                L[i] += w * (lim(oL[i]) - L[i]); R[i] += w * (lim(oR[i]) - R[i]);
            }
        }
        return any;
    }

    // The Tail: while the finger is down it only listens; when the finger lifts it echoes that away.
    bool echo(float* L, float* R, int n) {
        const float sr = c.sr, want = clampf(float(c.tailBeats * 60 / c.bpm) * sr, 64.0f, float(TSIZE - 8));
        const bool down = c.finger;
        const float inOn = down ? 1.0f : 0.0f, outOn = down || c.tail < 0.005f ? 0.0f : std::sqrt(c.tail) * 0.9f;
        if (down) ring_ = c.tail < 0.005f ? 0 : 12 * sr;
        if (ring_ <= 0) { feed_ = 0; loud_ = 0; return false; }
        if (tapA_ <= 0) tapA_ = tapB_ = want;
        if (tapX_ >= 1 && std::fabs(want - tapB_) > 1) { tapA_ = tapB_; tapB_ = want; tapX_ = 0; }
        const float k = 1 - std::exp(-1 / (0.004f * sr)), fb = 0.25f + 0.66f * c.tail, a = 0.06f + 0.9f * c.tone * c.tone, h = 0.012f, inc = 1 / (0.03f * sr);
        float peak = 0;
        for (int i = 0; i < n; i++) {
            feed_ += k * (inOn - feed_); loud_ += k * (outOn - loud_);
            float l = tap(0, tapB_), r = tap(1, tapB_);
            if (tapX_ < 1) { l = tapX_ * l + (1 - tapX_) * tap(0, tapA_); r = tapX_ * r + (1 - tapX_) * tap(1, tapA_); tapX_ += inc; }
            tl_ += a * (l - tl_); tr_ += a * (r - tr_); hl_ += h * (tl_ - hl_); hr_ += h * (tr_ - hr_); l = tl_ - hl_; r = tr_ - hr_;
            const float cl = l + c.wide * (r - l), cr = r + c.wide * (l - r), back = fb * (1 - feed_);
            line_[size_t(tw_) * 2] = lim(feed_ * L[i] + back * cl); line_[size_t(tw_) * 2 + 1] = lim(feed_ * R[i] * (1 - 0.8f * c.wide) + back * cr); tw_ = (tw_ + 1) & TMASK;
            L[i] += loud_ * l; R[i] += loud_ * r; peak = std::max(peak, std::fabs(l) + std::fabs(r));
        }
        if (!down) { ring_ -= float(n); if (peak > 2e-4f) hush_ = 0; else if ((hush_ += float(n)) > want * 1.5f) ring_ = 0; } else hush_ = 0;
        return true;
    }
    float tap(int s, float d) const { return line_[size_t((tw_ - int(d)) & TMASK) * 2 + size_t(s)]; }

    const Sample* cur_[8] = {};
    const Sample* nxt_[8] = {};
    float fade_[8] = {}, fade0_[8] = {}, gs_[8][2] = {}, layOn_[4] = {};
    int lay_[4] = {-1, -1, -1, -1};                      // the slot each corner's layer plays now
    Reader deck_[8];                                     // four corners, then their layers
    Voice voice_[VOICES + 2];
    Key key_[KEYV];
    Grain grain_[GRAINS];
    FxSlot fx_[2];
    Spectral spec_;
    Ager ager_;
    Bands4 band_[4];
    Rng rng_;
    std::vector<float> line_, kring_;
    int64_t count_ = 0, kw_ = 0, sliceStep_ = -1;
    uint32_t born_ = 0;
    bool latched_ = false, oneShot_ = false, touch_ = false, touchOwn_ = false, ownKey_ = false, again_ = false, oneShotWanted_ = false, lastOn_ = false, idle_ = true, was_[2] = {};
    int held_ = 0, keyCount_ = 0, deckSlot_ = 0, lastSlot_ = 0, flush_ = 0, grainIn_ = 0, slice_ = 0, lastMode_ = bMorph, tw_ = 0;
    uint8_t heldNote_[128] = {}, keyNote_[128] = {};
    double startBeat_ = 0, freeBeat_ = 0, freeSec_ = 0, jump_ = 0, pos_[8] = {};
    float inRamp_ = 0, touchAge_ = 0, deckEnv_ = 0, deckVel_ = 1, modeGain_ = 1, w_[4] = {}, bw_[4][4] = {}, env_[2] = {}, swap_[2] = {1, 1}, dep_[2] = {1, 1};
    float x_ = 0.5f, y_ = 0.5f, bx_ = 0, by_ = 1, fxX_ = 0.5f, fxY_ = 0.5f, liveBx_ = 0, liveBy_ = 1, age_ = 0, vol_ = 1;
    float ring_ = 0, hush_ = 0, feed_ = 0, loud_ = 0, tl_ = 0, tr_ = 0, hl_ = 0, hr_ = 0, tapA_ = 0, tapB_ = 0, tapX_ = 1;
};
}  // namespace sx

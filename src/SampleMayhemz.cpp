// GreasyCratez Sample Mayhemz: a touch pad that blends, morphs and mangles the player's own samples.
//
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
//
// Signal flow: src/sx_engine.h (top). Effects src/sx_fx.h, blend modes src/sx_blend.h, the sample reader src/sx_reader.h,
// files src/sx_files.h, parameters src/sx_params.h (written by tools/panel.py; never reorder), programs src/sx_bank.h
// (tools/bank.py). Parameter 0 is Volume, which the MPC nudges on every load.
//
// This file decides where the finger is (after Mayhemz), records and plays its motion, keeps the eight memories, turns
// MIDI into pads and keys, hands samples to the engine and keeps the screen up to date.
//
// Threads:
//   audio   plays; takes a finished set of samples from pending_, gives the old one back through retired_; it alone calls
//           the host: at most eight reports a block, none in the two seconds after a load
//   worker  reads files, browses, writes the display's texts and waveform; only raises flags for the reports
#include "sx_engine.h"
#include "gc_levels.h"
#include "sx_files.h"
#include "sx_bank.h"
#include "gc_preset_report.h"
#include "gc_banks.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#if defined(__linux__)
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

using namespace sx;

namespace {
int64_t nowMs() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
inline int sp(int slot, int what) { return kSlot0 + slot * NSLOT + what; }
// the layers came after the first release, so they stand behind the display's parameters
inline bool isLayer(int j) { return j >= klayera && j <= klayerd; }
}

class SampleMayhemz : public mpc::Plugin {
    struct Load { std::shared_ptr<const Sample> s[8]; };

    static mpc::PluginInfo info() {
        mpc::PluginInfo i;
        i.name = "Sample Mayhemz"; i.vendor = "GreasyCratez"; i.uniqueId = MPC_FOURCC('S', 'M', 'h', 'm'); i.version = 2020;
        i.isInstrument = true; i.numInputs = 0; i.numOutputs = 2; i.tailSamples = 441000;
        return i;
    }
    static int pick(float v, int n) { return std::min(n - 1, std::max(0, int(v + 0.5f))); }
    static uint32_t pack(float x, float y) { return uint32_t(1 + sat(x) * 65534) << 16 | uint32_t(1 + sat(y) * 65534); }

public:
    static constexpr int POINTS = 1024, MEMS = 8, SAVED = 29;
    static constexpr int saved[SAVED] = {kblend, kbx, kby, kpplays, kx, ky, kfxa, kdepa, kaxesa, kflipa, kwhena, kfxb, kdepb, kaxesb, kflipb, kwhenb,
                                         krise, krelease, kglide, ktail, kttime, kttone, ktwide, khold, kage, kwow, knoise, kchaos, ktrim};

    SampleMayhemz() : mpc::Plugin(info()), eng_(std::make_unique<Engine>()) {
        std::vector<float> seed;
        for (int j = 0; j < Count; ++j) { mpc::Param d = descriptor(j); if (j >= kSound && !isLayer(j) && j != kbank && j != kbankslot) d.automatable = false; addParam(d); seed.push_back(d.def); }
        for (const auto& pr : factoryBank) {
            std::vector<float> v(seed.begin(), seed.begin() + kSound);
            for (int j = 0; j < pr.count; ++j) v[size_t(pr.values[j].id)] = pr.values[j].value;
            addProgram(pr.name, gclev::level(pr.name, v));
        }
        for (auto& p : path_) p.store(0, std::memory_order_relaxed);
        factory();
        for (int k = 0; k < kCols; ++k) colShown_[k] = -1;
        pluginDir_ = pluginFolder();                     // not mpc::pluginFolder(): its static crashes at unload
        quietUntil_.store(nowMs() + 2000);
        shelf_.look(pluginDir_);
        openFolder("", "");
        eng_->prepare(44100);
        syncKeys();
#if defined(SAMPLEMAYHEMZ_PROBE)
        workerRound(true);                               // the probe has no worker
#endif
    }
    ~SampleMayhemz() override {
        stopWorker();
        delete pending_.exchange(nullptr);
        delete retired_.exchange(nullptr);
        if (incoming_ != playing_) delete incoming_;
        delete playing_;
    }
    void startWorker() { if (!worker_.joinable()) worker_ = std::thread([this] { workerLoop(); }); }
    void stopWorker() {
        { std::lock_guard<std::mutex> lk(wakeMutex_); stop_.store(true); }
        wake_.notify_all();
        if (worker_.joinable()) worker_.join();
    }
    // tests without a worker: one of its rounds now, an end to the quiet after a load, a program pick
    void testRound() { delete retired_.exchange(nullptr); workerRound(true); }
    void testAwake() { quietUntil_.store(0); }
    void testSample(int slot, std::shared_ptr<const Sample> s) {
        override_[slot] = std::move(s); haveSrc_[slot] = -1; workerRound(true);
    }
    const Engine& engine() const { return *eng_; }
    int motionPoints() const { int k = 0; for (auto& p : path_) k += p.load(std::memory_order_relaxed) != 0; return k; }

    void prepare(double rate, int) override {
        wanted_.store(rate >= 16000 && rate <= 192000 ? float(rate) : 44100.0f, std::memory_order_release);
        hard_.store(true, std::memory_order_release);
        // the host's own thread, once: a moment for the first samples, so that a quick offline render is not silent
        if (!waited_ && worker_.joinable())
            for (int k = 0; k < 50 && !loaded_.load(std::memory_order_acquire); ++k) std::this_thread::sleep_for(std::chrono::milliseconds(10));
        waited_ = true;
    }
    void reset() override { soft_.store(true, std::memory_order_release); }

    // ----- a program pick keeps the keys and pictures, and the player's samples when Keep says so --------------------
    void beforePick() {
        picking_.store(true, std::memory_order_release);
        for (int j = 0; j < Count; ++j) kept_[j] = get(j);
    }
    void afterPick() {
        auto keep = [&](int j) { set(j, kept_[j]); };
        for (int j = kSound; j < Count; ++j) if (!isLayer(j)) keep(j);
        const int how = pick(kept_[kkeep], 3);
        keep(kkeep);
        bool mine[8];
        for (int s = 0; s < 8; ++s) {
            mine[s] = how == 2 || (how == 1 && int(kept_[sp(s, s_src)] + 0.5f) == 0);
            if (mine[s]) for (int q = 0; q < NSLOT; ++q) keep(sp(s, q));
        }
        for (int j = 0; j < 4; ++j) {                    // a layer stays with a sound that stays, else the preset has none
            const int s = pick(kept_[klayera + j], 9) - 1;
            set(klayera + j, s >= 0 && mine[s] ? kept_[klayera + j] : 0.0f);
        }
        picked_.store(true, std::memory_order_release);       // its sounds load at once, not after a knob's settling time
        picking_.store(false, std::memory_order_release);
    }
    bool presetReportSkips(int j) const { return j >= kSound && !isLayer(j); }

    // ----- state: memories, the motion, and where the player's files are ---------------------------------------------
    void saveExtraState(std::vector<uint8_t>& out) override {
        auto put = [&](uint32_t v) { for (int i = 0; i < 4; i++) out.push_back(uint8_t(v >> (8 * i))); };
        put(kMagic);
        for (auto& m : memory_) for (auto& v : m) { const float f = v.load(std::memory_order_relaxed); uint32_t b; std::memcpy(&b, &f, 4); put(b); }
        for (auto& p : path_) put(p.load(std::memory_order_relaxed));
        std::lock_guard<std::mutex> lk(txt_);
        for (auto& p : userPath_) { put(uint32_t(p.size())); out.insert(out.end(), p.begin(), p.end()); }
        put(kLayers);
    }
    void loadExtraState(const uint8_t* d, size_t size) override {
        quietUntil_.store(nowMs() + 2000);
        const uint8_t* end = d + size;
        bool layers = false;                             // saved by 0.1: it knew no layers, so none may stay on
        auto get32 = [&]() { uint32_t v = 0; for (int i = 0; i < 4; i++) v |= uint32_t(*d++) << (8 * i); return v; };
        if (size >= 4 * size_t(1 + MEMS * SAVED + POINTS) && get32() == kMagic) {
            for (auto& m : memory_) for (int k = 0; k < SAVED; k++) { const uint32_t b = get32(); float f; std::memcpy(&f, &b, 4); const mpc::Param& p = param(saved[k]); m[k].store(std::isfinite(f) ? clampf(f, p.min, p.max) : p.def, std::memory_order_relaxed); }
            for (auto& p : path_) p.store(get32(), std::memory_order_relaxed);
            std::lock_guard<std::mutex> lk(txt_);
            for (auto& p : userPath_) {
                if (end - d < 4) break;
                const uint32_t n = get32();
                if (n > 4096 || size_t(end - d) < n) break;
                p.assign(reinterpret_cast<const char*>(d), n); d += n;
            }
            layers = end - d >= 4 && get32() == kLayers;
        }
        if (!layers) for (int j = 0; j < 4; ++j) set(klayera + j, 0);
        restored_.store(true, std::memory_order_release);
    }

    bool formatValue(int j, float v, std::string& out) override {
        char b[48];
        if (j == kbank) { out = shelf_.text((int)std::floor(v + 0.5f)); return true; }
        if (j == kbankslot) return false;
        auto text = [&](const std::string& s) { std::lock_guard<std::mutex> lk(txt_); out = s; return true; };
        if (j >= kbline1 && j < kbline1 + BLINES) return text(brLines_[j - kbline1]);
        if (j == kbpath) return text(brPath_);
        if (j == kstatus) return text(status_);
        if (j >= kcnamea && j <= kcnamed) return text(cname_[j - kcnamea]);
        if (j == kwname) return text(wname_);
        if (isLayer(j)) return false;
        if (j >= klnamea && j <= klnamed) return text(lname_[j - klnamea]);
        if (j >= ksname1) { const int k = j - ksname1; return text(k & 1 ? sinfo_[k / 2] : sname_[k / 2]); }
        if (j >= kSound) { out.clear(); return true; }
        const int n = int(std::floor(v + 0.5f));
        for (int s = 0; s < 8; ++s) {
            if (j == sp(s, s_tune)) { std::snprintf(b, sizeof b, n ? "%+d st" : "0 st", n); out = b; return true; }
            if (j == sp(s, s_pan)) { if (std::abs(v) < 0.5f) out = "Centre"; else { std::snprintf(b, sizeof b, "%s %d", v < 0 ? "L" : "R", std::abs(int(std::floor(v + 0.5f)))); out = b; } return true; }
        }
        if (j == ktail && n == 0) { out = "Off"; return true; }
        if (j == kage && n == 0) { out = "New"; return true; }
        const std::string u = kUnit[j];
        if (u.empty()) return false;
        if (u == "ms" && v >= 999.5f) { std::snprintf(b, sizeof b, "%.2f s", v * 0.001); out = b; return true; }
        out = param(j).display(v) + " " + u;
        return true;
    }

    void process(mpc::ProcessContext& ctx) override {
        if (ctx.numOutputs < 1 || ctx.numFrames < 1) return;
        const float rate = wanted_.load(std::memory_order_acquire);
        const bool wipe = hard_.exchange(false, std::memory_order_acq_rel) || rate != sr_;
        const bool load = soft_.exchange(false, std::memory_order_acq_rel) || wipe;
        sr_ = rate;
        Ctl& c = eng_->c;
        if (load) {                                      // a finger, a tapped key or a light is never part of a project
            set(kmem, 0); set(ktx, 0); set(kty, 0); quiet_ = int(sr_ * 2); settle_ = int(sr_ * 0.25f); down_ = false; knob_ = 0; tell_ = -1; recording_ = false;
            wroteX_ = get(kx); wroteY_ = get(ky); wasPlaying_ = false; freeBeat_ = 0; wasDown_ = false;
        }
        const int n = ctx.numFrames;
        const mpc::Transport& t = ctx.transport;
        const bool playing = t.valid && t.playing && t.ppqValid;
        c.sr = sr_; c.bpm = t.tempoValid && t.bpm > 20 && t.bpm < 999 ? t.bpm : 120.0;
        const double per = c.bpm / (60.0 * sr_);
        if (playing && std::isfinite(t.ppqPos)) freeBeat_ = t.ppqPos;
        if (!(std::fabs(freeBeat_) < 1e9)) freeBeat_ = 0;
        keys();
        takeLoad();
        controls(n, c);
        if (load) { if (wipe) eng_->prepare(sr_); else eng_->light(); }
        if (wasPlaying_ && !playing) eng_->transportStopped();
        wasPlaying_ = playing;
        c.playing = playing;
        eng_->touch(touchDown_);

        float* L = ctx.outputs[0];
        float* R = ctx.numOutputs > 1 ? ctx.outputs[1] : nullptr;
        int event = 0, done = 0;
        while (done < n) {
            while (event < ctx.numMidiEvents && ctx.midi[event].sampleOffset <= done) midi(ctx.midi[event++]);
            int m = std::min(eng_->toGrid(), n - done);
            if (event < ctx.numMidiEvents) m = std::min(m, std::max(1, ctx.midi[event].sampleOffset - done));
            float l[TICK], r[TICK];
            c.ppq = freeBeat_ + per * done;
            eng_->run(l, r, m);
            for (int i = 0; i < m; ++i) { if (R) { L[done + i] = l[i]; R[done + i] = r[i]; } else L[done + i] = 0.5f * (l[i] + r[i]); }
            done += m;
        }
        while (event < ctx.numMidiEvents) midi(ctx.midi[event++]);
        freeBeat_ += per * n;
        screen(n);
    }

private:
    static constexpr uint32_t kMagic = 0x3148534D;       // "MSH1"
    static constexpr uint32_t kLayers = 0x3259414C;      // "LAY2", behind the paths since 0.2.0

    // =============================================== audio thread ====================================================
    void midi(const mpc::MidiEvent& e) {
        if (e.isNoteOn()) {
            const int corner = eng_->noteOn(e.note(), e.velocity());
            if (corner >= 0) { send(kbx, corner & 1 ? 100.0f : 0.0f); send(kby, corner < 2 ? 100.0f : 0.0f); eng_->c.bx = (corner & 1) ? 1.0f : 0.0f; eng_->c.by = corner < 2 ? 1.0f : 0.0f; }
        }
        else if (e.isNoteOff()) eng_->noteOff(e.note());
        else if (e.isAllNotesOff()) eng_->allOff();
    }
    void send(int i, float v) { if (get(i) == v) return; set(i, v); if (quiet_ <= 0 && reports_ < 8) { notifyHostParameterChanged(i); ++reports_; } else mark(i); }
    void mark(int j) { if (!dirty_[j].exchange(true, std::memory_order_acq_rel)) dirtyCount_.fetch_add(1, std::memory_order_acq_rel); }

    void takeLoad() {
        if (incoming_ != playing_ && eng_->settled() && retired_.load(std::memory_order_acquire) == nullptr) { retired_.store(playing_, std::memory_order_release); playing_ = incoming_; }
        if (incoming_ == playing_)
            if (Load* l = pending_.exchange(nullptr, std::memory_order_acq_rel)) {
                incoming_ = l;
                const Sample* set_[8];
                for (int i = 0; i < 8; ++i) set_[i] = l->s[i].get();
                eng_->offer(set_);
            }
    }

    void store(int m) { for (int k = 0; k < SAVED; k++) memory_[m][k].store(get(saved[k]), std::memory_order_relaxed); }
    void recall(int m) { for (int k = 0; k < SAVED; k++) set(saved[k], memory_[m][k].load(std::memory_order_relaxed)); wroteX_ = get(kx); wroteY_ = get(ky); tell_ = 0; knob_ = 0; }
    void factory() {
        for (int m = 0; m < MEMS; m++) {
            for (int k = 0; k < SAVED; k++) memory_[m][k].store(descriptor(saved[k]).def, std::memory_order_relaxed);
            for (int j = 0; j < factoryMemory[m].count; j++) for (int k = 0; k < SAVED; k++) if (saved[k] == factoryMemory[m].values[j].id) memory_[m][k].store(factoryMemory[m].values[j].value, std::memory_order_relaxed);
        }
    }
    void keys() {
        const int m = pick(get(kmem), MEMS + 1);
        if (m > 0) {
            set(kmem, 0); mark(kmem);
            if (quiet_ <= 0) { if (get(kwrite) > 0.5f) { store(m - 1); send(kwrite, 0); } else recall(m - 1); send(kmemlit, float(m)); }
        }
        for (int k = 0; k < 4 && tell_ >= 0; k++) { if (tell_ >= SAVED) tell_ = -1; else notifyHostParameterChanged(saved[tell_++]); }
    }

    // where the finger is this block (Mayhemz): the MPC sends X and Y one after the other, also on the way back to 0
    bool finger(int n) {
        const float tx = getNormalised(ktx), ty = getNormalised(kty);
        const bool up = tx <= 0 && ty <= 0;
        if (up) { down_ = false; odd_ = 0; return false; }
        if (down_ && ((tx <= 0 && fx_ > 0.03f) || (ty <= 0 && fy_ > 0.03f)) && (odd_ += n) < int(0.03f * sr_)) return true;
        if (!down_ && (tx <= 0 || ty <= 0) && (odd_ += n) < int(0.012f * sr_)) return false;
        odd_ = 0; fx_ = tx; fy_ = ty; down_ = true;
        return true;
    }

    void controls(int n, Ctl& c) {
        static const float beats[] = {1, 2, 4, 8, 16, 32}, speeds[] = {0.25f, 0.5f, 1, 2, 4}, tails[] = {0.25f, 1 / 3.0f, 0.5f, 0.75f, 1, 1.5f, 2}, steps[] = {0, 0.125f, 0.25f, 0.5f, 1};
        const bool turned = std::fabs(get(kx) - wroteX_) > 1e-3f || std::fabs(get(ky) - wroteY_) > 1e-3f;
        wroteX_ = get(kx); wroteY_ = get(ky);
        if (settle_ > 0) settle_ -= n; else if (turned && !programMoved_) knob_ = int(sr_ * 0.45f); else if (knob_ > 0) knob_ -= n;
        const float program = float(currentProgram());
        programMoved_ = program != lastProgram_; if (programMoved_) { lastProgram_ = program; settle_ = int(sr_ * 0.1f); knob_ = 0; }

        const bool touch = finger(n);
        const int mode = pick(get(kmotion), 3), plays = pick(get(kpplays), 3);
        const bool blendPad = plays != 1, manglePad = plays != 0;
        const double span = beats[pick(get(kmlen), 6)], per = c.bpm / (60.0 * sr_);
        float x = lastX_, y = lastY_;
        bool on = false;
        if (touch) { x = fx_; y = fy_; on = true; }
        if (mode == 1) {                                 // record what the finger does, in tempo
            if (!recording_ && on) { for (auto& p : path_) p.store(0, std::memory_order_relaxed); recording_ = true; recorded_ = 0; lastPoint_ = -1; }
            if (recording_) {
                const double phase = freeBeat_ / span;
                const int at = std::min(POINTS - 1, int((phase - std::floor(phase)) * POINTS));
                const uint32_t v = on ? pack(x, y) : 0;
                if (lastPoint_ < 0) lastPoint_ = at;
                for (int k = lastPoint_, g = 0; g <= POINTS; g++, k = (k + 1) % POINTS) { path_[k].store(v, std::memory_order_relaxed); if (k == at) break; }
                lastPoint_ = at;
                if ((recorded_ += n * per) >= span * (1 - 1.0 / POINTS)) { recording_ = false; send(kmotion, 2); }
            }
        } else recording_ = false;
        if (mode == 2 && !touch) {
            double b = freeBeat_;
            const float st = steps[pick(get(kmstep), 5)];
            if (st > 0) b = std::floor(b / st + 1e-6) * st;
            const double turn = b * speeds[pick(get(kmspeed), 5)] / span;
            const int dir = pick(get(kmdir), 3);
            double p = turn - std::floor(turn);
            if (dir == 1) p = 1 - p; else if (dir == 2 && (int64_t(std::floor(turn)) & 1)) p = 1 - p;
            const uint32_t v = path_[std::min(POINTS - 1, std::max(0, int(p * POINTS)))].load(std::memory_order_relaxed);
            if (v) { x = float((v >> 16) - 1) / 65534.0f; y = float((v & 0xFFFF) - 1) / 65534.0f; on = true; }
        }
        const bool gesture = on, hold = get(khold) > 0.5f;
        if (gesture) { lastX_ = x; lastY_ = y; wasDown_ = true; }
        if (!hold && !gesture) wasDown_ = false;
        // the finger (or the recording) writes the knobs of whatever the pad plays
        if (gesture) {
            const bool report = (tick_ <= 0);
            auto write = [&](int j, float v) { const float q = std::floor(v * 1000 + 0.5f) * 0.1f; if (report) send(j, q); else set(j, q); };
            if (blendPad) { write(kbx, x); write(kby, y); }
            if (manglePad) { write(kx, x); write(ky, y); wroteX_ = get(kx); wroteY_ = get(ky); }
        }
        touchDown_ = gesture || (hold && wasDown_);

        c.bx = get(kbx) * 0.01f; c.by = get(kby) * 0.01f; c.x = get(kx) * 0.01f; c.y = get(ky) * 0.01f;
        c.on = (manglePad && gesture) || hold || knob_ > 0;
        c.finger = touchDown_;
        c.blend = pick(get(kblend), 6);
        for (int j = 0; j < 4; ++j) { c.corner[j] = pick(get(kcorna + j), 8); c.layer[j] = layerOf(j); }
        for (int s = 0; s < 8; ++s) {
            SlotCtl& q = c.s[s];
            q.mode = pick(get(sp(s, s_mode)), 3); q.sync = pick(get(sp(s, s_sync)), 3); q.beats = pick(get(sp(s, s_beats)), 7);
            q.start = get(sp(s, s_start)) * 0.01f; q.end = get(sp(s, s_end)) * 0.01f; q.tune = int(std::floor(get(sp(s, s_tune)) + 0.5f));
            q.level = get(sp(s, s_level)) * 0.01f; q.pan = get(sp(s, s_pan)) * 0.01f; q.rev = pick(get(sp(s, s_rev)), 2); q.choke = pick(get(sp(s, s_choke)), 5);
        }
        for (int k = 0; k < 2; k++) {
            const int o = k ? kfxb : kfxa;
            MangleCtl& m = c.m[k];
            m.type = pick(get(o), FxCount); m.depth = get(o + 1) * 0.01f; m.axes = pick(get(o + 2), 4); m.flip = pick(get(o + 3), 4); m.when = pick(get(o + 4), 3);
        }
        c.rise = get(krise); c.release = get(krelease); c.glide = get(kglide); c.tail = get(ktail) * 0.01f; c.tailBeats = tails[pick(get(kttime), 7)]; c.tone = get(kttone) * 0.01f; c.wide = get(ktwide) * 0.01f;
        c.age = get(kage) * 0.01f; c.wow = get(kwow) * 0.01f; c.noise = get(knoise) * 0.01f; c.chaos = get(kchaos) * 0.01f;
        c.padsMove = pick(get(kpmove), 2); c.touchStarts = pick(get(ktstart), 2); c.cues = pick(get(kcues), 2); c.keys = pick(get(kplay), 2);
        const float db = (get(kvolume) <= -39.95f) ? -200.0f : get(kvolume) + get(ktrim);
        c.volume = db <= -199 ? 0.0f : std::pow(10.0f, db * 0.05f);
    }

    // the slot layered on a corner, or -1 (also when it is the corner's own slot: that would only be louder)
    int layerOf(int j) const { const int s = pick(get(klayera + j), 9) - 1; return s == pick(get(kcorna + j), 8) ? -1 : s; }

    // lights, playhead, and the reports the worker asked for
    void screen(int n) {
        if (quiet_ > 0) { quiet_ -= n; reports_ = 0; return; }
        if ((tick_ -= n) <= 0) {
            tick_ = int(sr_ / 20);
            const float g = float(GRID);
            const float x = eng_->blendX(), y = eng_->blendY();
            const bool mangleOnly = pick(get(kpplays), 3) == 1;
            const float px = mangleOnly ? eng_->px() : x, py = mangleOnly ? eng_->py() : y;
            auto q = [&](float v) { return (std::floor(std::min(sat(v), 0.9999f) * g) + 0.5f) / g; };
            const bool lit = touchDown_ || eng_->sounding();
            static const float follow[2] = {0.45f, 0.22f};
            if (!(get(klit) > 0.5f)) for (int k = 0; k < 6; k++) trail_[k] = k & 1 ? py : px;
            for (int k = 0; k < 2; k++) { trail_[2 + 2 * k] += follow[k] * (px - trail_[2 + 2 * k]); trail_[3 + 2 * k] += follow[k] * (py - trail_[3 + 2 * k]); }
            if (lit) { send(kl1x, q(px)); send(kl1y, q(py)); for (int k = 2; k < 6; k++) send(kl1x + k, q(trail_[k])); }
            send(klit, lit ? 1.0f : 0.0f);
            float p[4];
            corners(x, y, p);
            for (int j = 0; j < 4; ++j) send(kglowa + j, std::floor(std::sqrt(p[j]) * 8 + 0.5f) / 8.0f);
            // which sample the display shows: the corner that sounds most while the deck runs, else the last pad
            int shown = eng_->lastSlot();
            if (eng_->deckOn()) { int best = 0; for (int j = 1; j < 4; ++j) if (p[j] > p[best] + 1e-4f) best = j; shown = pick(get(kcorna + best), 8); }
            shown_.store(shown, std::memory_order_relaxed);
            const double pos = eng_->playPos(shown);
            send(khead, pos < 0 ? 0.0f : float(1 + std::min(kCols - 1, std::max(0, int(pos * kCols)))));
        }
        for (int i = 0; dirtyCount_.load(std::memory_order_acquire) > 0 && reports_ < 8 && i < Count; ++i) {
            const int j = reportNext_;
            reportNext_ = (reportNext_ + 1) % Count;
            if (!dirty_[j].exchange(false, std::memory_order_acq_rel)) continue;
            dirtyCount_.fetch_sub(1, std::memory_order_acq_rel);
            notifyHostParameterChanged(j);
            ++reports_;
        }
        reports_ = 0;
    }

    // =============================================== worker thread ===================================================
    void workerLoop() {
#if defined(__linux__)
        setpriority(PRIO_PROCESS, id_t(syscall(SYS_gettid)), 10);
#endif
        workerRound(true);                               // not in the constructor: the MPC would stand still meanwhile
        std::unique_lock<std::mutex> lk(wakeMutex_);
        while (!stop_.load()) {
            wake_.wait_for(lk, std::chrono::milliseconds(30), [this] { return stop_.load(); });
            if (stop_.load()) break;
            lk.unlock();
            delete retired_.exchange(nullptr, std::memory_order_acq_rel);
            if (!picking_.load(std::memory_order_acquire)) workerRound(false);
            lk.lock();
        }
    }
    void workerRound(bool now) {
        if (restored_.exchange(false, std::memory_order_acq_rel)) { bankShown_.clear(); syncKeys(); for (auto& s : serial_) ++s; now = true; }
        if (picked_.exchange(false, std::memory_order_acq_rel)) now = true;
        browserTick();
        banksTick();
        sourcesTick(now);
        picturesTick();
        loaded_.store(true, std::memory_order_release);
    }

    static std::string pluginFolder() {
#if defined(SAMPLEMAYHEMZ_PROBE)
        return ".";
#else
        return mpc::detail::computePluginFolder();
#endif
    }
    void syncKeys() { for (int j = kSound; j < kLive0; ++j) keyLast_[j] = get(j); }
    void say(int j, std::string& slot, const std::string& s) {        // the page re-reads a text when its parameter changes
        { std::lock_guard<std::mutex> lk(txt_); if (slot == s) return; slot = s; }
        set(j, get(j) > 0.5f ? 0.0f : 1.0f);
        mark(j);
    }
    void sayStatus(const std::string& s) { say(kstatus, status_, s); }
    std::string factoryPath(int n) const { return pluginDir_ + "/Content/Samples/" + kFactoryNames[n - 1] + " 90bpm.wav"; }

    std::shared_ptr<const Sample> read(const std::string& file) {
        Audio a;
        if (!loadWav(file, 0.0f, kMaxSeconds, a)) return nullptr;
        return std::shared_ptr<const Sample>(makeSample(std::move(a)));
    }

    void sourcesTick(bool now) {
        bool changed = false, waiting = false;
        const int64_t t = nowMs();
        for (int s = 0; s < 8; ++s) {
            const int src = pick(get(sp(s, s_src)), kFactory + 1);
            const uint32_t ser = src == 0 ? serial_[s] : 0;
            if (src != seenSrc_[s] || ser != seenSer_[s]) { seenSrc_[s] = src; seenSer_[s] = ser; seenAt_[s] = t; }
            if (src == haveSrc_[s] && ser == haveSer_[s]) continue;
            if (!now && t - seenAt_[s] < 220 && !(src == 0 && ser != haveSer_[s])) { waiting = true; continue; }   // a turning knob settles first
            haveSrc_[s] = src; haveSer_[s] = ser;
            std::shared_ptr<const Sample> got;
            std::string info, name;
            if (override_[s]) got = override_[s];
            else if (src > 0) {
                if (!factory_[src - 1]) factory_[src - 1] = read(factoryPath(src));
                got = factory_[src - 1];
                if (!got) { sayStatus(std::string("Missing: ") + kFactoryNames[src - 1]); info = "file is missing"; name = kFactoryNames[src - 1]; }
            } else {
                std::string path;
                { std::lock_guard<std::mutex> lk(txt_); path = userPath_[s]; }
                if (path.empty()) { name = "No file yet"; info = "pick a WAV in the list, then Load"; }
                else {
                    name = fitText(stem(path), 26);
                    std::string found = relocate(path, pluginDir_);
                    if (found.empty()) { shelf_.look(pluginDir_); found = shelf_.path(shelf_.find(path)); }     // the plugin was moved
                    if (found.empty()) { info = "Missing: " + fitText(baseName(path), 28); sayStatus("Missing: " + fitText(baseName(path), 28)); }
                    else {
                        got = read(found);
                        if (!got) { info = "cannot be read (WAV only)"; sayStatus("Cannot read " + fitText(baseName(path), 26)); }
                    }
                }
            }
            if (got) {
                name = fitText(got->name, 26);
                if (name.size() > 6 && name.compare(name.size() - 6, 6, " 90bpm") == 0) name.resize(name.size() - 6);
                char b[80];
                const double secs = got->frames / got->rate;
                std::snprintf(b, sizeof b, "%.1f s, %d beats, %s", secs, got->beats, got->R.empty() ? "mono" : "stereo");
                info = b;
                if (got->fileSeconds > kMaxSeconds + 0.05) info += ", first 30 s";
            }
            set_[s] = got;
            say(ksname1 + 2 * s, sname_[s], name);
            say(ksinfo1 + 2 * s, sinfo_[s], info);
            changed = true;
        }
        if (!changed && !(waiting == false && publish_)) return;
        publish_ = false;
        Load* l = new Load();
        for (int s = 0; s < 8; ++s) l->s[s] = set_[s];
        delete pending_.exchange(l, std::memory_order_acq_rel);      // one the audio thread has not taken yet
    }

    void picturesTick() {
        for (int j = 0; j < 4; ++j) {
            const int s = pick(get(kcorna + j), 8), y = layerOf(j);
            std::string n, m;
            { std::lock_guard<std::mutex> lk(txt_); n = sname_[s]; if (y >= 0) m = sname_[y]; }
            say(kcnamea + j, cname_[j], y < 0 ? fitText(n, 14) : fitText(n, 11) + " +" + std::to_string(y + 1));
            say(klnamea + j, lname_[j], y < 0 ? std::string() : "+ " + fitText(m, 13));
        }
        const int s = shown_.load(std::memory_order_relaxed) & 7;
        std::string n;
        { std::lock_guard<std::mutex> lk(txt_); n = sname_[s]; }
        say(kwname, wname_, std::to_string(s + 1) + "  " + n);
        const Sample* smp = set_[s].get();
        for (int k = 0; k < kCols; ++k) {
            const int v = smp ? smp->wave[k] : 0;
            if (v == colShown_[k]) continue;
            colShown_[k] = v;
            set(kw00 + k, float(v));
            mark(kw00 + k);
        }
    }

    // ----- browser: seven lines around the cursor, any of them can be touched ----------------------------------------
    bool pressed(int j) {
        const float v = get(j);
        if (std::fabs(v - keyLast_[j]) <= 0.25f) return false;
        keyLast_[j] = v;
        return nowMs() >= quietUntil_.load(std::memory_order_relaxed);
    }
    void openFolder(const std::string& dir, const std::string& select) {
        brDir_ = dir;
        int other = 0;
        brList_ = dir.empty() ? listPlaces(pluginDir_) : listFolder(dir, false, &other);
        if (other > 0) sayStatus(std::to_string(other) + " AIFF/MP3/FLAC here: WAV only");
        brCursor_ = 0;
        for (size_t i = 0; i < brList_.size(); ++i) if (brList_[i].path == select) brCursor_ = int(i);
        browserText();
    }
    void browserText() {
        const int n = int(brList_.size());
        for (int k = 0; k < BLINES; ++k) {
            const int i = brCursor_ + k - BLINES / 2;
            std::string s;
            if (i >= 0 && i < n) s = brList_[size_t(i)].dir ? "[" + fitText(brList_[size_t(i)].name, 24) + "]" : fitText(brList_[size_t(i)].name, 26);
            if (n == 0 && k == BLINES / 2) s = brDir_.empty() ? "(no drives found)" : "(no folders or WAV files)";
            say(kbline1 + k, brLines_[k], s);
        }
        say(kbpath, brPath_, (brDir_.empty() ? std::string("Drives & places") : fitText(brDir_, 30)) + "   " + std::to_string(n > 0 ? brCursor_ + 1 : 0) + "/" + std::to_string(n));
    }
    void loadInto(int slot) {
        if (brCursor_ < 0 || brCursor_ >= int(brList_.size())) return;
        const BrowseEntry e = brList_[size_t(brCursor_)];
        if (e.dir) { openFolder(e.path, ""); return; }
        for (int i = 1; i <= kFactory; ++i)
            if (e.path == factoryPath(i)) { set(sp(slot, s_src), float(i)); mark(sp(slot, s_src)); sayStatus("Slot " + std::to_string(slot + 1) + ": " + kFactoryNames[i - 1]); return; }
        useFile(slot, e.path, e.name);
    }
    // The Bank knob: a file of the plugin's Banks folder goes into the slot Bank Slot names, as LOAD does. It follows that slot.
    void banksTick() {
        const int n = bankKnob_.turned(int(std::floor(get(kbank) + 0.5f)), nowMs() < quietUntil_.load(std::memory_order_relaxed));
        if (n == 0 && shelf_.look(pluginDir_)) mark(kbank);                       // back at None: look for new files
        const std::string file = n > 0 ? shelf_.path(n) : std::string();
        const int slot = pick(get(kbankslot), 8);
        if (!file.empty()) {
            Audio a;
            if (loadWav(file, 0.0f, kMaxSeconds, a)) useFile(slot, file, stem(file));
            else sayStatus("Cannot read " + fitText(baseName(file), 26));
        }
        if (!bankKnob_.idle()) return;
        std::string there;                                                       // the player's file in that slot
        if (pick(get(sp(slot, s_src)), kFactory + 1) == 0) { std::lock_guard<std::mutex> lk(txt_); there = userPath_[slot]; }
        const std::string now = std::to_string(slot) + there;
        if (now == bankShown_) return;
        bankShown_ = now;
        const int place = shelf_.find(there);
        set(kbank, float(place)); bankKnob_.set(place);
        mark(kbank);                                                             // the same number may have another name now
    }
    void useFile(int slot, const std::string& path, const std::string& title) {   // the player's file into a slot
        { std::lock_guard<std::mutex> lk(txt_); userPath_[slot] = path; }
        override_[slot].reset();
        ++serial_[slot];
        set(sp(slot, s_src), 0); mark(sp(slot, s_src));
        sayStatus("Slot " + std::to_string(slot + 1) + ": " + fitText(title, 24));
    }
    void browserTick() {
        const int n = int(brList_.size());
        if (pressed(kbrup) && brCursor_ > 0) { --brCursor_; browserText(); }
        if (pressed(kbrdown) && brCursor_ < n - 1) { ++brCursor_; browserText(); }
        if (pressed(kbrback) && !brDir_.empty()) {
            const std::string from = brDir_;
            bool place = false;
            for (const BrowseEntry& pl : listPlaces(pluginDir_)) place = place || pl.path == from;
            const size_t k = from.find_last_of('/');
            openFolder(place || k == std::string::npos || k == 0 ? std::string() : from.substr(0, k), from);
        }
        if (pressed(kbropen) && brCursor_ < int(brList_.size()) && !brList_.empty() && brList_[size_t(brCursor_)].dir) openFolder(brList_[size_t(brCursor_)].path, "");
        for (int k = 0; k < BLINES; ++k)
            if (pressed(kbrpk1 + k)) {
                const int i = brCursor_ + k - BLINES / 2;
                if (i < 0 || i >= int(brList_.size())) continue;
                if (i != brCursor_) { brCursor_ = i; browserText(); }
                else if (brList_[size_t(i)].dir) openFolder(brList_[size_t(i)].path, "");
                break;
            }
        const int to = pick(get(kbrload), 9);            // a LOAD key: the file under the cursor into that slot
        if (to > 0) {
            set(kbrload, 0); mark(kbrload);
            if (nowMs() >= quietUntil_.load(std::memory_order_relaxed)) loadInto(to - 1);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    std::unique_ptr<Engine> eng_;
    std::string pluginDir_;
    std::atomic<Load*> pending_{nullptr}, retired_{nullptr};
    Load* incoming_ = nullptr;
    Load* playing_ = nullptr;
    std::atomic<bool> hard_{true}, soft_{true}, picking_{false}, picked_{false}, restored_{false}, stop_{false}, loaded_{false};
    std::atomic<float> wanted_{44100};
    std::atomic<int64_t> quietUntil_{0};
    std::atomic<int> dirtyCount_{0}, shown_{0};
    std::atomic<bool> dirty_[Count] = {};
    std::atomic<uint32_t> path_[POINTS];                 // 0 = finger up, else x << 16 | y, both 1..65535
    std::atomic<float> memory_[MEMS][SAVED];
    float sr_ = 0, lastX_ = 0.5f, lastY_ = 0.5f, fx_ = 0, fy_ = 0, wroteX_ = -1, wroteY_ = -1, lastProgram_ = 0, trail_[6] = {.5f, .5f, .5f, .5f, .5f, .5f};
    double freeBeat_ = 0, recorded_ = 0;
    bool down_ = false, recording_ = false, wasPlaying_ = false, waited_ = false, wasDown_ = false, touchDown_ = false, programMoved_ = false;
    int odd_ = 0, settle_ = 0, knob_ = 0, tick_ = 0, quiet_ = 0, tell_ = -1, lastPoint_ = -1, reportNext_ = 0, reports_ = 0;
    float kept_[Count] = {}, keyLast_[Count] = {};
    // worker
    std::thread worker_;
    std::mutex wakeMutex_, txt_;
    std::condition_variable wake_;
    std::shared_ptr<const Sample> set_[8], factory_[kFactory], override_[8];
    int seenSrc_[8] = {-1, -1, -1, -1, -1, -1, -1, -1}, haveSrc_[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
    uint32_t serial_[8] = {}, seenSer_[8] = {}, haveSer_[8] = {};
    int64_t seenAt_[8] = {};
    bool publish_ = false;
    gcbanks::Shelf shelf_{ gcbanks::wav }; gcbanks::Knob bankKnob_; std::string bankShown_;
    int colShown_[kCols] = {}, brCursor_ = 0;
    std::vector<BrowseEntry> brList_;
    std::string brDir_;
    // texts, under txt_
    std::string userPath_[8], sname_[8], sinfo_[8], cname_[4], lname_[4], wname_, status_, brPath_, brLines_[BLINES];
};
constexpr int SampleMayhemz::saved[];

namespace {
[[maybe_unused]] VstIntPtr mayhemDispatcher(AEffect* e, VstInt32 opcode, VstInt32 index, VstIntPtr value, void* ptr, float opt) {
    SampleMayhemz* p = e != nullptr && e->object != nullptr ? static_cast<SampleMayhemz*>(static_cast<mpc::Plugin*>(e->object)) : nullptr;
    if (p != nullptr && opcode == effClose) p->stopWorker();
    const bool program = p != nullptr && opcode == effSetProgram;
    if (program) p->beforePick();
    const VstIntPtr r = gc::PresetReporting<SampleMayhemz>::dispatcher(e, opcode, index, value, ptr, opt);
    if (program) p->afterPick();
    return r;
}
}  // namespace

#ifndef SAMPLEMAYHEMZ_PROBE
extern "C" MPC_EXPORT AEffect* VSTPluginMain(audioMasterCallback host) {
    AEffect* e = gc::PresetReporting<SampleMayhemz>::create(host);
    if (e == nullptr) return nullptr;
    e->dispatcher = &mayhemDispatcher;
    if (e->object != nullptr) static_cast<SampleMayhemz*>(static_cast<mpc::Plugin*>(e->object))->startWorker();
    return e;
}
#if defined(__APPLE__)
extern "C" MPC_EXPORT AEffect* main_macho(audioMasterCallback host) { return VSTPluginMain(host); }
#endif
#endif

// Sample Mayhemz probe: measures the plugin on the PC, from the project folder.
//   probe idle | blend | time | scratch | clicks | load | play | files | state | blocks | programs | sounds | levels | cpu | fuzz <from> <to> | demos
#define GC_PLUGIN_ENTRY(X)
#define SAMPLEMAYHEMZ_PROBE
#include "../src/SampleMayhemz.cpp"
#include <set>
#include <chrono>
#include <cstdio>
#include <functional>
#if defined(_WIN32)
extern "C" __declspec(dllimport) int __stdcall QueryThreadCycleTime(void*, unsigned long long*);
extern "C" __declspec(dllimport) void* __stdcall GetCurrentThread();
#include <x86intrin.h>
// time this thread really ran, in seconds: other programs on the PC do not count
static double threadSeconds() {
    static const double hz = [] {
        const auto a = std::chrono::steady_clock::now(); const unsigned long long c = __rdtsc();
        while (std::chrono::steady_clock::now() - a < std::chrono::milliseconds(100)) {}
        return double(__rdtsc() - c) / std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count();
    }();
    unsigned long long c = 0; QueryThreadCycleTime(GetCurrentThread(), &c); return double(c) / hz;
}
#else
static double threadSeconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
#endif

typedef std::vector<float> Buf;
static int fails = 0;
#define CHECK(ok, ...) do { const bool o_ = (ok); if (!o_) fails++; std::printf("%s ", o_ ? "PASS" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

static double db(double v) { return 20 * std::log10(v + 1e-9); }
static double rms(const Buf& a, size_t f, size_t t) { double e = 0; for (size_t i = f; i < t; i++) e += double(a[i]) * a[i]; return std::sqrt(e / double(t - f)); }
static double top(const Buf& a, size_t f = 0, size_t t = 0) { double m = 0; if (!t) t = a.size(); for (size_t i = f; i < t; i++) m = std::isfinite(a[i]) ? std::max(m, double(std::fabs(a[i]))) : 1e9; return m; }
static double sharp(const Buf& a, size_t f, size_t t) { double m = 0; for (size_t i = std::max(f, size_t(2)); i < t; i++) m = std::max(m, double(std::fabs(a[i] - 2 * a[i - 1] + a[i - 2]))); return m; }
static uint32_t rnd(uint32_t& s) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
static float nz(uint32_t& s) { return float(rnd(s) >> 8) * (2.0f / 16777216.0f) - 1.0f; }

static void writeWav(const std::string& p, const Buf& l, const Buf& r, int sr) {
    FILE* f = std::fopen(p.c_str(), "wb");
    if (!f) return;
    const uint32_t n = uint32_t(l.size() * 4);
    auto u = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto h = [&](int v) { const uint16_t w = uint16_t(v); std::fwrite(&w, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); u(36 + n); std::fwrite("WAVEfmt ", 1, 8, f); u(16); h(1); h(2); u(uint32_t(sr)); u(uint32_t(sr * 4)); h(4); h(16); std::fwrite("data", 1, 4, f); u(n);
    for (size_t i = 0; i < l.size(); i++) { h(int(clampf(l[i], -1, 1) * 32767)); h(int(clampf(r[i], -1, 1) * 32767)); }
    std::fclose(f);
}

static std::shared_ptr<const Sample> smp(const Buf& x, int rate = 44100, const char* name = "t") {
    Audio a;
    a.L = x; a.rate = rate; a.name = name; a.path = name; a.fileSeconds = double(x.size()) / rate;
    return std::shared_ptr<const Sample>(makeSample(std::move(a)));
}
static Buf noiseBuf(uint32_t seed, int n) { Buf b(size_t(n), 0.0f); uint32_t s = seed * 2654435761u + 1; for (auto& v : b) v = 0.3f * nz(s); return b; }
static Buf sineBuf(double hz, int n, double amp = 0.3) { Buf b(size_t(n), 0.0f); for (int i = 0; i < n; i++) b[size_t(i)] = float(amp * std::sin(2 * 3.14159265358979 * hz * i / 44100.0)); return b; }
static constexpr int LOOP = 235200;                          // 8 beats at 90 bpm, 44.1 kHz

struct Host {
    std::unique_ptr<SampleMayhemz> p{new SampleMayhemz};
    int sr;
    double pos = 0, bpm = 90, spent = 0;
    bool play = true, timed = false;
    uint32_t s = 7;
    std::vector<mpc::MidiEvent> pending;
    explicit Host(int r = 44100) : sr(r) { p->prepare(r, 512); p->testAwake(); skip(0.05); pos = 0; spent = 0; }
    void set(int i, float v) { p->set(i, v); }
    float get(int i) const { return p->get(i); }
    void touch(float x, float y) { p->setNormalised(ktx, x); p->setNormalised(kty, y); }
    void lift() { touch(0, 0); }
    void note(int n, int vel = 100) { mpc::MidiEvent e; e.data[0] = 0x90; e.data[1] = uint8_t(n); e.data[2] = uint8_t(vel); e.size = 3; pending.push_back(e); }
    void off(int n) { mpc::MidiEvent e; e.data[0] = 0x80; e.data[1] = uint8_t(n); e.size = 3; pending.push_back(e); }
    void pad(int k) { note(36 + k); }
    void round() { p->testRound(); }
    // appends seconds of sound to L, R. block 0 = random sizes
    void run(Buf& L, Buf& R, size_t frames, int block = 128, const std::function<void(size_t)>& each = nullptr) {
        size_t at = 0;
        const size_t base = L.size();
        L.resize(base + frames); R.resize(base + frames);
        while (at < frames) {
            if (each) each(base + at);
            const int n = int(std::min(size_t(block > 0 ? block : 1 + rnd(s) % 700), frames - at));
            float* o[2] = {&L[base + at], &R[base + at]};
            mpc::ProcessContext c;
            c.outputs = o; c.numOutputs = 2; c.numFrames = n; c.sampleRate = sr;
            c.transport.valid = c.transport.tempoValid = c.transport.ppqValid = true;
            c.transport.playing = play; c.transport.bpm = bpm; c.transport.ppqPos = pos;
            c.midi = pending.data(); c.numMidiEvents = int(pending.size());
            const double a = timed ? threadSeconds() : 0;
            { mpc::ScopedDenormalsOff off; p->process(c); }
            if (timed) spent += threadSeconds() - a;
            pending.clear();
            if (play) pos += n * bpm / (60.0 * sr);
            at += size_t(n);
        }
    }
    Buf run(double secs, int block = 128) { Buf L, R; run(L, R, size_t(secs * sr), block); return L; }
    void skip(double secs) { run(secs); }
    // plain settings for measuring: no mangle, no age, everything loops, in time
    void plain(int blend = bFade) {
        set(kfxa, 0); set(kfxb, 0); set(kage, 0); set(ktail, 0); set(kblend, float(blend)); set(kglide, 1);
        for (int s = 0; s < 8; s++) { set(sp(s, s_mode), 1); set(sp(s, s_sync), 2); }
    }
    void samples(const std::shared_ptr<const Sample>* s, int n = 4) { for (int i = 0; i < n; i++) p->testSample(i, s[i]); skip(0.05); }
};

static void idle() {
    for (int sr : {44100, 48000, 96000}) {
        Host h(sr);
        CHECK(top(h.run(2.0)) == 0, "%d Hz: samples loaded, nothing played: exact silence", sr);
        h.pad(0); Buf a = h.run(1.0);
        CHECK(rms(a, a.size() / 2, a.size()) > 0.01, "%d Hz: pad 1 sounds at once (%.1f dB)", sr, db(rms(a, a.size() / 2, a.size())));
        h.pad(0); Buf b = h.run(2.0);
        CHECK(top(b, size_t(sr)) == 0, "%d Hz: the same pad stops it: exact silence again", sr);
    }
    { Host h; for (int s = 0; s < 8; s++) h.set(sp(s, s_src), 0); h.round(); h.skip(0.2); h.pad(0); h.pad(5); h.touch(0.5f, 0.5f); Buf a = h.run(2.0);
      CHECK(top(a) == 0, "no files at all: silence, no crash"); }
    { Host h; h.play = true; h.pad(0); h.skip(1); h.play = false; Buf a = h.run(3.0); CHECK(top(a, size_t(h.sr) * 2) == 0, "transport stop releases a latched loop"); }
    { Host h; h.set(kage, 100); h.pad(0); h.skip(1); h.pad(0); Buf a = h.run(4.0); CHECK(top(a, size_t(h.sr) * 3) == 0, "Age 100 after a stop: exact silence, no hiss left"); }
    { Host h; h.set(ktail, 80); h.touch(0.5f, 0.5f); h.skip(1.5); h.lift(); Buf a = h.run(40.0); CHECK(top(a, size_t(h.sr) * 30) == 0, "a long Tail dies to exact silence (%.0f dB after 1 s)", db(rms(a, size_t(h.sr), size_t(h.sr) * 2))); }
}

// ---- blend -----------------------------------------------------------------------------------------------------------
static double centroid(const Buf& a, size_t f, int sr) {
    constexpr int N = 4096;
    double num = 0, den = 0;
    static float re[N], im[N];
    for (size_t at = f; at + N <= a.size(); at += N) {
        for (int i = 0; i < N; i++) { re[i] = a[at + size_t(i)] * float(0.5 - 0.5 * std::cos(2 * 3.14159265 * i / N)); im[i] = 0; }
        for (int i = 1, j = 0; i < N; i++) { int bit = N >> 1; for (; j & bit; bit >>= 1) j ^= bit; j |= bit; if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); } }
        for (int len = 2; len <= N; len <<= 1) { const double ang = -2 * 3.14159265358979 / len; for (int i = 0; i < N; i += len) for (int k = 0; k < len / 2; k++) { const float wr = float(std::cos(ang * k)), wi = float(std::sin(ang * k)); const int u = i + k, v = u + len / 2; const float tr = re[v] * wr - im[v] * wi, ti = re[v] * wi + im[v] * wr; re[v] = re[u] - tr; im[v] = im[u] - ti; re[u] += tr; im[u] += ti; } }
        for (int k = 1; k < N / 2; k++) { const double m = double(re[k]) * re[k] + double(im[k]) * im[k]; num += m * k * sr / N; den += m; }
    }
    return den > 0 ? num / den : 0;
}
// best correlation of out with the looped source around the expected delay
static double match(const Buf& out, size_t f, size_t t, const Buf& src, int delay) {
    double best = 0;
    for (int d = delay - 700; d <= delay + 700; d++) {
        double xy = 0, xx = 0, yy = 0;
        for (size_t i = f; i < t; i += 3) {
            const int64_t k = int64_t(i) - d;
            const float s = src[size_t((k % int64_t(src.size()) + int64_t(src.size())) % int64_t(src.size()))];
            xy += double(out[i]) * s; xx += double(out[i]) * out[i]; yy += double(s) * s;
        }
        best = std::max(best, xy / std::sqrt(xx * yy + 1e-12));
    }
    return best;
}
static void blend() {
    {   // Fade: equal power over the whole pad
        std::shared_ptr<const Sample> s[4]; for (int i = 0; i < 4; i++) s[i] = smp(noiseBuf(uint32_t(i + 3), LOOP));
        Host h; h.plain(); h.samples(s); h.pad(0); h.skip(0.3);
        double lo = 99, hi = -99;
        for (int ix = 0; ix < 5; ix++) for (int iy = 0; iy < 5; iy++) {
            h.set(kbx, float(ix * 25)); h.set(kby, float(iy * 25)); h.skip(0.3);
            const Buf a = h.run(1.0); const double v = db(rms(a, 0, a.size())); lo = std::min(lo, v); hi = std::max(hi, v);
        }
        CHECK(hi - lo <= 1.5, "Fade: loudness over 25 places within %.2f dB (%.1f .. %.1f)", hi - lo, lo, hi);
    }
    // four sounds of very different colour
    Buf src[4];
    src[0] = sineBuf(220, LOOP); for (int i = 0; i < LOOP; i++) src[0][size_t(i)] += 0.15f * float(std::sin(2 * 3.14159265 * 441.3 * i / 44100.0));
    { uint32_t q = 5; float lp = 0; src[1] = Buf(LOOP); for (auto& v : src[1]) { const float n = nz(q); lp += 0.15f * (n - lp); v = 0.5f * lp; } }
    { uint32_t q = 9; float prev = 0; src[2] = Buf(LOOP); for (auto& v : src[2]) { const float n = nz(q); v = 0.15f * (n - prev); prev = n; } }
    src[3] = sineBuf(1500, LOOP);
    std::shared_ptr<const Sample> s[4]; for (int i = 0; i < 4; i++) s[i] = smp(src[i]);
    const float cx[4] = {0, 100, 0, 100}, cy[4] = {100, 100, 0, 0};
    const char* names[6] = {"Fade", "Morph", "Vocode", "Grains", "Slices", "Bands"};
    for (int mode : {int(bFade), int(bMorph), int(bSlices), int(bBands)}) {
        double worst = 1;
        for (int j = 0; j < 4; j++) {
            Host h; h.plain(mode); h.set(kbx, cx[j]); h.set(kby, cy[j]); h.samples(s); h.pos = 0; h.pad(j);
            h.set(kpmove, 0);
            Buf L, R; h.run(L, R, 3 * 44100);
            // the deck starts when the pad is hit, at the song's place; the place in the loop is the song's
            worst = std::min(worst, match(L, 44100, 3 * 44100, src[j], 0));
        }
        CHECK(worst > 0.97, "%s: at each corner the output is that corner's sample (correlation %.3f at the worst)", names[mode], worst);
    }
    for (int mode = 0; mode < 6; mode++) {
        Host h; h.plain(mode); h.samples(s); h.pad(0); h.skip(0.3);
        std::vector<double> c, lv;
        for (int k = 0; k <= 10; k++) { h.set(kbx, float(k * 10)); h.set(kby, 100); h.skip(0.4); const Buf a = h.run(2.0); c.push_back(centroid(a, 0, 44100)); lv.push_back(db(rms(a, 0, a.size()))); }
        const double span = std::fabs(c.back() - c.front());
        double jump = 0; for (size_t k = 1; k < c.size(); k++) jump = std::max(jump, std::fabs(c[k] - c[k - 1]));
        std::printf("INFO %-6s top edge A->B: centroid %4.0f %4.0f %4.0f %4.0f %4.0f Hz, level %.1f %.1f %.1f dB, biggest step %.0f%% of the way\n", names[mode], c[0], c[2], c[5], c[8], c[10], lv[0], lv[5], lv[10], span > 1 ? 100 * jump / span : 0.0);
        if (mode == bMorph) CHECK(span > 100 && jump < 0.45 * span, "Morph: the colour moves from A to B in steps of at most %.0f%% of the way", 100 * jump / span);
        else CHECK(lv[5] > lv[0] - 14 && lv[5] > lv[10] - 14, "%s: the middle of an edge is not a hole", names[mode]);
    }
}

// ---- time ------------------------------------------------------------------------------------------------------------
static std::vector<double> bursts(const Buf& a, int sr) {
    std::vector<double> at; double env = 0; size_t dead = 0;
    for (size_t i = 0; i < a.size(); i++) { env = std::fabs(a[i]); if (i >= dead && env > 0.08) { at.push_back(double(i)); dead = i + size_t(sr) / 2; } }
    return at;
}
static double pitchOf(const Buf& a, size_t f, size_t t, int sr) {
    double first = -1, last = -1; int k = 0;
    for (size_t i = f + 1; i < t; i++) if (a[i - 1] < 0 && a[i] >= 0) { const double z = double(i - 1) - a[i - 1] / double(a[i] - a[i - 1]); if (first < 0) first = z; else ++k; last = z; }
    return k > 0 ? k * sr / (last - first) : 0;
}
static Buf clicker() { Buf b(LOOP, 0.0f); uint32_t q = 3; for (int i = 0; i < 700; i++) b[size_t(i)] = 0.6f * nz(q) * (1 - i / 700.0f); return b; }
static void timeTests() {
    for (double bpm : {90.0, 120.0, 67.0}) {
        Host h; h.bpm = bpm; h.plain(); auto c = smp(clicker()); std::shared_ptr<const Sample> s[4] = {c, c, c, c}; h.samples(s); h.pos = 0; h.pad(0);
        const double beatLen = 60 / bpm * 44100;
        const Buf a = h.run(8 * 60 / bpm * 6 + 0.5);
        const auto t = bursts(a, 44100);
        const double per = t.size() > 3 ? (t.back() - t[1]) / double(t.size() - 2) : 0;
        CHECK(std::fabs(per / (8 * beatLen) - 1) < 0.001, "Stretch at %.0f bpm: the loop is %.4f s (8 beats = %.4f s), %zu passes", bpm, per / 44100, 8 * beatLen / 44100, t.size());
    }
    for (int sync : {2, 1}) {
        Host h; h.bpm = 120; h.plain(); for (int i = 0; i < 4; i++) h.set(sp(i, s_sync), float(sync));
        auto c = smp(sineBuf(441.0, LOOP)); std::shared_ptr<const Sample> s[4] = {c, c, c, c}; h.samples(s); h.pad(0);
        const Buf a = h.run(10.0);
        const double f = pitchOf(a, 44100, a.size(), 44100), want = sync == 2 ? 441.0 : 588.0;
        CHECK(std::fabs(1200 * std::log2(f / want)) < 5, "%s at 120 bpm (file 90): %.2f Hz, %+.1f cents from %.0f", sync == 2 ? "Stretch" : "Repitch", f, 1200 * std::log2(f / want), want);
    }
    for (int sr : {48000, 96000}) {
        Host h(sr); h.plain(); auto c = smp(sineBuf(441.0, LOOP)); std::shared_ptr<const Sample> s[4] = {c, c, c, c}; h.samples(s); h.pad(0);
        const Buf a = h.run(4.0); const double f = pitchOf(a, size_t(sr), a.size(), sr);
        CHECK(std::fabs(1200 * std::log2(f / 441)) < 5, "%d Hz host: %.2f Hz from a 441 Hz file", sr, f);
    }
    {   // five minutes, transport running and then stopped: every pass of the loop against where the song says it is
        for (int playing : {1, 0}) {
            Host h; h.bpm = 120; h.play = playing != 0; h.plain(); auto c = smp(clicker()); std::shared_ptr<const Sample> s[4] = {c, c, c, c}; h.samples(s); h.pos = 0; h.pad(0);
            Buf L, R; std::vector<double> err; size_t base = 0; const double per = 4.0 * 44100; double first = -1;
            for (int k = 0; k < 31; k++) {
                L.clear(); R.clear(); h.run(L, R, 10 * 44100, 512);
                for (double at : bursts(L, 44100)) { const double g = double(base) + at; if (first < 0) { first = g; continue; } const double d = g - first; err.push_back((d - per * std::floor(d / per + 0.5)) / 44.1); }
                base += L.size();
            }
            double early = 0, late = 0, most = 0; const size_t q = err.size() / 5;
            for (size_t i = 0; i < q; i++) { early += err[i] / q; late += err[err.size() - 1 - i] / q; }
            for (double e : err) most = std::max(most, std::fabs(e));
            CHECK(err.size() > 70 && std::fabs(late - early) < 2.0 && most < 12, "five minutes (%s): %zu passes, drift %.2f ms from the first minute to the last, a pass is at most %.1f ms off", playing ? "song playing" : "song stopped", err.size() + 1, late - early, most);
        }
    }
    {   // the song jumps: the loop is at the right place at once
        Host h; h.bpm = 120; h.plain(); auto c = smp(clicker()); std::shared_ptr<const Sample> s[4] = {c, c, c, c}; h.samples(s); h.pos = 0; h.pad(0); h.skip(2.3);
        h.pos = 63.0;                                        // one beat before the loop comes round
        const Buf a = h.run(2.0); const auto t = bursts(a, 44100);
        CHECK(!t.empty() && std::fabs(t[0] - 22050) < 0.012 * 44100, "after a jump the loop start is at %.3f s (0.500 wanted)", t.empty() ? -1.0 : t[0] / 44100);
    }
}

// ---- scratch: the finger is the record ---------------------------------------------------------------------------------
static void scratch() {
    FxSlot fx; fx.type = fScratch;
    Now now; now.sr = 44100; now.perSample = 2.0 / 44100; now.x = 0.5f; now.y = 1.0f;
    const float span = 22050;                                // one beat at 120
    const int lead = 66150;
    float in[32], out[32], oR[32];
    int64_t n = 0;
    auto ramp = [](int64_t i) { return float(i % 131072) / 262144.0f + 0.25f; };     // the value says where on the record
    for (; n < lead; n += 32) { for (int i = 0; i < 32; i++) in[i] = ramp(n + i); now.on = false; fx.run(in, in, out, oR, 32, now); }
    const int64_t frozen = n;
    now.on = true; now.struck = true;
    auto where = [&](float v) { return double(v - 0.25f) * 262144.0; };
    auto step = [&](float x) { now.x = x; fx.run(in, in, out, oR, 32, now); now.struck = false; return out[31]; };
    // hold still: the record stands, silence
    double held = 0; for (int k = 0; k < 200; k++) { const float v = step(0.5f); if (k > 100) held = std::max(held, double(std::fabs(v))); }
    CHECK(held < 1e-3, "a finger held still is a silent record (%.5f)", held);
    double worstF = 0, worstB = 0; bool down = true; double last = 0;
    for (int k = 0; k < 700; k++) {                          // slowly forward, then slowly back
        const float x = k < 350 ? 0.5f + 0.25f * float(k) / 350 : 0.75f - 0.45f * float(k - 350) / 350;
        const float v = step(x);
        const double want = double(frozen) - span + (x - 0.5f) * 2 * span, got = where(v);
        if (k > 60 && k < 340) { worstF = std::max(worstF, std::fabs(got - want)); if (k > 62 && got <= last) down = false; }
        if (k > 420) { worstB = std::max(worstB, std::fabs(got - want)); if (got >= last) down = false; }
        last = got;
    }
    CHECK(worstF < 1200 && worstB < 1800, "the sound is where the finger is: within %.0f samples forward, %.0f back (of %.0f a beat)", worstF, worstB, double(span));
    CHECK(down, "forward plays forward, back plays backwards");
}

// ---- clicks ----------------------------------------------------------------------------------------------------------
static void clicks() {
    Buf tones[8]; std::shared_ptr<const Sample> s[8];
    for (int i = 0; i < 8; i++) { tones[i] = sineBuf(210.0 + 0.0 * i, LOOP); s[i] = smp(tones[i]); }
    const double own = sharp(sineBuf(210, 1000), 2, 1000);
    auto rig = [&](Host& h, int blend = bFade) { h.plain(blend); h.samples(s, 8); h.set(kpmove, 0); h.set(kbx, 0); h.set(kby, 100); };
    auto judge = [&](const char* what, const Buf& a, double limit = 0.02) { CHECK(sharp(a, 0, a.size()) < limit, "%s: sharpest corner %.4f (the tone alone %.4f)", what, sharp(a, 0, a.size()), own); };
    { Host h; rig(h); Buf L, R; h.pad(0); h.run(L, R, 22050); h.p->testSample(0, smp(sineBuf(330, LOOP))); h.run(L, R, 22050); h.p->testSample(0, s[0]); h.run(L, R, 22050); judge("a corner's sample changed while it plays", L); }
    { Host h; rig(h); for (int i = 4; i < 8; i++) h.set(sp(i, s_mode), 0); Buf L, R; for (int k = 0; k < 12; k++) { h.pad(4 + (k % 2)); h.run(L, R, 3000 + 517 * k); } h.run(L, R, 22050); judge("a one-shot pad hit again and again", L); }
    { Host h; rig(h); h.set(sp(0, s_mode), 0); Buf L, R; for (int k = 0; k < 10; k++) { h.pad(0); h.run(L, R, 4000 + 911 * k); } h.run(L, R, 44100); judge("a corner one-shot hit again and again", L); }
    { Host h; rig(h); h.set(sp(5, s_mode), 0); Buf L, R; for (int k = 0; k < 8; k++) { h.pad(8 + k); h.run(L, R, 2500); } h.run(L, R, 44100); judge("cue pads in a row", L, 0.03); }
    { Host h; rig(h); Buf L, R; h.pad(0); h.run(L, R, 22050); h.set(kfxa, fSkip); h.set(kpplays, 1); h.touch(0.6f, 0.3f); h.run(L, R, 4 * 44100); h.lift(); h.run(L, R, 22050); judge("Skip", L, 0.03); }
    for (int fx : {int(fScratch), int(fTapeStop), int(fRewind), int(fStutter), int(fSliceRepeat), int(fFreeze), int(fGrainShift), int(fStretch), int(fHalfSpeed), int(fReverse), int(fDJFilter), int(fEchoOut), int(fGate), int(fChop), int(fVinylAge)}) {
        Host h; rig(h); Buf L, R; h.pad(0); h.run(L, R, 22050); h.set(kfxa, float(fx)); h.set(kpplays, 1);
        h.touch(0.45f, 0.4f); h.run(L, R, 44100); h.touch(0.7f, 0.6f); h.run(L, R, 44100); h.lift(); h.run(L, R, 22050);
        judge(descriptor(kfxa).choices[size_t(fx)].c_str(), L, fx == fVinylAge ? 0.4 : 0.035);
    }
    { Host h; rig(h); Buf L, R; h.pad(0); for (int m : {0, 1, 2, 3, 4, 5, 0}) { h.set(kblend, float(m)); h.run(L, R, 22050); } judge("Blend Mode turned through all six", L, 0.03); }
    { Host h; rig(h); Buf L, R; h.pad(0); h.run(L, R, 8000); for (int k = 0; k < 30; k++) { h.set(kbx, float((k * 37) % 101)); h.set(kby, float((k * 61) % 101)); h.set(kvolume, float(-(k % 7))); h.set(sp(0, s_level), float(60 + k % 30)); h.run(L, R, 2000); } judge("knobs moved hard while playing", L, 0.02); }
}

// ---- loading while playing -------------------------------------------------------------------------------------------
static void loading() {
    Host h; h.pad(0); h.set(kage, 30); Buf L, R; uint32_t q = 11;
    for (int k = 0; k < 160; k++) {
        const int slot = int(rnd(q) % 8);
        if (k % 3 == 0) h.p->testSample(slot, smp(noiseBuf(q, 2000 + int(q % 60000))));
        else if (k % 3 == 1) h.p->testSample(slot, nullptr);
        else { h.set(sp(slot, s_src), float(1 + rnd(q) % kFactory)); h.round(); }
        if (k % 5 == 0) h.pad(int(rnd(q) % 16));
        if (k % 11 == 0) h.set(kblend, float(rnd(q) % 6));
        h.run(L, R, 700 + rnd(q) % 3000, 0);
    }
    CHECK(top(L) <= 0.89 && top(R) <= 0.89, "160 loads and unloads while playing: peak %.3f, nothing broken", std::max(top(L), top(R)));
}

// ---- playing -----------------------------------------------------------------------------------------------------------
static void playing() {
    { Host h; h.set(sp(4, s_mode), 0); h.pad(4); const Buf a = h.run(1.0); CHECK(rms(a, 4410, 22050) > 0.01, "pad 5 (no corner) plays its sample once"); const Buf b = h.run(6.0); CHECK(top(b, size_t(5) * 44100) == 0, "and ends"); }
    { Host h; h.set(sp(0, s_mode), 0); h.pad(0); h.skip(5.0); const Buf a = h.run(2.0); CHECK(top(a, 44100) == 0, "a corner pad as One Shot plays once"); }
    { Host h; h.set(sp(0, s_mode), 2); h.pad(0); const Buf a = h.run(1.0); h.off(36); const Buf b = h.run(1.0); CHECK(rms(a, 22050, 44100) > 0.01 && top(b, 22050) == 0, "Gate: sounds while held, stops with the pad"); }
    { Host h; h.set(sp(5, s_mode), 2); h.pad(5); const Buf a = h.run(1.0); h.off(41); const Buf b = h.run(1.0); CHECK(rms(a, 4410, 44100) > 0.005 && top(b, 22050) == 0, "Gate on a free pad too"); }
    { Host h; h.pad(0); h.skip(0.2); h.pad(0); h.skip(0.5); int heard = 0; for (int k = 0; k < 8; k++) { h.pad(8 + k); const Buf a = h.run(0.3); heard += top(a) > 0.01; h.skip(0.6); } CHECK(heard >= 7, "pads 9-16 play the eight cues of the last slot (%d of 8 heard)", heard); }
    { Host h; h.set(kcues, 1); h.pad(2); h.pad(2); h.skip(0.5); h.pad(9); CHECK(top(h.run(0.5)) > 0.01, "cues at the hits sound too"); }
    { Host h; h.pad(1); h.skip(0.1); CHECK(h.get(kbx) == 100 && h.get(kby) == 100, "Pads Move: pad 2 takes the blend point to corner B (%.0f %.0f)", h.get(kbx), h.get(kby)); h.set(kpmove, 0); h.pad(2); h.skip(0.1); CHECK(h.get(kbx) == 100, "Pads Move off: it stays"); }
    { Host h; h.set(sp(4, s_choke), 1); h.set(sp(5, s_choke), 1); h.set(sp(4, s_mode), 1); h.set(sp(5, s_mode), 0); h.pad(4); h.skip(0.5); h.pad(5); h.skip(7.0); CHECK(top(h.run(1.0)) == 0, "Choke: the second pad of a group ends the first"); }
    { Host h; h.touch(0.5f, 0.5f); const Buf a = h.run(1.0); CHECK(rms(a, 22050, 44100) > 0.01, "a finger alone starts the sound"); h.lift(); const Buf b = h.run(1.0); CHECK(top(b, 22050) == 0, "and it stops when the finger lifts"); }
    { Host h; h.set(kplay, 1); h.plain(); for (int i = 0; i < 4; i++) h.p->testSample(i, smp(sineBuf(441, LOOP))); h.note(60); const Buf a = h.run(2.0); const double f = pitchOf(a, 22050, a.size(), 44100); CHECK(std::fabs(1200 * std::log2(f / 441)) < 12, "Keys: note 60 is the blend as it is (%.1f Hz)", f); h.off(60); h.skip(1); h.note(67); const Buf b = h.run(2.0); const double g = pitchOf(b, 22050, b.size(), 44100); CHECK(std::fabs(1200 * std::log2(g / 660.7)) < 15, "Keys: note 67 is a fifth up (%.1f Hz)", g); h.off(67); const Buf c = h.run(1.0); CHECK(top(c, 22050) == 0, "Keys: silent after the note ends"); }
    { Host h; h.set(kplay, 1); for (int k = 0; k < 10; k++) h.note(48 + k * 3); const Buf a = h.run(1.0); CHECK(top(a) <= 0.89 && rms(a, 22050, 44100) > 0.01, "Keys: ten notes, six voices, peak %.2f", top(a)); }
}

// ---- files -------------------------------------------------------------------------------------------------------------
static void putWav(const std::string& p, int channels, int bits, int rate, uint32_t frames, uint32_t claimed, int format = 1) {
    FILE* f = std::fopen(p.c_str(), "wb");
    if (!f) return;
    auto u = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto h = [&](int v) { const uint16_t w = uint16_t(v); std::fwrite(&w, 2, 1, f); };
    const int bytes = bits / 8;
    std::fwrite("RIFF", 1, 4, f); u(36 + claimed * uint32_t(channels * bytes)); std::fwrite("WAVEfmt ", 1, 8, f); u(16); h(format); h(channels); u(uint32_t(rate)); u(uint32_t(rate * channels * bytes)); h(channels * bytes); h(bits); std::fwrite("data", 1, 4, f); u(claimed * uint32_t(channels * bytes));
    for (uint32_t i = 0; i < frames; i++) {
        const double x = 0.5 * std::sin(2 * 3.14159265 * 300.0 * i / rate);
        for (int c = 0; c < channels; c++) {
            if (format == 3) { const float v = float(x); std::fwrite(&v, 4, 1, f); }
            else if (bits == 8) { const uint8_t v = uint8_t(128 + x * 127); std::fwrite(&v, 1, 1, f); }
            else { const int32_t v = int32_t(x * (bits == 32 ? 2147483000.0 : bits == 24 ? 8388000.0 : 32700.0)); std::fwrite(&v, size_t(bytes), 1, f); }
        }
    }
    std::fclose(f);
}
static void files() {
    const std::string d = "build/tmp/";
    struct Case { const char* name; int ch, bits, rate; uint32_t frames, claimed; int format; bool ok; };
    const Case cases[] = {{"mono16", 1, 16, 44100, 44100, 44100, 1, true}, {"stereo24", 2, 24, 48000, 48000, 48000, 1, true}, {"stereo32", 2, 32, 44100, 44100, 44100, 1, true}, {"float32", 2, 32, 44100, 44100, 44100, 3, true}, {"eight", 1, 8, 22050, 22050, 22050, 1, true},
                          {"fast96", 2, 24, 96000, 96000, 96000, 1, true}, {"truncated", 2, 16, 44100, 10000, 2000000, 1, true}, {"long45s", 1, 16, 44100, 44100 * 45, 44100 * 45, 1, true}, {"tiny", 1, 16, 44100, 10, 10, 1, false}, {"hugeclaim", 2, 16, 44100, 0, 0x3FFFFFFFu, 1, false}};
    for (const Case& c : cases) {
        const std::string p = d + c.name + ".wav";
        putWav(p, c.ch, c.bits, c.rate, c.frames, c.claimed, c.format);
        Audio a;
        const bool ok = loadWav(p, 0, kMaxSeconds, a);
        double secs = ok ? double(a.L.size()) / a.rate : 0;
        CHECK(ok == c.ok && (!ok || (secs <= 30.001 && secs > 0.1)), "%-10s %s, %.2f s at %d Hz", c.name, ok ? "reads" : "refused", secs, ok ? int(a.rate) : 0);
    }
    { FILE* f = std::fopen((d + "junk.wav").c_str(), "wb"); if (f) { std::fwrite("RIFF\xff\xff\xff\xffWAVEfmt \xff\xff\xff\x7f", 1, 20, f); std::fclose(f); } Audio a; CHECK(!loadWav(d + "junk.wav", 0, kMaxSeconds, a) && !loadWav(d + "nothing.wav", 0, kMaxSeconds, a), "rubbish and a missing file are refused"); }
}

// ---- state, memories, motion ---------------------------------------------------------------------------------------------
static std::string text(Host& h, int j) { std::string s; h.p->formatValue(j, h.get(j), s); return s; }
static void pick(Host& h, int k);
static void state() {
    { Host h; for (int i = 0; i < 8; i++) CHECK(!text(h, ksname1 + 2 * i).empty(), "slot %d shows '%s', %s", i + 1, text(h, ksname1 + 2 * i).c_str(), text(h, ksinfo1 + 2 * i).c_str()); }
    { Host h; h.set(sp(0, s_src), 0); h.round(); h.skip(0.1); CHECK(text(h, ksname1).find("No file") != std::string::npos, "Your File with none picked says so: '%s'", text(h, ksname1).c_str()); }
    { Host h; h.skip(2.2); h.set(kmem, 3); h.skip(0.2); CHECK(h.get(kblend) == bGrains && h.get(kmem) == 0 && h.get(kmemlit) == 3, "memory 3 recalls Grains");
      h.set(kblend, bBands); h.set(kwrite, 1); h.set(kmem, 5); h.skip(0.2); CHECK(h.get(kwrite) == 0, "Write + 5 stores, Write goes out"); h.set(kmem, 1); h.skip(0.2); h.set(kmem, 5); h.skip(0.2); CHECK(h.get(kblend) == bBands, "and 5 brings it back");
      h.set(kmotion, 1); for (int k = 0; k < 200; k++) { h.touch(0.1f + 0.004f * float(k), 0.5f); h.skip(0.01); } h.lift(); h.skip(4); CHECK(h.get(kmotion) == 2, "Motion records a bar and plays it");
      const int pts = h.p->motionPoints();
      const std::vector<uint8_t> st = h.p->internalSaveState(); Host g; g.p->internalLoadState(st.data(), st.size()); g.p->testAwake(); g.round(); g.skip(2.2); g.set(kmem, 5); g.skip(0.2);
      CHECK(g.get(kblend) == bBands && g.p->motionPoints() == pts, "memories and %d motion points come back with the project", pts); }
    {   // the player's own file: saved by path, found again, told when missing
        putWav("build/tmp/My Break 90bpm.wav", 2, 16, 44100, LOOP, LOOP);
        Host h; h.skip(0.1);
        std::vector<uint8_t> st = h.p->internalSaveState();
        const std::string full = "build/tmp/My Break 90bpm.wav";
        // hand-made extra state: the path into slot 1
        std::vector<uint8_t> x; h.p->saveExtraState(x); std::vector<uint8_t> y(x.begin(), x.end() - 36);     // without the eight empty paths and the layers' mark
        auto put = [&](const std::string& s) { for (int i = 0; i < 4; i++) y.push_back(uint8_t(s.size() >> (8 * i))); y.insert(y.end(), s.begin(), s.end()); };
        put(full); for (int i = 1; i < 8; i++) put("");
        h.set(sp(0, s_src), 0); h.p->loadExtraState(y.data(), y.size()); h.round(); h.skip(0.3);
        CHECK(text(h, ksname1).find("My Break") != std::string::npos, "a saved path loads the file: '%s', %s", text(h, ksname1).c_str(), text(h, ksinfo1).c_str());
        h.pad(0); CHECK(top(h.run(0.5)) > 0.01, "and it plays");
        std::remove("build/tmp/My Break 90bpm.wav");
        Host g; g.set(sp(0, s_src), 0); g.p->loadExtraState(y.data(), y.size()); g.round(); g.skip(0.3);
        CHECK(text(g, ksinfo1).find("Missing") != std::string::npos, "file gone: '%s'", text(g, ksinfo1).c_str());
        g.pad(0); CHECK(top(g.run(0.5)) < 0.9, "and no crash");
        for (size_t cut = 0; cut < y.size(); cut += 97) { Host k; k.p->loadExtraState(y.data(), cut); k.round(); }
        CHECK(true, "cut-off saved data is taken without a crash");
    }
    {   // Keep: the player's own slots survive a program pick
        Host h; h.set(sp(0, s_src), 0); h.set(sp(0, s_level), 55); h.p->beforePick(); h.p->setProgram(3); h.p->afterPick();
        CHECK(h.get(sp(0, s_src)) == 0 && h.get(sp(0, s_level)) == 55 && h.get(sp(1, s_level)) == 80, "Keep My Files: slot 1 stays yours after a preset pick");
    }
}

// ---- layers: a second slot on a corner -------------------------------------------------------------------------------
static void layers() {
    const char* names[6] = {"Fade", "Morph", "Vocode", "Grains", "Slices", "Bands"};
    std::shared_ptr<const Sample> s[8];
    const double hz[8] = {220, 330, 440, 550, 1500, 1900, 2300, 2900};
    for (int i = 0; i < 8; i++) s[i] = smp(sineBuf(hz[i], LOOP));
    auto tone = [](const Buf& a, double f, size_t from) { double re = 0, im = 0; for (size_t i = from; i < a.size(); i++) { const double w = 2 * 3.14159265358979 * f * double(i) / 44100; re += a[i] * std::cos(w); im += a[i] * std::sin(w); } return 2 * std::sqrt(re * re + im * im) / double(a.size() - from); };
    // grains start at random places, so their tones have no steady phase: measured in short pieces
    auto loose = [&](const Buf& a, double f) { double e = 0; int n = 0; for (size_t at = 44100; at + 2205 <= a.size(); at += 2205, n++) { const double v = tone(Buf(a.begin() + long(at), a.begin() + long(at + 2205)), f, 0); e += v * v; } return std::sqrt(e / n); };
    for (int m = 0; m < 6; m++) {
        const auto amount = [&](const Buf& a, double f) { return m == bGrains ? loose(a, f) : tone(a, f, 44100); };
        double least = 1, stray = 0;
        for (int j = 0; j < 4; j++) {
            Host h; h.plain(m); h.set(kpmove, 0); h.samples(s, 8);
            for (int k = 0; k < 4; k++) h.set(klayera + k, float(5 + k));
            // Vocode is only one sound dry on the left (A, C) and the tone sound dry on the right: the same places as the corners
            h.set(kbx, j & 1 ? 100.0f : 0.0f); h.set(kby, j < 2 ? 100.0f : 0.0f); h.skip(0.2); h.pad(j);
            const Buf a = h.run(4.0);
            least = std::min({least, amount(a, hz[j]), amount(a, hz[4 + j])});
            for (int k = 0; k < 4; k++) if (k != j) stray = std::max(stray, amount(a, hz[4 + k]));
        }
        CHECK(least > 0.03 && stray < least * (m == bGrains ? 0.2 : 0.05), "%s: each corner plays its sound and its layer (weakest %.3f), no other layer (%.4f)", names[m], least, stray);
    }
    {   // all eight at once, in the middle
        Host h; h.plain(bFade); h.set(kpmove, 0); h.samples(s, 8); for (int k = 0; k < 4; k++) h.set(klayera + k, float(5 + k));
        h.set(kbx, 50); h.set(kby, 50); h.skip(0.2); h.pad(0); const Buf a = h.run(4.0); int heard = 0; for (double f : hz) heard += tone(a, f, 44100) > 0.03;
        CHECK(heard == 8, "Fade in the middle: %d of 8 slots sound together", heard);
    }
    {   // the layer is exactly in time with its corner
        std::shared_ptr<const Sample> n[8]; const Buf nb = noiseBuf(5, LOOP), z(size_t(LOOP), 0.0f); for (int i = 0; i < 8; i++) n[i] = smp(i == 4 ? nb : z);
        std::shared_ptr<const Sample> q[8]; for (int i = 0; i < 8; i++) q[i] = smp(i == 0 ? nb : z);
        double worst = 0;
        for (int m : {int(bFade), int(bMorph), int(bBands)}) {
            Buf out[2];
            for (int way = 0; way < 2; way++) { Host h; h.plain(m); h.set(kpmove, 0); h.samples(way ? n : q, 8); h.set(klayera, 5); h.set(kbx, 0); h.set(kby, 100); h.skip(0.2); h.pad(0); out[way] = h.run(3.0); }
            for (size_t i = 0; i < out[0].size(); i++) worst = std::max(worst, double(std::fabs(out[0][i] - out[1][i])));
        }
        CHECK(worst < 1e-4, "a sound as a layer is the same as on the corner itself (largest difference %.6f)", worst);
    }
    {   // the corner's own slot as its layer changes nothing
        Buf out[2]; for (int way = 0; way < 2; way++) { Host h; h.plain(bFade); h.samples(s, 8); h.set(klayera, float(way)); h.pad(0); out[way] = h.run(1.0); }
        double d = 0; for (size_t i = 0; i < out[0].size(); i++) d = std::max(d, double(std::fabs(out[0][i] - out[1][i])));
        CHECK(d == 0, "a corner's own slot as its layer does not double it");
    }
    {   // no clicks while layers are turned
        const Buf t = sineBuf(210, LOOP); std::shared_ptr<const Sample> u[8]; for (auto& v : u) v = smp(t);
        for (int m : {int(bFade), int(bMorph), int(bGrains), int(bBands)}) {
            Host h; h.plain(m); h.samples(u, 8); h.set(kpmove, 0); h.set(kbx, 0); h.set(kby, 100); Buf L, R; h.pad(0); h.run(L, R, 22050);
            for (int v : {5, 6, 0, 7, 8, 5, 0}) { h.set(klayera, float(v)); h.run(L, R, 9001); }
            h.set(klayera, 5); h.run(L, R, 9001); h.p->testSample(4, smp(sineBuf(330, LOOP))); h.run(L, R, 22050); h.p->testSample(4, nullptr); h.run(L, R, 22050);
            CHECK(sharp(L, 0, L.size()) < 0.03, "%s: layers turned and reloaded while playing: sharpest corner %.4f", names[m], sharp(L, 0, L.size()));
        }
    }
    {   // the texts
        Host h; h.set(klayera, 5); h.round(); CHECK(text(h, klnamea).size() > 2 && text(h, kcnamea).find("+5") != std::string::npos, "the page says '%s' and '%s'", text(h, kcnamea).c_str(), text(h, klnamea).c_str());
        h.set(klayera, 0); h.round(); CHECK(text(h, klnamea).empty() && text(h, kcnamea).find('+') == std::string::npos, "and '%s' without a layer", text(h, kcnamea).c_str());
    }
    {   // presets: a layer of my own file stays, one of the preset's sounds goes
        Host h; h.set(sp(4, s_src), 0); h.set(klayera, 5); h.set(klayerb, 6); pick(h, 3);
        CHECK(h.get(klayera) == 5 && h.get(klayerb) == 0, "a preset pick keeps the layer of my own file and drops the other");
        h.set(klayerb, 6); h.set(kkeep, 2); pick(h, 4); CHECK(h.get(klayerb) == 6, "Keep All Slots keeps every layer");
        h.set(kkeep, 0); pick(h, 5); CHECK(h.get(klayera) == 0 && h.get(klayerb) == 0, "Keep Off keeps none");
    }
    {   // projects
        Host h; h.set(klayera, 5); h.set(klayerd, 8); const std::vector<uint8_t> st = h.p->internalSaveState();
        Host g; g.p->internalLoadState(st.data(), st.size()); CHECK(g.get(klayera) == 5 && g.get(klayerd) == 8 && g.get(klayerb) == 0, "layers come back with the project");
        // the same project as 0.1 wrote it: without the eight new parameters and without the mark at the end
        std::vector<uint8_t> old(st.begin(), st.begin() + 8); for (int i = 0; i < 4; i++) old.push_back(uint8_t(uint32_t(klayera) >> (8 * i)));
        size_t at = 12; for (int k = 0; k < Count; k++) { const size_t len = 1 + st[at] + 8; if (k < klayera) old.insert(old.end(), st.begin() + long(at), st.begin() + long(at + len)); at += len; }
        const uint32_t extra = uint32_t(st.size() - at - 4 - 4); for (int i = 0; i < 4; i++) old.push_back(uint8_t(extra >> (8 * i))); old.insert(old.end(), st.begin() + long(at + 4), st.end() - 4);
        g.set(kblend, bBands); CHECK(g.p->internalLoadState(old.data(), old.size()) && g.get(klayera) == 0 && g.get(klayerd) == 0 && g.get(kblend) == h.get(kblend), "a project from 0.1 opens as it was, without layers");
    }
    for (int m = 0; m < 6; m++) {
        Buf ref; double worst = 0;
        for (int block : {128, 1, 61, 512, 0}) {
            Host h; h.set(kblend, float(m)); h.set(kbx, 35); h.set(kby, 60); for (int k = 0; k < 4; k++) h.set(klayera + k, float(5 + k)); h.skip(0.0); h.pad(0); Buf L, R; h.run(L, R, 2 * 44100, block);
            if (ref.empty()) ref = L; else for (size_t i = 0; i < L.size(); i++) worst = std::max(worst, double(std::fabs(L[i] - ref[i])));
        }
        CHECK(worst < 0.01, "%s with four layers: every block size gives the same sound (%.5f)", names[m], worst);
    }
}

// ---- block sizes ----------------------------------------------------------------------------------------------------
static void blocks() {
    const char* names[6] = {"Fade", "Morph", "Vocode", "Grains", "Slices", "Bands"};
    for (int m = 0; m < 6; m++) {
        Buf ref;
        double worst = 0;
        for (int block : {128, 1, 61, 512, 0}) {
            Host h; h.set(kblend, float(m)); h.set(kbx, 35); h.set(kby, 60); h.set(kage, 20); h.set(kfxa, m & 1 ? float(fGrainShift) : float(fDJFilter)); h.set(kfxb, float(fStutter)); h.set(kwhenb, 1); h.set(kwhena, 1); h.set(ktail, 0);
            h.skip(0.0); h.pad(0); Buf L, R; h.run(L, R, 3 * 44100, block);
            if (ref.empty()) ref = L; else for (size_t i = 0; i < L.size(); i++) worst = std::max(worst, double(std::fabs(L[i] - ref[i])));
        }
        CHECK(worst < 0.01, "%s: blocks of 1, 61, 128, 512 and mixed give the same sound (largest difference %.5f)", names[m], worst);
    }
}

// ---- programs ----------------------------------------------------------------------------------------------------------
static int programs_n() { return int(sizeof factoryBank / sizeof factoryBank[0]); }
static void pick(Host& h, int k) { h.p->beforePick(); h.p->setProgram(k); h.p->afterPick(); h.p->testAwake(); h.round(); h.skip(0.1); }
// the level test: pad 1 (or four keys) for eight bars' worth with a finger going round in the middle
static double level(int k, double* peak) {
    Host h; pick(h, k);
    const bool keys = h.get(kplay) > 0.5f;
    if (keys) h.note(60); else h.pad(0);
    Buf L, R;
    h.run(L, R, 12 * 44100, 128, [&](size_t at) { const float t = float(at) / 44100.0f; if (t > 2 && t < 10) h.touch(0.5f + 0.35f * std::sin(t * 1.7f), 0.5f + 0.35f * std::cos(t * 2.3f)); else h.lift(); });
    double e = 0; for (size_t i = 22050; i < L.size(); i++) e += 0.5 * (double(L[i]) * L[i] + double(R[i]) * R[i]);
    if (peak) {
        double p = std::max(top(L), top(R));
        Host g; pick(g, k);
        if (keys) { g.note(48, 127); g.note(55, 127); g.note(60, 127); g.note(67, 127); } else for (int q : {0, 4, 5, 7}) g.note(36 + q, 127);
        Buf A, B; g.run(A, B, 4 * 44100);
        *peak = std::max({p, top(A), top(B)});
    }
    return db(std::sqrt(e / double(L.size() - 22050)));
}
static void levels() { for (int k = 0; k < programs_n(); k++) std::printf("LEVEL\t%s\t%.2f\n", factoryBank[k].name, level(k, nullptr)); }
// every preset brings its own sounds, and pads 1-4 play the four corners you hear (a player's report, 0.1.0)
static void sounds() {
    std::set<std::set<int>> seen; std::set<int> first; int twins = 0, astray = 0;
    for (int k = 0; k < programs_n(); k++) {
        Host h; pick(h, (k + 1) % programs_n()); pick(h, k);          // coming from another preset
        std::set<int> four, eight;
        for (int j = 0; j < 4; j++) { const int slot = int(h.get(kcorna + j)); if (slot != j) astray++; four.insert(int(h.get(sp(slot, s_src)))); }
        for (int s = 0; s < 8; s++) eight.insert(int(h.get(sp(s, s_src))));
        if (four.size() != 4 || eight.size() != 8 || !seen.insert(four).second) twins++;
        first.insert(int(h.get(sp(0, s_src))));
    }
    CHECK(twins == 0, "%d of %d presets repeat another preset's four sounds", twins, programs_n());
    CHECK(astray == 0, "%d corners are not on pads 1-4", astray);
    CHECK(first.size() >= 8, "pad 1 has %d different sounds over the presets", int(first.size()));
}
static void programs() {
    double lo = 99, hi = -99, high = 0;
    for (int k = 0; k < programs_n(); k++) {
        double peak = 0;
        const double v = level(k, &peak);
        lo = std::min(lo, v); hi = std::max(hi, v); high = std::max(high, peak);
        Host h; pick(h, k); h.touch(0.6f, 0.6f); const Buf a = h.run(2.0);
        Host g; pick(g, k); if (g.get(kplay) > 0.5f) g.note(60); else g.pad(0); const Buf b = g.run(2.0);
        CHECK(peak <= 0.9 && top(a) > 0.01 && top(b) > 0.01, "%2d %-20s %.1f dB, peak %.2f, finger alone %.2f, pad alone %.2f", k, factoryBank[k].name, v, peak, top(a), top(b));
    }
    CHECK(hi - lo <= 5.0, "programs within %.1f dB of each other (%.1f .. %.1f), highest peak %.2f", hi - lo, lo, hi, high);
}

// ---- cpu ---------------------------------------------------------------------------------------------------------------
static void cpu() {
    double worst = 0; int wk = 0;
    for (int k = 0; k < programs_n(); k++) {
        double pc = 1e9;
        for (int again = 0; again < 5; again++) {        // the best of five: other programs run on this PC too
            Host h; pick(h, k); h.bpm = 120;
            if (h.get(kplay) > 0.5f) for (int q = 0; q < 6; q++) h.note(48 + q * 5); else for (int q = 0; q < 8; q++) h.pad(q);
            h.touch(0.55f, 0.6f); h.spent = 0; h.timed = true; h.skip(4); pc = std::min(pc, h.spent / 4 * 100);
        }
        if (pc > worst) { worst = pc; wk = k; }
    }
    std::printf("INFO worst program with every voice going: %s %.2f %% of one PC core\n", factoryBank[wk].name, worst);
    std::vector<std::pair<double, int>> all;
    for (int k = 1; k < FxCount; k++) { double pc = 1e9; for (int again = 0; again < 3; again++) { Host h; h.set(kfxa, float(k)); h.set(kpplays, 1); h.pad(0); h.skip(0.5); h.spent = 0; h.timed = true; h.touch(0.5f, 0.5f); h.skip(3); pc = std::min(pc, h.spent / 3 * 100); } all.push_back({pc, k}); }
    std::sort(all.rbegin(), all.rend());
    for (int k = 0; k < 4; k++) std::printf("INFO %-12s %.2f %%\n", descriptor(kfxa).choices[size_t(all[size_t(k)].second)].c_str(), all[size_t(k)].first);
    double most = 0;
    const char* names[6] = {"Fade", "Morph", "Vocode", "Grains", "Slices", "Bands"};
    for (int m = 0; m < 6; m++) for (int keys = 0; keys < 2; keys++) {
        double pc = 1e9;
        for (int again = 0; again < 5; again++) {
            Host h; h.bpm = 120; h.set(kblend, float(m)); h.set(kplay, float(keys)); h.set(kfxa, float(all[0].second)); h.set(kfxb, float(all[1].second)); h.set(kage, 80); h.set(ktail, 60); h.set(kbx, 45); h.set(kby, 55);
            if (keys) for (int q = 0; q < 6; q++) h.note(48 + q * 5); else { for (int i = 4; i < 8; i++) h.set(sp(i, s_mode), 1); h.pad(0); for (int q = 4; q < 8; q++) h.pad(q); for (int q = 8; q < 10; q++) h.pad(q); }
            h.skip(0.3); h.touch(0.5f, 0.5f); h.spent = 0; h.timed = true; h.skip(4); pc = std::min(pc, h.spent / 4 * 100);
        }
        most = std::max(most, pc);
        std::printf("INFO %-7s %s + two heaviest effects + Age + Tail: %.2f %%\n", names[m], keys ? "six keys   " : "four voices", pc);
    }
    for (int m = 0; m < 6; m++) {                        // four layers on top, everything stretched
        double pc = 1e9;
        for (int again = 0; again < 5; again++) {
            Host h; h.bpm = 120; h.set(kblend, float(m)); h.set(kfxa, float(all[0].second)); h.set(kfxb, float(all[1].second)); h.set(kage, 80); h.set(ktail, 60); h.set(kbx, 45); h.set(kby, 55);
            for (int k = 0; k < 4; k++) h.set(klayera + k, float(5 + k));
            h.pad(0); for (int q = 4; q < 8; q++) h.pad(q);
            h.skip(0.3); h.touch(0.5f, 0.5f); h.spent = 0; h.timed = true; h.skip(4); pc = std::min(pc, h.spent / 4 * 100);
        }
        most = std::max(most, pc);
        std::printf("INFO %-7s four layers + four voices + two heaviest effects + Age + Tail: %.2f %%\n", names[m], pc);
    }
    CHECK(worst <= 3.0 && most <= 3.0, "CPU: worst program %.2f %%, worst setting %.2f %% of one PC core", worst, most);
}

// ---- fuzz --------------------------------------------------------------------------------------------------------------
static void fuzz(int from, int to) {
    double worst = 0;
    for (int s = from; s < to; s++) {
        Host h(s % 3 == 0 ? 96000 : s % 3 == 1 ? 48000 : 44100);
        uint32_t q = uint32_t(s) * 7919u + 3; h.s = q; h.bpm = 30 + rnd(q) % 250; h.play = rnd(q) & 4096;
        Buf L, R;
        for (int step = 0; step < 24; step++) {
            for (int k = 0; k < 8; k++) { const int i = int((rnd(q) >> 8) % Count); h.p->setNormalised(i, float(rnd(q) >> 8) / 16777216.0f); }
            h.set(kvolume, 6);
            if (rnd(q) & 65536) h.touch(float(rnd(q) >> 8) / 16777216.0f, float(rnd(q) >> 8) / 16777216.0f); else h.lift();
            for (int k = 0; k < 3; k++) if (rnd(q) & 256) h.note(int((rnd(q) >> 7) % 90) + 20, int((rnd(q) >> 9) % 127) + 1); else h.off(int((rnd(q) >> 7) % 90) + 20);
            if (!((rnd(q) >> 9) % 11)) h.p->reset();
            if (!((rnd(q) >> 9) % 13)) h.pos = double(rnd(q) % 4000) * 0.25;
            h.round();
            h.run(L, R, 1500 + rnd(q) % 3000, 0);
        }
        worst = std::max({worst, top(L), top(R)});
    }
    CHECK(worst <= 0.8901, "fuzz %d..%d: loudest sample %.3f, nothing broken", from, to, worst);
}

// ---- demos -----------------------------------------------------------------------------------------------------------
static void demos() {
    struct D { const char* file; int program; std::function<void(Host&, float)> play; };
    auto circle = [](Host& h, float t) { h.touch(0.5f + 0.45f * std::sin(t * 0.7f), 0.5f + 0.45f * std::cos(t * 0.45f)); };
    const D list[] = {
        {"1_morph_round_the_pad", 0, circle},
        {"2_scratching", 7, [](Host& h, float t) { if (t > 2.6f) h.touch(0.5f + 0.22f * std::sin(t * 8.0f) * (std::sin(t * 1.3f) > -0.5f ? 1 : 0.2f), 0.7f); else h.lift(); }},
        {"3_grains_drifting", 4, circle},
        {"4_stutter_and_slices", 8, [](Host& h, float t) { if (std::fmod(t, 2.67f) > 1.33f) h.touch(0.2f + 0.6f * std::fmod(t * 0.13f, 1.0f), 0.35f); else h.lift(); }},
        {"5_robot_drummer", 3, circle},
    };
    for (const D& d : list) {
        Host h; pick(h, d.program); h.pos = 0; h.pad(0);
        Buf L, R;
        h.run(L, R, 16 * 44100, 128, [&](size_t at) { d.play(h, float(at) / 44100.0f); });
        writeWav(std::string("build/demos/") + d.file + ".wav", L, R, 44100);
        CHECK(top(L) > 0.1 && top(L) <= 0.9, "%s: peak %.2f, %.1f dB rms, centroid %.0f Hz", d.file, std::max(top(L), top(R)), db(rms(L, 0, L.size())), centroid(L, 0, 44100));
    }
}

int main(int n, char** v) {
    const std::string w = n > 1 ? v[1] : "";
    const int a = n > 2 ? std::atoi(v[2]) : 0, b = n > 3 ? std::atoi(v[3]) : 20;
    if (w == "idle") idle(); else if (w == "blend") blend(); else if (w == "time") timeTests(); else if (w == "scratch") scratch(); else if (w == "clicks") clicks(); else if (w == "load") loading();
    else if (w == "play") playing(); else if (w == "files") files(); else if (w == "state") state(); else if (w == "blocks") blocks(); else if (w == "programs") programs(); else if (w == "sounds") sounds(); else if (w == "levels") levels(); else if (w == "cpu") cpu(); else if (w == "layers") layers();
    else if (w == "fuzz") fuzz(a, b); else if (w == "demos") demos(); else return 2;
    return fails != 0;
}

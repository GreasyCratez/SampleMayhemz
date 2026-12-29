// Sample Mayhemz: one loaded sound and what is measured from it once (on the worker thread, never in process()).
//
// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace sx {
constexpr float kMaxSeconds = 30.0f;
constexpr int kCols = 48;

struct Audio {
    std::vector<float> L, R;           // R empty: mono
    float rate = 44100;
    std::string path, name;
    double fileSeconds = 0;
};

struct Sample {
    std::vector<float> L, R, mono;     // mono: quarter-rate-free copy used by the splice search
    int frames = 0;
    float rate = 44100;
    int beats = 4;                     // what "Auto" means
    float gain = 1;                    // evens out the loudness of different files
    float cue[8] = {};                 // start of each of eight hits, 0..1
    uint8_t wave[kCols] = {};          // 0..15
    std::string name, path;
    double fileSeconds = 0;
};

// "Loop 90bpm" says its own tempo
inline double tempoInName(const std::string& s) {
    std::string low = s;
    for (auto& c : low) if (c >= 'A' && c <= 'Z') c = char(c + 32);
    const size_t k = low.find("bpm");
    if (k == std::string::npos) return 0;
    size_t e = k;
    while (e > 0 && (low[e - 1] == ' ' || low[e - 1] == '_')) --e;
    size_t b = e;
    while (b > 0 && ((low[b - 1] >= '0' && low[b - 1] <= '9') || low[b - 1] == '.')) --b;
    if (b == e) return 0;
    const double v = std::atof(low.substr(b, e - b).c_str());
    return v >= 40 && v <= 240 ? v : 0;
}

// how many beats a file of this length most likely is: the file's own tempo, else a power of two giving 75..150 bpm
inline int beatsFor(double seconds, const std::string& name) {
    const double told = tempoInName(name);
    if (told > 0) return std::max(1, std::min(64, int(std::floor(seconds * told / 60.0 + 0.5))));
    int best = 1;
    double err = 1e9;
    for (int b = 1; b <= 64; b *= 2) {
        const double bpm = b * 60.0 / std::max(0.05, seconds), e = std::fabs(std::log2(bpm / 105.0));
        if (e < err) { err = e; best = b; }
    }
    return best;
}

inline void analyse(Sample& s) {
    const int n = s.frames;
    s.mono.resize(size_t(n));
    double power = 0, peak = 1e-9;
    for (int i = 0; i < n; ++i) {
        const float r = s.R.empty() ? s.L[size_t(i)] : s.R[size_t(i)], m = 0.5f * (s.L[size_t(i)] + r);
        s.mono[size_t(i)] = m;
        power += double(m) * m;
        peak = std::max(peak, double(std::max(std::fabs(s.L[size_t(i)]), std::fabs(r))));
    }
    const double rms = std::sqrt(power / std::max(1, n));
    // aim every file at the same RMS, but never push a peak over 0.9
    s.gain = float(std::min({0.16 / std::max(1e-5, rms), 0.9 / peak, 8.0}));
    s.beats = beatsFor(n / double(s.rate), s.name);
    float top = 1e-6f, col[kCols];
    for (int c = 0; c < kCols; ++c) {
        float v = 0;
        for (int i = int(int64_t(c) * n / kCols); i < int(int64_t(c + 1) * n / kCols); ++i) v = std::max(v, std::fabs(s.mono[size_t(i)]));
        col[c] = v;
        top = std::max(top, v);
    }
    for (int c = 0; c < kCols; ++c) s.wave[c] = uint8_t(std::sqrt(col[c] / top) * 15.0f + 0.5f);
    // hits: the eight strongest rises of a short-window energy, at least a 20th of a second apart
    const int hop = std::max(32, int(s.rate / 200)), cnt = n / hop;
    std::vector<std::pair<float, int>> rise;
    float prev = 0;
    for (int k = 0; k < cnt; ++k) {
        float e = 0;
        for (int i = k * hop; i < (k + 1) * hop; ++i) e += s.mono[size_t(i)] * s.mono[size_t(i)];
        e = std::sqrt(e / hop);
        if (e - prev > 0.01f) rise.push_back({e - prev, k * hop});
        prev = e;
    }
    std::sort(rise.begin(), rise.end(), [](const std::pair<float, int>& a, const std::pair<float, int>& b) { return a.first > b.first || (a.first == b.first && a.second < b.second); });
    std::vector<int> at{0};
    for (auto& r : rise) {
        if (at.size() >= 8) break;
        bool close = false;
        for (int a : at) close = close || std::abs(a - r.second) < int(s.rate / 16);
        if (!close) at.push_back(r.second);
    }
    for (int k = int(at.size()); k < 8; ++k) at.push_back(int(int64_t(k) * n / 8));
    std::sort(at.begin(), at.end());
    for (int k = 0; k < 8; ++k) s.cue[k] = float(at[size_t(k)]) / float(std::max(1, n));
}

inline Sample* makeSample(Audio&& a) {
    Sample* s = new Sample();
    s->L = std::move(a.L);
    s->R = std::move(a.R);
    s->frames = int(s->L.size());
    s->rate = a.rate;
    s->name = a.name;
    s->path = a.path;
    s->fileSeconds = a.fileSeconds;
    analyse(*s);
    return s;
}
}  // namespace sx

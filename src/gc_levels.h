// The Volume (parameter 0, in its own units) of every program, measured on the finished plugin so that this
// plugin matches the other GreasyCratez instruments. Applied last: it replaces the Volume the bank gives, so after a
// sound change measure again and write this file again; the bank's own level step no longer decides the Volume.
// Saved projects keep their own Volume. Programs that are not listed keep the bank's. MIT, (c) 2026 GreasyCratez.
#pragma once
#include <cstring>
#include <vector>

namespace gclev
{
struct Level { const char* name; float volume; };
static const Level kLevels[] = {
    {"Sample Mayhemz", -7.4f},
    {"Four Way Fade", -7.4f},
    {"Melt Into Voice", -7.4f},
    {"Robot Drummer", -7.4f},
    {"Crumbled Groove", -7.4f},
    {"Slice Traders", -7.4f},
    {"Band Council", -7.4f},
    {"Hand On The Platter", -7.4f},
    {"Pull The Plug", -7.4f},
    {"Stutter Steps", -7.4f},
    {"Worn Out Disc", -8.0f},
    {"Left In The Car", -7.4f},
    {"Scratched Disc", -7.4f},
    {"Held Breath", -7.4f},
    {"Slow Dream", -7.4f},
    {"Half Light", -7.4f},
    {"Talking Backwards", -7.4f},
    {"Toy Radio", -7.4f},
    {"Spin It Back", -7.3f},
    {"Chop Shop", -8.1f},
    {"Echo Drop", -8.7f},
    {"Ring Of Grains", -7.4f},
    {"Play The Blend", -7.4f},
    {"Mayhem Machine", -11.7f},
};

inline std::vector<float> level(const char* name, std::vector<float> v)
{
    for (const Level& l : kLevels)
        if (!v.empty() && std::strcmp(l.name, name) == 0) { v[0] = l.volume; break; }
    return v;
}
}

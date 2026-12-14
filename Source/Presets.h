// unexrock (@prodbyunexx) - factory presets (values tuned from the reference tracks)
#pragma once
#include "Nuclear808.h"
#include <array>

namespace unex
{
struct Preset
{
    const char* name;
    Params p;   // nuclear, tune, decay, glide, punch, punchTime, tone, sub, levelDb
};

inline const std::array<Preset, 10>& getPresets()
{
    static const std::array<Preset, 10> presets {{
        { "Clean Sub",         { 0.04f, 0, 1.9f,   0, 2,  30,  1200, 0.00f,  0 } },
        { "Deep 30Hz",         { 0.10f, 0, 2.2f,  40, 3,  40,   800, 0.25f,  0 } },
        { "Warm Trap",         { 0.28f, 0, 1.6f,   0, 4,  35,  3500, 0.20f, -1 } },
        { "Dark Glide",        { 0.40f, 0, 1.5f, 140, 5,  45,  4500, 0.25f, -1 } },
        { "Hard Knock",        { 0.55f, 0, 1.0f,   0, 9,  22,  6000, 0.30f, -2 } },
        { "Distorted Rage",    { 0.72f, 0, 2.1f,   0, 6,  30,  8000, 0.35f, -1 } },
        { "Screamer",          { 0.84f, 0, 1.6f,  90, 10, 28, 10000, 0.35f, -2 } },
        { "Radioactive",       { 0.92f, 0, 1.3f,   0, 13, 20, 12000, 0.40f, -2 } },
        { "Zombie Growl",      { 0.97f, 0, 1.9f, 220, 6,  60,  5500, 0.45f, -2 } },
        { "Nuclear Meltdown",  { 1.00f, 0, 2.4f,  60, 15, 25, 14000, 0.50f, -3 } },
    }};
    return presets;
}
} // namespace unex

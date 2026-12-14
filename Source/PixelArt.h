#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>
#include <cstdint>

// 128x128 pixel-art character: anime girl -> zombie, driven by a 0..1 "zombie" amount.
// Uses PNG frames from Assets/ (girl_N.png / zombie_N.png) if present, otherwise built-in placeholders.
class PixelArt
{
public:
    static constexpr int N = 128;
    using Frame = std::vector<uint32_t>; // ARGB

    PixelArt();
    void render (juce::Image& dst, float zombieAmount, float timeSec, juce::Random& rng);
    bool usingCustomSprites() const { return custom; }

private:
    void buildProcedural();
    bool loadCustom();
    static Frame drawCharacter (bool zombie, int sway, bool blink);

    std::vector<Frame> girl, zombie;
    std::vector<uint32_t> buf;
    bool custom = false;
};

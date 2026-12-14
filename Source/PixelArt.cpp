#include "PixelArt.h"
#include <BinaryData.h>
#include <algorithm>
#include <cmath>

namespace
{
constexpr int N = PixelArt::N;
constexpr uint32_t rgb (int r, int g, int b) { return 0xFF000000u | ((uint32_t) r << 16) | ((uint32_t) g << 8) | (uint32_t) b; }
constexpr uint32_t kGlow = rgb (182, 255, 0);   // zombie eye colour (pulses)

struct Pal
{
    uint32_t hair, hairDark, hairLight, skin, skinShade, uniform, collar, ribbon, outline;
};
constexpr Pal girlPal  { rgb (232, 111, 168), rgb (184, 74, 130), rgb (255, 156, 200), rgb (255, 217, 196), rgb (240, 184, 160),
                         rgb (43, 58, 140),   rgb (244, 244, 255), rgb (232, 40, 60),  rgb (42, 16, 48) };
constexpr Pal zombiePal{ rgb (107, 95, 122),  rgb (69, 60, 82),    rgb (139, 127, 156), rgb (155, 191, 134), rgb (115, 151, 106),
                         rgb (58, 63, 74),    rgb (138, 143, 122), rgb (90, 26, 34),    rgb (16, 10, 20) };

struct Canvas
{
    std::vector<uint32_t> px = std::vector<uint32_t> ((size_t) N * N, 0u);

    uint32_t get (int x, int y) const { return (x < 0 || y < 0 || x >= N || y >= N) ? 0u : px[(size_t) (y * N + x)]; }
    void set (int x, int y, uint32_t c) { if (x >= 0 && y >= 0 && x < N && y < N) px[(size_t) (y * N + x)] = c; }

    void rect (int x0, int y0, int x1, int y1, uint32_t c)
    {
        for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) set (x, y, c);
    }
    static bool inEllipse (int x, int y, float cx, float cy, float rx, float ry)
    {
        const float dx = ((float) x - cx) / rx, dy = ((float) y - cy) / ry;
        return dx * dx + dy * dy <= 1.0f;
    }
    void ellipse (float cx, float cy, float rx, float ry, uint32_t c)
    {
        for (int y = (int) std::floor (cy - ry); y <= (int) std::ceil (cy + ry); ++y)
            for (int x = (int) std::floor (cx - rx); x <= (int) std::ceil (cx + rx); ++x)
                if (inEllipse (x, y, cx, cy, rx, ry)) set (x, y, c);
    }
    void outline (uint32_t col)
    {
        const auto src = px;
        auto opaque = [&] (int x, int y) { return x >= 0 && y >= 0 && x < N && y < N && (src[(size_t) (y * N + x)] >> 24) != 0; };
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x)
                if (! opaque (x, y) && (opaque (x - 1, y) || opaque (x + 1, y) || opaque (x, y - 1) || opaque (x, y + 1)))
                    px[(size_t) (y * N + x)] = col;
    }
};

void drawEye (Canvas& c, const Pal& P, bool zb, bool blink, int cx, int cy, bool big)
{
    if (! zb)
    {
        if (blink)
        {
            c.rect (cx - 6, cy + 1, cx + 6, cy + 2, P.outline);
        }
        else
        {
            c.ellipse ((float) cx, (float) cy, 6.0f, 7.5f, rgb (255, 255, 255));
            c.ellipse ((float) cx, (float) cy + 1, 4.6f, 6.2f, rgb (63, 169, 255));
            for (int y = cy + 2; y <= cy + 7; ++y)
                for (int x = cx - 5; x <= cx + 5; ++x)
                    if (c.get (x, y) == rgb (63, 169, 255)) c.set (x, y, rgb (27, 95, 208));
            c.ellipse ((float) cx, (float) cy + 1, 2.0f, 3.2f, rgb (20, 12, 40));
            c.rect (cx - 3, cy - 4, cx - 2, cy - 3, rgb (255, 255, 255));
            c.set (cx + 2, cy + 3, rgb (255, 255, 255));
        }
        c.rect (cx - 7, cy - 9, cx + 6, cy - 8, P.outline);   // upper lashes
        c.rect (cx + (cx < 64 ? -8 : 7), cy - 8, cx + (cx < 64 ? -8 : 7), cy - 6, P.outline);
    }
    else
    {
        const float rx = big ? 8.5f : 7.0f, ry = big ? 10.0f : 8.0f;
        c.ellipse ((float) cx, (float) cy + 1, rx, ry, rgb (20, 8, 28));
        if (! blink)
        {
            c.ellipse ((float) cx, (float) cy + 1, rx - 3.5f, ry - 4.0f, kGlow);
            c.rect (cx, cy - (int) (ry - 5), cx, cy + (int) (ry - 3), rgb (20, 8, 28));   // slit pupil
        }
        else
            c.rect (cx - 5, cy + 1, cx + 5, cy + 2, rgb (60, 90, 50));
        c.rect (cx - 7, cy - 11, cx + 6, cy - 10, P.hairDark);   // heavy brow
    }
}
} // namespace

PixelArt::Frame PixelArt::drawCharacter (bool zb, int sway, bool blink)
{
    const Pal& P = zb ? zombiePal : girlPal;
    Canvas c;
    const int swayTable[4] = { -1, 0, 1, 0 };
    const int s = swayTable[sway & 3];

    // --- back hair + side strands (sway grows toward the tips)
    c.ellipse (64, 50, 40, 42, P.hair);
    const int endL = zb ? 112 : 122, endR = zb ? 98 : 122;
    for (int y = 60; y <= 122; ++y)
    {
        const int off = s * (y - 60) / 15;
        if (y <= endL) c.rect (22 + off, y, 38 + off, y, ((y % 9) < 2 && zb) ? P.hairDark : P.hair);
        if (y <= endR) c.rect (90 + off, y, 106 + off, y, ((y % 7) < 2 && zb) ? P.hairDark : P.hair);
    }
    for (int y = 60; y <= 118; y += 6) { c.set (30 + s * (y - 60) / 15, y, P.hairDark); c.set (98 + s * (y - 60) / 15, y, P.hairDark); }

    // --- body
    c.ellipse (64, 136, 41, 32, P.uniform);
    c.rect (58, 86, 70, 104, P.skinShade);                      // neck
    for (int y = 98; y <= 118; ++y)                             // sailor collar
    {
        const float hw = 9.0f + (float) (y - 98) * 1.2f;
        for (int x = (int) (64 - hw); x <= (int) (64 + hw); ++x)
            if (c.get (x, y) != 0 && std::fabs ((float) x - 64.0f) > (float) (y - 98) * 0.55f) c.set (x, y, P.collar);
    }
    c.rect (56, 108, 62, 115, P.ribbon); c.rect (66, 108, 72, 115, P.ribbon); c.rect (62, 109, 66, 114, P.hairDark);

    // --- face
    c.ellipse (64, 66, 26, 29, P.skin);
    for (int y = 40; y < 96; ++y)
        for (int x = 36; x < 92; ++x)
            if (c.get (x, y) == P.skin && ((x - 64) * 6 + (y - 66) * 4) > 140) c.set (x, y, P.skinShade);

    // --- front hair (zig-zag bangs) + highlight
    for (int y = 20; y <= 62; ++y)
        for (int x = 31; x <= 97; ++x)
            if (Canvas::inEllipse (x, y, 64, 46, 33, 27))
            {
                const int edge = 46 + (((x / 6) % 2 == 0) ? 0 : 7) + (std::abs (x - 64) > 20 ? -5 : 0);
                if (y <= edge) c.set (x, y, (std::abs (x - 64) <= 1) ? P.hairDark : P.hair);
            }
    for (int y = 20; y <= 62; ++y)
        for (int x = 31; x <= 97; ++x)
            if (c.get (x, y) == P.hair && Canvas::inEllipse (x, y, 64, 44, 24, 16) && ! Canvas::inEllipse (x, y, 64, 47, 24, 16))
                c.set (x, y, P.hairLight);
    for (int i = 0; i < 11; ++i) c.set (64 + i / 3 + s, 21 - i, P.hair), c.set (65 + i / 3 + s, 21 - i, P.hair);   // ahoge

    // --- eyes, brows, nose, mouth
    drawEye (c, P, zb, blink, 51, 69, false);
    drawEye (c, P, zb, blink, 77, 69, true);
    if (! zb)
    {
        c.rect (45, 58, 56, 58, P.hairDark); c.rect (72, 58, 83, 58, P.hairDark);
        c.set (64, 77, P.skinShade);
        for (int i = -4; i <= 4; ++i) c.set (64 + i, 85 - (i * i) / 6, rgb (138, 43, 59));
        c.ellipse (44, 79, 5.0f, 2.5f, rgb (255, 143, 163)); c.ellipse (84, 79, 5.0f, 2.5f, rgb (255, 143, 163));
        // bow + star clip
        c.ellipse (31, 33, 7.0f, 5.0f, P.ribbon); c.ellipse (43, 33, 7.0f, 5.0f, P.ribbon); c.rect (35, 31, 39, 35, P.hairDark);
        c.rect (92, 38, 94, 38, rgb (255, 230, 90)); c.rect (93, 37, 93, 39, rgb (255, 230, 90));
    }
    else
    {
        c.set (63, 77, rgb (50, 70, 45)); c.set (66, 77, rgb (50, 70, 45));
        c.rect (48, 85, 80, 86, rgb (42, 10, 18));
        for (int x = 50; x <= 78; x += 4) { c.rect (x, 84, x + 1, 87, rgb (232, 228, 200)); }
        for (int x = 51; x <= 79; x += 5) c.rect (x, 82, x, 90, rgb (26, 26, 34));      // stitches
        c.ellipse (86, 74, 6.0f, 5.0f, rgb (122, 20, 36)); c.ellipse (86, 74, 3.0f, 2.5f, rgb (70, 8, 20));
        c.rect (78, 88, 79, 96, rgb (122, 20, 36)); c.rect (78, 97, 79, 98, rgb (122, 20, 36));   // blood drip
        for (int i = 0; i < 5; ++i) c.rect (66 + i * 3, 40 + (i % 2), 67 + i * 3, 45 + (i % 2), rgb (26, 26, 34));  // forehead stitches
        c.rect (66, 43, 80, 43, rgb (26, 26, 34));
        c.ellipse (31, 33, 7.0f, 5.0f, P.ribbon);                                      // torn bow (one side)
        for (int x = 24; x < 104; ++x) if ((x * 7) % 5 == 0) c.rect (x, 125, x, 127, 0u);   // ragged hem
    }

    c.outline (P.outline);
    return c.px;
}

void PixelArt::buildProcedural()
{
    for (int blink = 0; blink < 2; ++blink)
        for (int sway = 0; sway < 4; ++sway)
        {
            girl.push_back (drawCharacter (false, sway, blink != 0));
            zombie.push_back (drawCharacter (true, sway, blink != 0));
        }
}

bool PixelArt::loadCustom()
{
    auto loadSet = [] (const juce::String& prefix, std::vector<Frame>& out)
    {
        for (int i = 0; i < 32; ++i)
        {
            int size = 0;
            const juce::String name = prefix + juce::String (i) + "_png";
            const char* data = BinaryData::getNamedResource (name.toRawUTF8(), size);
            if (data == nullptr) break;
            auto img = juce::ImageFileFormat::loadFrom (data, (size_t) size);
            if (img.isNull()) break;
            if (img.getWidth() != N || img.getHeight() != N)
                img = img.rescaled (N, N, juce::Graphics::lowResamplingQuality);
            Frame f ((size_t) N * N);
            juce::Image::BitmapData bd (img, juce::Image::BitmapData::readOnly);
            for (int y = 0; y < N; ++y)
                for (int x = 0; x < N; ++x)
                    f[(size_t) (y * N + x)] = bd.getPixelColour (x, y).getARGB();
            out.push_back (std::move (f));
        }
        return ! out.empty();
    };

    std::vector<Frame> g, z;
    if (loadSet ("girl_", g) && loadSet ("zombie_", z) && g.size() == z.size())
    {
        girl = std::move (g); zombie = std::move (z);
        return true;
    }
    return false;
}

PixelArt::PixelArt() : buf ((size_t) N * N)
{
    custom = loadCustom();
    if (! custom) buildProcedural();
}

void PixelArt::render (juce::Image& dst, float z, float t, juce::Random& rng)
{
    static const int bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };

    const int count = (int) girl.size();
    int fi;
    if (custom) fi = (int) (t * 8.0f) % count;
    else
    {
        const int sway = (int) (t * 5.0f) % 4;
        const bool blink = std::fmod (t, 3.4f) < 0.16f;
        fi = sway + (blink ? 4 : 0);
    }
    const Frame& G = girl[(size_t) fi];
    const Frame& Z = zombie[(size_t) fi];
    const float pulse = 0.65f + 0.35f * std::sin (t * 9.0f);

    // dithered, centre-out morph: face turns first, edges last
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x)
        {
            const float b  = ((float) bayer[y & 3][x & 3] + 0.5f) / 16.0f;
            const float dx = (float) x - 64.0f, dy = (float) y - 60.0f;
            const float d  = std::min (1.0f, std::sqrt (dx * dx + dy * dy) / 95.0f);
            const float thr = (0.55f * b + 0.45f * d) * 0.995f;
            const size_t i = (size_t) (y * N + x);
            uint32_t c = (z > thr) ? Z[i] : G[i];
            if (c == kGlow)
            {
                const uint32_t r = (uint32_t) (((c >> 16) & 255) * pulse), g = (uint32_t) (((c >> 8) & 255) * pulse), bl = (uint32_t) ((c & 255) * pulse);
                c = 0xFF000000u | (r << 16) | (g << 8) | bl;
            }
            buf[i] = c;
        }

    // glitch bands (only when mostly zombie)
    const float gl = std::max (0.0f, (z - 0.6f) / 0.4f);
    if (rng.nextFloat() < gl * 0.55f)
    {
        const int bands = 1 + rng.nextInt (3);
        for (int k = 0; k < bands; ++k)
        {
            const int y0 = rng.nextInt (N - 12), h = 2 + rng.nextInt (10), sh = rng.nextInt (17) - 8;
            for (int y = y0; y < y0 + h; ++y)
            {
                std::vector<uint32_t> row (N);
                for (int x = 0; x < N; ++x) row[(size_t) x] = buf[(size_t) (y * N + ((x - sh + N) % N))];
                for (int x = 0; x < N; ++x)
                {
                    uint32_t c = row[(size_t) x];
                    if ((c >> 24) != 0 && rng.nextInt (4) == 0) c = (c & 0xFF00FFFFu) | 0x00FF0000u;   // red channel pop
                    buf[(size_t) (y * N + x)] = c;
                }
            }
        }
    }

    juce::Image::BitmapData bd (dst, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x)
            bd.setPixelColour (x, y, juce::Colour (buf[(size_t) (y * N + x)]));
}

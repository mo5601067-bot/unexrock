// Offline renderer: uses the exact same Voice / shaper / PostChain as the plugin.
// Usage: render_demo <outdir>
#include "../Source/Presets.h"
#include <cstdint>
#include <cstdio>
#include <string>

using namespace unex;

static void writeWav (const std::string& path, const std::vector<float>& x, int sr)
{
    FILE* f = fopen (path.c_str(), "wb");
    const uint32_t dataBytes = (uint32_t) x.size() * 2, riff = 36 + dataBytes, fmt = 16, rate = (uint32_t) sr, br = rate * 2;
    const uint16_t pcm = 1, ch = 1, align = 2, bits = 16;
    fwrite ("RIFF", 1, 4, f); fwrite (&riff, 4, 1, f); fwrite ("WAVEfmt ", 1, 8, f); fwrite (&fmt, 4, 1, f);
    fwrite (&pcm, 2, 1, f); fwrite (&ch, 2, 1, f); fwrite (&rate, 4, 1, f); fwrite (&br, 4, 1, f);
    fwrite (&align, 2, 1, f); fwrite (&bits, 2, 1, f); fwrite ("data", 1, 4, f); fwrite (&dataBytes, 4, 1, f);
    for (float v : x) { int16_t s = (int16_t) std::lround (std::max (-1.0f, std::min (1.0f, v)) * 32767.0f); fwrite (&s, 2, 1, f); }
    fclose (f);
}

int main (int argc, char** argv)
{
    const std::string outDir = argc > 1 ? argv[1] : ".";
    const int sr = 48000, os = 4;
    const double bpm = 102.0;
    const int beat = (int) (sr * 60.0 / bpm);

    // 808 pattern: {note, startBeat(x0.5), lengthBeats(x0.5)}, MIDI 24 = C1 (32.7 Hz)
    struct Ev { int note; int start; int len; };
    const Ev pattern[] = { {26,0,3}, {29,4,3}, {24,8,3}, {31,12,2}, {31,14,2}, {26,16,3}, {29,20,2}, {33,22,5}, {24,28,3}, {24,31,1} };
    const int totalHalfBeats = 32;

    // 4x decimation FIR (Blackman-windowed sinc, 127 taps)
    const int taps = 127; std::vector<float> h (taps);
    const double fcN = 0.45 / os; double sum = 0;
    for (int i = 0; i < taps; ++i)
    {
        const double m = i - (taps - 1) / 2.0;
        const double sinc = m == 0 ? 2 * fcN : std::sin (2 * M_PI * fcN * m) / (M_PI * m);
        const double w = 0.42 - 0.5 * std::cos (2 * M_PI * i / (taps - 1)) + 0.08 * std::cos (4 * M_PI * i / (taps - 1));
        h[(size_t) i] = (float) (sinc * w); sum += h[(size_t) i];
    }
    for (auto& v : h) v /= (float) sum;

    const auto& presets = getPresets();
    for (size_t pi = 0; pi < presets.size(); ++pi)
    {
        Params p = presets[pi].p;
        const int N = (totalHalfBeats * beat) / 2 + sr * 2;       // + 2 s tail
        std::vector<float> dry ((size_t) N * os), wet ((size_t) N * os);

        Voice v; v.setSampleRate (sr * os);
        size_t ev = 0, on = 0; int curNote = -1;
        for (int i = 0; i < N * os; ++i)
        {
            const int t = i / os;
            const int halfBeat = (int) ((long long) t * 2 / beat);
            if (ev < sizeof (pattern) / sizeof (Ev))
            {
                const long long startS = (long long) pattern[ev].start * beat / 2;
                if (t >= startS) { v.noteOn (pattern[ev].note, 1.0f, p); curNote = pattern[ev].note; on = ev; ++ev; }
            }
            if (curNote >= 0)
            {
                const long long endS = (long long) (pattern[on].start + pattern[on].len) * beat / 2;
                if (t >= endS) { v.noteOff (curNote); curNote = -1; }
            }
            (void) halfBeat;
            const float d = v.tick (p);
            dry[(size_t) i] = d;
            wet[(size_t) i] = nuclearShaper (d, p.nuclear);
        }

        PostChain post; post.prepare (sr);
        std::vector<float> out ((size_t) N);
        for (int i = 0; i < N; ++i)
        {
            float acc = 0;
            for (int k = 0; k < taps; ++k) { const long j = (long) i * os + (taps - 1) / 2 - k; if (j >= 0 && j < N * os) acc += h[(size_t) k] * wet[(size_t) j]; }
            out[(size_t) i] = post.process (acc, dry[(size_t) i * os], p, p.nuclear);
        }
        char name[256]; snprintf (name, sizeof name, "%s/%02zu_%s.wav", outDir.c_str(), pi + 1, presets[pi].name);
        for (char* c = name + outDir.size() + 4; *c; ++c) if (*c == ' ') *c = '_';
        writeWav (name, out, sr);
        printf ("%s\n", name);
    }
}

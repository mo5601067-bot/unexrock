// unexrock (@prodbyunexx) - core DSP, pure C++ (no JUCE dependency)
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace unex
{
constexpr float kPi = 3.14159265358979323846f;

struct Params
{
    float nuclear   = 0.0f;     // 0..1  main knob
    float tune      = 0.0f;     // semitones
    float decay     = 1.2f;     // seconds to -60 dB
    float glide     = 0.0f;     // ms (legato slide)
    float punch     = 0.0f;     // semitones of pitch drop at attack
    float punchTime = 40.0f;    // ms
    float tone      = 12000.0f; // Hz, low-pass after distortion
    float sub       = 0.0f;     // 0..1 clean sine layer (keeps low end pure)
    float levelDb   = 0.0f;
};

inline float smoothstep (float a, float b, float x)
{
    const float t = std::min (1.0f, std::max (0.0f, (x - a) / (b - a)));
    return t * t * (3.0f - 2.0f * t);
}

// NUCLEAR knob: one value controls drive, asymmetry, wavefolding and hard clipping.
// Runs at 4x oversampling in the plugin.
inline float nuclearShaper (float x, float n)
{
    const float driveDb = n * 6.0f + n * n * 34.0f;           // 0..40 dB
    const float g       = std::pow (10.0f, driveDb / 20.0f);
    const float bias    = 0.25f * n * n;                       // even harmonics at the top end

    const float pre  = x * g;
    const float soft = std::tanh (pre + bias) - std::tanh (bias);
    const float fold = std::sin (x * (1.0f + 28.0f * n * n * n) * 1.4f + 0.6f * n * x * x);
    const float hard = std::max (-1.0f, std::min (1.0f, pre * 0.7f));

    const float foldMix = smoothstep (0.30f, 1.0f, n) * 0.75f;
    const float hardMix = smoothstep (0.55f, 1.0f, n) * 0.55f;

    float y = soft;
    y += foldMix * (fold - y);
    y += hardMix * (hard - y);
    return y;
}

// Monophonic 808 voice: sine + pitch punch + exponential decay + legato glide.
class Voice
{
public:
    void setSampleRate (double sr) { sampleRate = sr; }
    bool isActive() const          { return active; }

    void noteOn (int note, float velocity, const Params& p)
    {
        held.erase (std::remove (held.begin(), held.end(), note), held.end());
        held.push_back (note);
        targetNote = note;
        vel = 0.35f + 0.65f * velocity;

        const bool legato = active && gate;
        gate = true;

        if (! legato)
        {
            ampAtk = 0.0f; ampDecay = 1.0f; pitchEnv = 1.0f; relGain = 1.0f;
            if (! active)
            {
                phase = 0.0;
                curFreq = noteFreq (note, p.tune);
            }
            active = true;
        }
    }

    void noteOff (int note)
    {
        held.erase (std::remove (held.begin(), held.end(), note), held.end());
        if (held.empty()) gate = false;
        else              targetNote = held.back();
    }

    void allOff() { held.clear(); gate = false; }

    float tick (const Params& p)
    {
        if (! active) return 0.0f;
        const float sr = (float) sampleRate;

        const float target = noteFreq (targetNote, p.tune);
        if (p.glide <= 0.5f) curFreq = target;
        else curFreq += (target - curFreq) * (1.0f - std::exp (-1.0f / (0.001f * p.glide * sr / 3.0f)));

        const float pitchMul = std::pow (2.0f, p.punch * pitchEnv / 12.0f);
        pitchEnv *= std::exp (-1.0f / (0.001f * p.punchTime * sr));

        phase += (double) (curFreq * pitchMul) / sampleRate;
        phase -= std::floor (phase);
        const float s = std::sin (2.0f * kPi * (float) phase);

        if (ampAtk < 1.0f) ampAtk = std::min (1.0f, ampAtk + 1.0f / (0.003f * sr));
        ampDecay *= std::exp (-6.9078f / (std::max (0.05f, p.decay) * sr));

        float env = ampAtk * ampDecay * vel;
        if (! gate)
        {
            relGain *= std::exp (-6.9078f / (0.05f * sr));
            env *= relGain;
        }
        if (env < 1.0e-5f) { active = false; return 0.0f; }
        return s * env;
    }

private:
    static float noteFreq (int note, float tune)
    {
        return 440.0f * std::pow (2.0f, ((float) note - 69.0f + tune) / 12.0f);
    }

    double sampleRate = 44100.0, phase = 0.0;
    float curFreq = 55.0f, pitchEnv = 1.0f, ampAtk = 1.0f, ampDecay = 0.0f, relGain = 1.0f, vel = 1.0f;
    int targetNote = 36;
    bool gate = false, active = false;
    std::vector<int> held;
};

// Everything after the distortion: DC block, bit/rate crush (only at the very top of the knob),
// tone low-pass, clean sub layer, level, soft limiter.
class PostChain
{
public:
    void prepare (double sr) { sampleRate = (float) sr; reset(); }
    void reset() { dcX = dcY = ic1 = ic2 = 0.0f; heldVal = 0.0f; holdCount = 0; }

    float process (float shaped, float dry, const Params& p, float n)
    {
        // DC blocker (~10 Hz)
        const float R = 1.0f - 2.0f * kPi * 10.0f / sampleRate;
        float y = shaped - dcX + R * dcY;
        dcX = shaped; dcY = y;

        // crush: only above 85 % of the knob
        if (n > 0.85f)
        {
            const float t      = (n - 0.85f) / 0.15f;
            const int   factor = 1 + (int) (t * 5.0f);
            const float levels = std::pow (2.0f, 11.0f - 5.0f * t);
            if ((holdCount++ % factor) == 0) heldVal = std::round (y * levels) / levels;
            y = heldVal;
        }

        // 12 dB/oct TPT low-pass
        const float fc = std::min (p.tone, sampleRate * 0.45f);
        const float g  = std::tan (kPi * fc / sampleRate);
        const float k  = 1.41421356f;
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1, a3 = g * a2;
        const float v3 = y - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;

        float out = v2 * 0.80f + dry * p.sub * 0.5f;
        out *= std::pow (10.0f, p.levelDb / 20.0f);

        const float a = std::fabs (out);
        if (a > 0.95f) out = std::copysign (0.95f + 0.05f * std::tanh ((a - 0.95f) / 0.05f), out);
        return out;
    }

private:
    float sampleRate = 44100.0f, dcX = 0, dcY = 0, ic1 = 0, ic2 = 0, heldVal = 0;
    unsigned holdCount = 0;
};
} // namespace unex

#pragma once
#include <cmath>
#include <algorithm>
#include "Dsp.h"

// DRIVE (SFX): a heavy two-stage distortion.
//   1. the low end is tightened a little (so a loud distortion does not turn into mud)
//   2. stage one: a lopsided saturator (adds even harmonics, the "warm" crunch)
//   3. stage two: a second, harder saturator (the scream)
//   4. the top is softened again so it bites but does not hiss
//   Everything runs at twice the sample rate, so there is no digital fizz (aliasing).
struct HeavyDrive
{
    double sr = 44100.0;
    Biquad up[2][2], dn[2][2];
    float hpS[2] = { 0.0f, 0.0f }, lpS[2] = { 0.0f, 0.0f }, dcS[2] = { 0.0f, 0.0f }, emS[2] = { 0.0f, 0.0f }, hiS[2] = { 0.0f, 0.0f };

    void prepare(double sampleRate)
    {
        sr = sampleRate;
        const double fc = std::min(sr * 0.42, 20000.0);
        for (int c = 0; c < 2; ++c)
        {
            up[c][0].c = dsp_util::makeLowPass(sr * 2.0, fc, 0.5412);
            up[c][1].c = dsp_util::makeLowPass(sr * 2.0, fc, 1.3066);
            dn[c][0].c = up[c][0].c;
            dn[c][1].c = up[c][1].c;
        }
        reset();
    }

    void reset()
    {
        for (int c = 0; c < 2; ++c)
        {
            up[c][0].reset(); up[c][1].reset(); dn[c][0].reset(); dn[c][1].reset();
            hpS[c] = lpS[c] = dcS[c] = emS[c] = hiS[c] = 0.0f;
        }
    }

    // dst 0..1. Returns the distorted signal at (roughly) the same level scale as the input would give with drive 1.
    float process(int c, float v, float dst)
    {
        const float fs = (float) sr;
        const float drive = 1.0f + 90.0f * dst * dst + 6.0f * dst;       // up to about 40 dB of gain
        const float bias = 0.22f * dst;
        const float tightHz = 50.0f + 200.0f * dst;
        const float hpA = 1.0f - std::exp(-6.2831853f * tightHz / fs);
        const float lpA = 1.0f - std::exp(-6.2831853f * (17000.0f - 2000.0f * dst) / (fs * 2.0f));
        const float stage2 = 1.0f + 2.5f * dst;

        hpS[c] += hpA * (v - hpS[c]);
        // pre-emphasis: the top is pushed harder into the clipper, so the distortion gets brighter instead of darker
        const float emA = 1.0f - std::exp(-6.2831853f * 2200.0f / fs);
        emS[c] += emA * (v - emS[c]);
        const float emph = (v - emS[c]) * (1.6f * std::sqrt(dst));
        const float pre = v - hpS[c] * dst + emph;                       // more tightening as the drive goes up

        float out = 0.0f;
        for (int k = 0; k < 2; ++k)
        {
            float u = up[c][1].process(up[c][0].process(k == 0 ? pre * 2.0f : 0.0f));
            float s1 = std::tanh(u * drive + bias) - std::tanh(bias);
            float s2 = std::tanh(s1 * stage2);
            lpS[c] += lpA * (s2 - lpS[c]);
            const float r = dn[c][1].process(dn[c][0].process(lpS[c]));
            if (k == 0) out = r;
        }
        dcS[c] += 0.0008f * (out - dcS[c]);
        out -= dcS[c];
        // bite: a little of the distorted top is added back on top (it is what makes it sound expensive, not dull)
        const float hiA = 1.0f - std::exp(-6.2831853f * 3500.0f / fs);
        hiS[c] += hiA * (out - hiS[c]);
        return out + (out - hiS[c]) * (0.9f * std::sqrt(dst));
    }
};

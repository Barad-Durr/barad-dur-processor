#pragma once
#include <cmath>
#include <algorithm>
#include "Dsp.h"

// DRIVE (SFX): plain distortion. The signal is pushed into a two-stage saturator (a little lopsided, so it also adds
// the even, "warm" harmonics) and nothing else is done to the tone: no filters, no extra effects. Everything runs at
// twice the sample rate, so there is no digital fizz (aliasing). The loudness is matched in the processor.
struct HeavyDrive
{
    double sr = 44100.0;
    Biquad up[2][2], dn[2][2];
    float dcS[2] = { 0.0f, 0.0f };

    void prepare(double sampleRate)
    {
        sr = sampleRate;
        const double fc = std::min(sr * 0.45, 21000.0);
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
            dcS[c] = 0.0f;
        }
    }

    // dst 0..1
    float process(int c, float v, float dst)
    {
        const float drive = 1.0f + 90.0f * dst * dst + 6.0f * dst;       // up to about 40 dB of gain
        const float bias = 0.18f * dst;
        const float stage2 = 1.0f + 2.5f * dst;
        const float trim = 1.0f / std::sqrt(drive);                       // a rough level trim, the processor does the rest

        float out = 0.0f;
        for (int k = 0; k < 2; ++k)
        {
            const float u = up[c][1].process(up[c][0].process(k == 0 ? v * 2.0f : 0.0f));
            const float s1 = std::tanh(u * drive + bias) - std::tanh(bias);
            const float s2 = std::tanh(s1 * stage2);
            const float r = dn[c][1].process(dn[c][0].process(s2));
            if (k == 0) out = r;
        }
        dcS[c] += 0.0008f * (out - dcS[c]);
        return (out - dcS[c]) * trim;
    }
};

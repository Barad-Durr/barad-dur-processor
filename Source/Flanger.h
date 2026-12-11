#pragma once
#include "Dsp.h"
#include <cmath>
#include <algorithm>

// FLANGER (the SFX knob): a wide "jet" flanger.
//  - the delay sweeps along a smooth exponential curve from almost nothing to about 8 ms, so the whoosh is
//    quick and sharp at the short end and slow and deep at the long end, like a real tape/jet flanger
//  - left and right sweep in opposite directions, so the whoosh travels across the stereo field
//  - a slow random drift keeps the sweep alive (it never repeats exactly)
//  - the feedback loop is filtered (no rumble, no hiss) and softly limited, so it rings like metal but never screams
//  - turning the knob up adds more depth, more feedback and a slightly faster sweep
struct JetFlanger
{
    DelayBuf buf[2];
    float fbHp[2] = { 0.0f, 0.0f }, fbLp[2] = { 0.0f, 0.0f };
    float phase = 0.0f, driftA = 0.0f, driftB = 0.0f;
    unsigned rng = 12345u;
    float fs = 44100.0f, hpA = 0.02f, lpA = 0.5f, outSm = 0.0f;

    void prepare(double sr)
    {
        fs = (float) sr;
        for (auto& b : buf) b.prepare((int) (fs * 0.03f) + 8);
        hpA = 1.0f - std::exp(-6.2831853f * 140.0f / fs);
        lpA = 1.0f - std::exp(-6.2831853f * 6500.0f / fs);
        reset();
    }

    void reset()
    {
        for (auto& b : buf) b.clear();
        fbHp[0] = fbHp[1] = fbLp[0] = fbLp[1] = 0.0f;
        phase = driftA = driftB = outSm = 0.0f;
    }

    float noise()
    {
        rng = rng * 1664525u + 1013904223u;
        return (float) (rng >> 8) * (1.0f / 8388608.0f) - 1.0f;     // -1..1
    }

    float curFb = 0.5f, curDepth = 0.6f, shape[2] = { 0.0f, 0.0f };

    // once per sample, before run() is called for both channels
    void tick(float mix)
    {
        // slow random drift (two smoothed noises)
        driftA += (noise() * 0.5f - driftA) * 0.00012f;
        driftB += (driftA - driftB) * 0.0005f;
        const float rate = (0.22f + 0.30f * mix) * (1.0f + 1.6f * driftB);
        phase += rate / fs;
        if (phase >= 1.0f) phase -= 1.0f;
        curDepth = 0.55f + 0.45f * mix;
        curFb = 0.45f + 0.30f * mix;                           // up to 0.75
        for (int c = 0; c < 2; ++c)
        {
            const float ph = phase + (c == 0 ? 0.0f : 0.5f);   // left and right sweep in opposite directions
            shape[c] = 0.5f - 0.5f * std::cos(6.2831853f * ph);
        }
    }

    // one channel, one sample
    float run(int c, float in, float mix)
    {
        const float dMin = 0.00025f * fs, dMax = 0.0085f * fs;
        const float d = dMin * std::pow(dMax / dMin, std::min(1.0f, curDepth * shape[c]));
        const float delayed = buf[c].read(d);

        // filtered, softly limited feedback
        float f = delayed * curFb;
        fbHp[c] += hpA * (f - fbHp[c]);
        f -= fbHp[c];
        fbLp[c] += lpA * (f - fbLp[c]);
        f = fbLp[c];
        f = f / (1.0f + std::abs(f) * 0.6f);                   // soft limiter, no hard clip
        buf[c].push(in + f);

        const float wet = delayed * mix * 0.95f;
        const float dry = in * (1.0f - 0.30f * mix);
        return (dry + wet) / (1.0f + 0.22f * mix);
    }
};

#pragma once
#include "Dsp.h"
#include <cmath>
#include <algorithm>

// FLANGER (SFX): a heavy "jet" flanger with a metallic ring.
//  - the delay sweeps along an exponential curve from a few hundredths of a millisecond to about 9 ms: a fast, sharp
//    whoosh at the short end and a slow, deep one at the long end
//  - the dry and the delayed voice are almost equally loud, so the notches go all the way down (a deep, hollow comb)
//  - FEEDBACK is bipolar: positive rings like a jet engine, negative rings hollow and metallic like a steel pipe.
//    The loop is filtered and gently saturated, so it sings but never screams
//  - the delay is read with cubic interpolation, so the sweep stays bright and clean (no dull, "cheap" top end)
//  - left and right sweep in opposite directions: the whoosh travels across the stereo field
struct JetFlanger
{
    DelayBuf buf[2];
    float fbHp[2] = { 0.0f, 0.0f }, fbLp[2] = { 0.0f, 0.0f };
    float phase = 0.0f, driftA = 0.0f, driftB = 0.0f, wanderA = 0.0f, wander = 0.0f, slow = 0.0f;
    unsigned rng = 12345u;
    float fs = 44100.0f, hpA = 0.02f, lpA = 0.5f;

    // set once per block
    float rateHz = 0.35f, depth = 0.85f, fbKnob = 0.55f;

    void prepare(double sr)
    {
        fs = (float) sr;
        for (auto& b : buf) b.prepare((int) (fs * 0.03f) + 16);
        hpA = 1.0f - std::exp(-6.2831853f * 90.0f / fs);
        lpA = 1.0f - std::exp(-6.2831853f * 11500.0f / fs);
        reset();
    }

    void reset()
    {
        for (auto& b : buf) b.clear();
        fbHp[0] = fbHp[1] = fbLp[0] = fbLp[1] = 0.0f;
        phase = driftA = driftB = wanderA = wander = slow = 0.0f;
        shape[0] = shape[1] = 0.0f;
    }

    void setBlock(float rate, float dep, float feedback)
    {
        rateHz = rate; depth = dep; fbKnob = feedback;
    }

    float noise()
    {
        rng = rng * 1664525u + 1013904223u;
        return (float) (rng >> 8) * (1.0f / 8388608.0f) - 1.0f;     // -1..1
    }

    float shape[2] = { 0.0f, 0.0f };

    // once per sample, before run() is called for both channels
    void tick(float /*mix*/)
    {
        // slow random drift keeps the sweep alive (two smoothed noises)
        driftA += (noise() * 0.5f - driftA) * 0.00012f;
        driftB += (driftA - driftB) * 0.0005f;
        // "drunk": the sweep staggers - its speed wobbles a lot and its position wanders off the clean triangle
        wanderA += (noise() - wanderA) * 0.00006f;
        wander += (wanderA - wander) * 0.0004f;
        slow += 0.17f / fs; if (slow >= 1.0f) slow -= 1.0f;
        phase += rateHz * (1.0f + 0.9f * driftB + 0.25f * std::sin(6.2831853f * slow)) / fs;
        if (phase >= 1.0f) phase -= 1.0f;
        for (int c = 0; c < 2; ++c)
        {
            float ph = phase + (c == 0 ? 0.0f : 0.5f);          // left and right sweep in opposite directions
            if (ph >= 1.0f) ph -= 1.0f;
            const float tri = ph < 0.5f ? ph * 2.0f : 2.0f - ph * 2.0f;
            const float sm = tri * tri * (3.0f - 2.0f * tri);        // a triangle with smoothed ends: the sweep lingers at the turning points
            shape[c] = std::min(1.0f, std::max(0.0f, sm + wander * 2.2f * (c == 0 ? 1.0f : -0.8f)));
        }
    }

    // cubic (Hermite) read, d samples back
    static float readCubic(const DelayBuf& b, float d)
    {
        const int size = (int) b.data.size();
        d = std::min(std::max(d, 2.0f), (float) (size - 4));
        float p = (float) b.w - d;
        while (p < 0.0f) p += (float) size;
        const int i1 = std::min((int) p, size - 1);
        const float f = p - (float) i1;
        const float ym1 = b.data[(size_t) ((i1 + size - 1) % size)];
        const float y0 = b.data[(size_t) i1];
        const float y1 = b.data[(size_t) ((i1 + 1) % size)];
        const float y2 = b.data[(size_t) ((i1 + 2) % size)];
        const float c0 = y0;
        const float c1 = 0.5f * (y1 - ym1);
        const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
        const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
        return ((c3 * f + c2) * f + c1) * f + c0;
    }

    // one channel, one sample
    float run(int c, float in, float mix)
    {
        const float dMin = 0.00008f * fs, dMax = 0.0090f * fs;
        const float d = dMin * std::pow(dMax / dMin, std::min(1.0f, depth * shape[c]));
        const float delayed = readCubic(buf[c], d);

        // filtered, softly saturated feedback (positive = jet, negative = hollow metal)
        // iron: a short fixed tap rings like a steel pipe next to the sweeping comb
        const float pipe = readCubic(buf[c], 0.00055f * fs);
        float f = delayed * (fbKnob * 0.95f) + pipe * (0.30f * fbKnob);
        fbHp[c] += hpA * (f - fbHp[c]);
        f -= fbHp[c];
        fbLp[c] += lpA * (f - fbLp[c]);
        f = fbLp[c];
        f = f / (1.0f + std::abs(f) * 0.9f);
        buf[c].push(in + f);

        const float wet = (delayed + pipe * 0.35f * std::abs(fbKnob)) * mix;
        const float dry = in * (1.0f - 0.5f * mix);
        const float resonance = 1.0f + 0.25f * std::abs(fbKnob) * mix;    // strong feedback makes the wet part louder
        return (dry + wet * 0.5f) * (1.0f + 0.45f * mix) / resonance;
    }
};

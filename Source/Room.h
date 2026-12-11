#pragma once
#include "Dsp.h"
#include <cmath>
#include <algorithm>

// The main REVERB, built to sound like an expensive hardware room/hall:
//   pre-delay -> LOW CUT (12 dB/oct, so the tail is never muddy) -> 4-stage input diffusion (smooth, no flutter)
//   -> 8-line feedback delay network with its own bass control in the loop and bright, gentle damping
//   + a set of early reflections (they give the sense of a real space around the voice).
struct RoomVerb
{
    FDN8 fdn;
    DelayBuf pre[2];
    Allpass ap[4][2];
    float hp1[2] = { 0.0f, 0.0f }, hp2[2] = { 0.0f, 0.0f }, erHp[2] = { 0.0f, 0.0f };
    float fs = 44100.0f, preSamples = 1.0f, hpCoef = 0.02f, apG = 0.5f;
    float lastIn[2] = { 0.0f, 0.0f };      // the cleaned, diffused input (also feeds the SPACE cloud)

    static constexpr int kTaps = 6;
    float erMs[2][kTaps] = { { 7.3f, 17.9f, 31.3f, 11.7f, 23.9f, 43.3f }, { 12.1f, 23.7f, 41.9f, 9.1f, 27.1f, 37.7f } };
    float erG[kTaps] = { 0.60f, 0.46f, 0.30f, 0.52f, 0.36f, 0.22f };

    void prepare(double sr)
    {
        fs = (float) sr;
        fdn.prepare(sr, 1.8f);
        const float apMs[4][2] = { { 5.1f, 5.7f }, { 8.3f, 9.1f }, { 12.7f, 11.9f }, { 19.3f, 21.1f } };
        for (int c = 0; c < 2; ++c)
        {
            pre[c].prepare((int) (fs * 0.32f) + 8);
            for (int s = 0; s < 4; ++s)
                ap[s][c].prepare((int) (apMs[s][c] * 0.001f * fs) + 8);
        }
        reset();
    }

    void reset()
    {
        fdn.clear();
        for (int c = 0; c < 2; ++c)
        {
            pre[c].clear();
            for (int s = 0; s < 4; ++s) ap[s][c].buf.clear();
            hp1[c] = hp2[c] = erHp[c] = 0.0f;
        }
    }

    // once per block. tone 0..1: 0 = dark and soft, 1 = bright and metallic. space 0..1: how dense / diffused.
    void setBlock(float decay, float size, float tone, float lowCutHz, float space, float preMs)
    {
        fdn.setBlock(decay, 0.66f + 0.32f * tone, size * (1.1f - 0.45f * tone), (1.0f - 0.6f * tone) * 0.0006f * fs, 0.5f / fs);
        fdn.hpC = 6.2831853f * 70.0f / fs;
        hpCoef = 1.0f - std::exp(-6.2831853f * std::max(20.0f, lowCutHz) / fs);
        apG = 0.45f + 0.2f * space;
        preSamples = std::max(1.0f, preMs * 0.001f * fs);
    }

    void tick(float inL, float inR, float& outL, float& outR)
    {
        const float in[2] = { inL, inR };
        float d[2], er[2] = { 0.0f, 0.0f };
        for (int c = 0; c < 2; ++c)
        {
            pre[c].push(in[c]);
            float p = pre[c].read(preSamples);
            // low cut, two one-pole stages
            hp1[c] += hpCoef * (p - hp1[c]);
            float v = p - hp1[c];
            hp2[c] += hpCoef * (v - hp2[c]);
            v -= hp2[c];
            for (int s = 0; s < 4; ++s)
                v = ap[s][c].process(v, apG, 0.0f + (s == 0 ? 5.1f : s == 1 ? 8.3f : s == 2 ? 12.7f : 19.3f) * 0.001f * fs * (c ? 1.07f : 1.0f));
            d[c] = v;
            lastIn[c] = v;

            // early reflections, taken from the pre-delay line (so they also follow the pre-delay)
            for (int t = 0; t < kTaps; ++t)
                er[c] += pre[c].read(preSamples + erMs[c][t] * 0.001f * fs) * erG[t];
            erHp[c] += hpCoef * (er[c] - erHp[c]);
            er[c] -= erHp[c];
        }
        fdn.tick(d[0], d[1], outL, outR);
        outL += er[0] * 0.18f;
        outR += er[1] * 0.18f;
    }
};

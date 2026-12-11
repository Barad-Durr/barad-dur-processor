#pragma once
#include "Dsp.h"
#include <cmath>
#include <algorithm>

// The "deep space" layer of the reverb: a second, much bigger and slower reverb cloud, with a shimmer
// (a soft octave-up glow) fed back into it, a clear top end and a wide stereo image.
// It sits on top of the normal reverb and is controlled by one knob (COSMOS).

// Octave-up pitch shifter made from two crossfading delay taps. Only used inside the cloud.
struct ShimmerShift
{
    DelayBuf buf;
    float phase = 0.0f;
    int win = 2048;

    void prepare(double sr)
    {
        win = std::max(256, (int) std::lround(0.06 * sr));
        buf.prepare(win * 2 + 16);
        phase = 0.0f;
    }
    void reset() { buf.clear(); phase = 0.0f; }

    float process(float x)
    {
        buf.push(x);
        phase += 1.0f / (float) win;
        if (phase >= 1.0f) phase -= 1.0f;
        const float p2 = phase + 0.5f >= 1.0f ? phase - 0.5f : phase + 0.5f;
        const float d1 = (float) win * (1.0f - phase) + 2.0f;
        const float d2 = (float) win * (1.0f - p2) + 2.0f;
        const float w1 = std::sin(3.14159265f * phase), w2 = std::sin(3.14159265f * p2);
        return buf.read(d1) * w1 * w1 + buf.read(d2) * w2 * w2;
    }
};

struct CosmicVerb
{
    FDN8 cloud;
    ShimmerShift shim;
    float hp[2] = { 0.0f, 0.0f }, lpTop[2] = { 0.0f, 0.0f }, fbLp = 0.0f, fbDc = 0.0f;
    float hpC = 0.02f, topC = 0.5f, fbC = 0.5f;
    float fbL = 0.0f, fbR = 0.0f;
    double sr = 44100.0;

    void prepare(double sampleRate)
    {
        sr = sampleRate;
        cloud.prepare(sr, 3.0f);
        shim.prepare(sr);
        hpC = 1.0f - std::exp(-6.2831853f * 170.0f / (float) sr);
        topC = 1.0f - std::exp(-6.2831853f * 5500.0f / (float) sr);
        fbC = 1.0f - std::exp(-6.2831853f * 4500.0f / (float) sr);
        reset();
    }
    void reset()
    {
        cloud.clear();
        shim.reset();
        hp[0] = hp[1] = lpTop[0] = lpTop[1] = fbLp = fbDc = fbL = fbR = 0.0f;
    }

    // once per block: decaySec is the VERB tab's DECAY, size its SIZE
    void setBlock(float decaySec, float size)
    {
        const float t60 = std::min(18.0f, decaySec * 1.7f + 1.2f);
        cloud.setBlock(t60, 0.42f, 2.2f * size, 0.0011f * (float) sr, 0.17f / (float) sr);
    }

    // in: the pre-delayed voice, cosmos 0..1. Returns the wet cloud (already tone-shaped and wide).
    void process(float inL, float inR, float cosmos, float& oL, float& oR)
    {
        const float fbAmt = 0.34f * cosmos;
        float a = 0.0f, b = 0.0f;
        cloud.tick(0.75f * inL + fbAmt * fbL, 0.75f * inR + fbAmt * fbR, a, b);

        // shimmer: the cloud's own glow, one octave up, comes back into it (tamed so it never runs away)
        float m = 0.5f * (a + b);
        fbLp += fbC * (m - fbLp);
        const float dcIn = fbLp;
        const float dcOut = dcIn - fbDc;
        fbDc += 0.0015f * dcOut;
        const float sh = shim.process(dcOut);
        fbL = sh;
        fbR = -sh * 0.9f;

        // clear top end and no mud
        float w[2] = { a, b };
        for (int c = 0; c < 2; ++c)
        {
            hp[c] += hpC * (w[c] - hp[c]);
            float v = w[c] - hp[c];
            lpTop[c] += topC * (v - lpTop[c]);
            v += (v - lpTop[c]) * 0.55f * cosmos;      // sparkle
            w[c] = v;
        }
        // wide
        const float mid = 0.5f * (w[0] + w[1]);
        const float side = 0.5f * (w[0] - w[1]) * (1.0f + 0.9f * cosmos);
        oL = mid + side;
        oR = mid - side;
    }
};

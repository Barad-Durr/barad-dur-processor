#pragma once
#include "Dsp.h"
#include <vector>
#include <cstdint>
#include <cmath>
#include <algorithm>

// Real reverse reverb.
// The input is cut into short pieces. Every piece is played BACKWARDS through a reverb, and the result is turned
// around again. The reverb tail ends up in front of the sound, so it swells up and lands exactly on the words.
// To know the future, the whole plugin runs a little late (latency()). The host moves everything back in time.
struct ReverseVerb
{
    FDN8 fdn;
    int Ls = 0, Ts = 0, N = 0, Dl = 0, fade = 0, tailFade = 0;
    std::vector<float> cap, jobIn, outL, outR, acc;
    int capPos = 0, jobStep = 0, jobTick = 0;
    bool jobActive = false;
    int64_t inCount = 0, segStart = 0, jobSeg = 0;
    int accMask = 0;

    int latency() const { return Dl; }

    void prepare(double sr)
    {
        Ls = std::max(64, (int) std::lround(0.12 * sr));    // length of one piece
        Ts = std::max(64, (int) std::lround(0.36 * sr));    // how long the swell is
        N = Ls + Ts;
        Dl = Ts + 2 * Ls + 64;
        fade = std::max(8, (int) std::lround(0.005 * sr));
        tailFade = std::max(8, (int) std::lround(0.3 * (double) Ts));
        fdn.prepare(sr, 1.2f);
        fdn.setBlock(0.45f, 0.8f, 1.0f, 0.0003f * (float) sr, 0.3f / (float) sr);
        cap.assign((size_t) Ls, 0.0f);
        jobIn.assign((size_t) N, 0.0f);
        outL.assign((size_t) N, 0.0f);
        outR.assign((size_t) N, 0.0f);
        int sz = 1;
        while (sz < 2 * (Dl + N + Ls)) sz <<= 1;
        acc.assign((size_t) sz * 2, 0.0f);
        accMask = sz - 1;
        reset();
    }

    void reset()
    {
        std::fill(cap.begin(), cap.end(), 0.0f);
        std::fill(acc.begin(), acc.end(), 0.0f);
        fdn.clear();
        capPos = 0; jobStep = 0; jobTick = 0;
        jobActive = false;
        inCount = 0; segStart = 0; jobSeg = 0;
    }

    void process(float in, float& oL, float& oR)
    {
        cap[(size_t) capPos++] = in;

        // work on the current piece, spread evenly over the next piece's time
        if (jobActive)
        {
            const int target = (int) (((int64_t) (jobStep + 1) * N) / Ls);
            while (jobTick < target)
            {
                float a = 0.0f, b = 0.0f;
                const float x = jobIn[(size_t) jobTick];
                fdn.tick(x, x, a, b);
                outL[(size_t) jobTick] = a;
                outR[(size_t) jobTick] = b;
                ++jobTick;
            }
            if (++jobStep >= Ls)
            {
                jobActive = false;
                // turn it around again and put it where it belongs in time
                for (int n = 0; n < N; ++n)
                {
                    const int m = Ls - 1 - n;                       // time inside the piece (negative = before it)
                    float w = 1.0f;
                    const int fromEnd = N - 1 - n;
                    if (fromEnd < tailFade)
                    {
                        const float c = std::cos(1.5707963f * (1.0f - (float) fromEnd / (float) tailFade));
                        w = c * c;
                    }
                    const int64_t t = jobSeg + m;
                    const size_t idx = (size_t) (t & (int64_t) accMask) * 2;
                    acc[idx]     += outL[(size_t) n] * w;
                    acc[idx + 1] += outR[(size_t) n] * w;
                }
            }
        }

        // a piece is complete: start working on it backwards
        if (capPos >= Ls)
        {
            for (int n = 0; n < Ls; ++n)
            {
                float v = cap[(size_t) (Ls - 1 - n)];
                if (n < fade) v *= (float) n / (float) fade;
                if (n >= Ls - fade) v *= (float) (Ls - 1 - n) / (float) fade;
                jobIn[(size_t) n] = v;
            }
            std::fill(jobIn.begin() + Ls, jobIn.end(), 0.0f);
            fdn.clear();
            jobTick = 0; jobStep = 0;
            jobActive = true;
            jobSeg = segStart;
            segStart += Ls;
            capPos = 0;
        }

        const int64_t a = inCount - (int64_t) Dl;
        const size_t idx = (size_t) (a & (int64_t) accMask) * 2;
        oL = acc[idx];  oR = acc[idx + 1];
        acc[idx] = acc[idx + 1] = 0.0f;
        ++inCount;
    }
};

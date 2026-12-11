#pragma once
#include <cmath>
#include <algorithm>
#include "Dsp.h"

// STEREO DELAY with a proper cut filter and a LO-FI mode.
//
//   * PING-PONG alternates left, right, left, right with the SAME level in both ears
//     (the first echo is on the left, the second on the right, and so on).
//   * LOW CUT / TONE (high cut) sit inside the feedback loop, so every repeat gets thinner and darker.
//   * LO-FI wears the repeats down: tape-like wobble, a lower sample rate, fewer bits, a darker top and a bit
//     of saturation, more and more with every repeat.
struct LoFiDelay
{
    double sr = 44100.0;
    DelayBuf buf[2];
    Biquad hp[2][2], lp[2];            // low cut (two stages = 12 dB per octave -> 2 x 6 dB steep), high cut
    float timeSm = 0.0f;
    float lofiLp[2] = { 0.0f, 0.0f };
    float held[2] = { 0.0f, 0.0f };
    float holdAcc = 0.0f;
    float wowPh = 0.0f, flutPh = 0.0f;
    float lastLow = -1.0f, lastHigh = -1.0f;
    bool hpOn = false;

    // block settings
    float timeMs = 320.0f, fb = 0.3f, lowHz = 20.0f, highHz = 8000.0f, lofi = 0.0f;
    bool ping = false;
    float wetL = 0.0f, wetR = 0.0f;    // the repeats that were produced by the last tick (before mixing)

    void prepare(double sampleRate)
    {
        sr = sampleRate;
        for (auto& b : buf) b.prepare((int) (sr * 1.3) + 16);
        reset();
        timeSm = (float) (sr * 0.32);
        lastLow = lastHigh = -1.0f;
    }

    void reset()
    {
        for (auto& b : buf) b.clear();
        for (int c = 0; c < 2; ++c)
        {
            hp[c][0].reset(); hp[c][1].reset(); lp[c].reset();
            lofiLp[c] = held[c] = 0.0f;
        }
        holdAcc = 0.0f;
        wetL = wetR = 0.0f;
    }

    void setBlock(float tMs, float feedback, bool pingPong, float lowCutHz, float toneHz, float lofiAmt)
    {
        timeMs = tMs; fb = std::min(0.92f, feedback); ping = pingPong; lofi = lofiAmt;
        lowHz = std::max(20.0f, lowCutHz);
        highHz = std::min(std::max(1000.0f, toneHz), (float) (sr * 0.45));
        if (std::abs(lowHz - lastLow) > 0.01f)
        {
            lastLow = lowHz;
            hpOn = lowHz > 24.0f;
            for (int c = 0; c < 2; ++c)
            {
                hp[c][0].c = dsp_util::makeHighPass(sr, lowHz, 0.54);     // two cascaded 2nd-order sections with these Q values
                hp[c][1].c = dsp_util::makeHighPass(sr, lowHz, 1.31);     // = a steep, flat 4th-order Butterworth high-pass
            }
        }
        if (std::abs(highHz - lastHigh) > 0.5f)
        {
            lastHigh = highHz;
            for (int c = 0; c < 2; ++c)
                lp[c].c = dsp_util::makeLowPass(sr, highHz, 0.707);
        }
    }

    // inL / inR: signal that goes into the delay. Results in wetL / wetR.
    void tick(float inL, float inR)
    {
        const float fs = (float) sr;
        const float target = timeMs * 0.001f * fs;
        timeSm += 0.0012f * (target - timeSm);

        // tape wobble: slow "wow" and a quick small "flutter", only when LO-FI is turned up
        float mod = 0.0f;
        if (lofi > 0.001f)
        {
            wowPh += 0.55f / fs; if (wowPh > 1.0f) wowPh -= 1.0f;
            flutPh += 5.3f / fs; if (flutPh > 1.0f) flutPh -= 1.0f;
            mod = lofi * (std::sin(6.2831853f * wowPh) * 0.0011f + std::sin(6.2831853f * flutPh) * 0.00022f) * fs;
        }

        float d[2];
        for (int c = 0; c < 2; ++c)
            d[c] = buf[c].read(timeSm + mod);

        // cut filters
        float f[2];
        for (int c = 0; c < 2; ++c)
        {
            float v = d[c];
            if (hpOn) { v = hp[c][0].process(v); v = hp[c][1].process(v); }
            f[c] = lp[c].process(v);
        }

        // LO-FI: lower sample rate, fewer bits, darker, a little saturation
        if (lofi > 0.001f)
        {
            const float step = 1.0f / (1.0f + std::floor(lofi * lofi * 7.0f * 4.0f) * 0.25f);   // 1 .. 1/8
            holdAcc += step;
            const bool grab = holdAcc >= 1.0f;
            if (grab) holdAcc -= 1.0f;
            const float levels = std::pow(2.0f, 13.0f - 7.5f * lofi);
            const float lpC = 1.0f - std::exp(-6.2831853f * (11000.0f * std::pow(0.27f, lofi)) / fs);
            const float drive = 1.0f + 2.2f * lofi;
            for (int c = 0; c < 2; ++c)
            {
                if (grab)
                    held[c] = std::round(f[c] * levels) / levels;
                lofiLp[c] += lpC * (held[c] - lofiLp[c]);
                f[c] = std::tanh(lofiLp[c] * drive) / drive;
            }
        }

        wetL = f[0];
        wetR = f[1];

        if (ping)
        {
            // L -> R -> L -> R, every hop at the full level: the feedback is only counted on the way back
            const float mono = 0.5f * (inL + inR);
            buf[0].push(mono + fb * f[1]);
            buf[1].push(f[0]);
        }
        else
        {
            buf[0].push(inL + fb * f[0]);
            buf[1].push(inR + fb * f[1]);
        }
    }
};

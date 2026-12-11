#pragma once
#include <cmath>
#include <algorithm>

// SATURATE, built the way the famous Abbey Road console chain works:
//   input -> COMPANDER (encode-only "exciter") -> console SATURATOR -> output
//
// 1. Compander / exciter (the old EMI TG12321 trick): the voice is split into a few bands. Each band is
//    squeezed by a fast compressor whose side path is ADDED back to the voice. Quiet details get lifted
//    (up to about +10 dB) while loud parts stay as they are. That is what makes a voice "sandy",
//    airy, close and thick: the breath, the grit and the body come forward.
// 2. Saturator (solid-state console style): a smooth, symmetric soft clipper. It is always set relative to
//    the voice level, so it fattens the voice and never turns into a crunchy overdrive.
struct SatChain
{
    // 2-pole state-variable filter (low-pass or high-pass, one-pole smoothing inside)
    struct Svf
    {
        float g = 0.0f, k = 1.41421356f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
        float ic1 = 0.0f, ic2 = 0.0f;

        void set(double sr, double f)
        {
            g = (float) std::tan(3.14159265358979 * std::min(f, sr * 0.45) / sr);
            a1 = 1.0f / (1.0f + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
        }
        void reset() { ic1 = ic2 = 0.0f; }
        // returns low-pass in lp, high-pass in hp
        void run(float v0, float& lp, float& hp)
        {
            const float v3 = v0 - ic2;
            const float v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1;
            ic2 = 2.0f * v2 - ic2;
            lp = v2;
            hp = v0 - k * v1 - v2;
        }
    };

    static constexpr int kBands = 3;
    struct Band
    {
        Svf f[2];
        float env = 0.0f, ref = 0.0f;
        float atk = 0.0f, rel = 0.0f, refCoef = 0.0f;
        float gainMax = 1.0f, knee = 0.7f;
        bool isLow = false;
    };

    double sr = 44100.0;
    Band band[kBands];
    float pkRef = 0.1f, pkRel = 0.9999f;
    float prevU[2] = { 0.0f, 0.0f };
    float dcX[2] = { 0.0f, 0.0f }, dcY[2] = { 0.0f, 0.0f };

    void prepare(double sampleRate)
    {
        sr = sampleRate;
        const float s = (float) sr;
        // band 0: body, band 1: presence / sand, band 2: air
        band[0].isLow = true;
        band[0].atk = std::exp(-1.0f / (0.003f * s));  band[0].rel = std::exp(-1.0f / (0.090f * s));
        band[1].atk = std::exp(-1.0f / (0.0006f * s)); band[1].rel = std::exp(-1.0f / (0.035f * s));
        band[2].atk = std::exp(-1.0f / (0.0004f * s)); band[2].rel = std::exp(-1.0f / (0.030f * s));
        for (auto& b : band)
            b.refCoef = std::exp(-1.0f / (0.9f * s));
        for (int c = 0; c < 2; ++c)
        {
            band[0].f[c].set(sr, 160.0);
            band[1].f[c].set(sr, 2600.0);
            band[2].f[c].set(sr, 8000.0);
        }
        pkRel = std::exp(-1.0f / (1.2f * s));
        reset();
    }

    void reset()
    {
        for (auto& b : band) { b.env = 0.0f; b.ref = 1.0e-3f; b.f[0].reset(); b.f[1].reset(); }
        pkRef = 0.1f;
        prevU[0] = prevU[1] = 0.0f;
        dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0.0f;
    }

    // amt 0..1; processes a stereo pair in place
    void process(float* x, float amt)
    {
        // ---------- 1. compander / exciter ----------
        const float gMax[kBands] = { 0.85f * amt, 1.35f * amt, 1.15f * amt };
        float add[2] = { 0.0f, 0.0f };
        for (int bI = 0; bI < kBands; ++bI)
        {
            Band& b = band[bI];
            float s[2];
            for (int c = 0; c < 2; ++c)
            {
                float lp, hp;
                b.f[c].run(x[c], lp, hp);
                if (b.isLow) s[c] = lp;
                else if (bI == 1) s[c] = hp;              // presence band: from 2.6 kHz up
                else s[c] = hp;                             // air band: from 8 kHz up
            }
            const float lvl = std::max(std::abs(s[0]), std::abs(s[1]));
            b.env = lvl > b.env ? lvl + (b.env - lvl) * b.atk : lvl + (b.env - lvl) * b.rel;
            // each band is judged against its own long-term average: quieter than usual -> lifted
            b.ref = lvl > b.ref ? lvl + (b.ref - lvl) * 0.9995f : lvl + (b.ref - lvl) * (1.0f - (1.0f - b.refCoef) * 3.0f);
            b.ref = std::max(b.ref, 3.0e-4f);
            const float r = b.env / (0.75f * b.ref + 1.0e-6f);
            const float g = gMax[bI] / (1.0f + r * r);
            add[0] += s[0] * g;
            add[1] += s[1] * g;
        }
        const float u0 = x[0] + add[0];
        const float u1 = x[1] + add[1];

        // ---------- 2. console saturator (always relative to the voice level) ----------
        const float pk = std::max(std::abs(u0), std::abs(u1));
        pkRef = pk > pkRef ? pk : pk + (pkRef - pk) * pkRel;
        const float ref = std::max(pkRef, 0.02f);
        const float k = 0.6f + 1.2f * amt;               // up to 1.8: smooth rounding of the peaks, no crunch
        const float bias = 0.05f * amt;
        const float tb = std::tanh(bias);
        const float norm = 1.0f / (std::tanh(k + bias) - tb);
        const float wet = std::min(1.0f, amt * 1.7f);
        const float uIn[2] = { u0, u1 };
        for (int c = 0; c < 2; ++c)
        {
            const float u = uIn[c] / ref;
            const float mid = 0.5f * (prevU[c] + u);      // 2x oversampling by interpolation
            prevU[c] = u;
            const float s1 = (std::tanh(k * mid + bias) - tb) * norm;
            const float s2 = (std::tanh(k * u + bias) - tb) * norm;
            float y = 0.5f * (s1 + s2) * ref;
            const float dcOut = y - dcX[c] + 0.9985f * dcY[c];
            dcX[c] = y;
            dcY[c] = dcOut;
            x[c] = (uIn[c] + (dcOut - uIn[c]) * wet);
        }
    }
};

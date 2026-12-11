#pragma once
#include <cmath>
#include <algorithm>

// SATURATE, in the spirit of the Abbey Road Saturator, but clean: it never distorts.
//   The voice is split into three bands (body, presence, air). Each band is judged against its own
//   long-term average, and whenever it is quieter than usual it is lifted (up to about +8 dB). Loud parts
//   stay as they are. That is the old EMI "compander" trick: breath, grit and body come forward, so the
//   voice gets sandy, close, thick and "pumped up" without any crunch, tube or tape colour.
//   There is no clipper in the chain: the gains move smoothly, so even at 100% the waveform is not bent.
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
    Svf exPre[2], exHp[2], exHp2[2];              // sparkle: only the top of the voice goes in (above 4 kHz), only what is made above 7 kHz comes out
    float exEnv[2] = { 0.0f, 0.0f }, exDc[2] = { 0.0f, 0.0f };
    struct Band
    {
        Svf f[2];
        float lp1[2] = { 0.0f, 0.0f }, a1p = 0.0f;   // body band: one-pole low-pass (never cancels the voice)
        float env = 0.0f, ref = 0.0f, gSm = 0.0f;
        float atk = 0.0f, rel = 0.0f, refCoef = 0.0f;
        float gainMax = 1.0f;
        bool isLow = false;
    };

    double sr = 44100.0;
    Band band[kBands];

    void prepare(double sampleRate)
    {
        sr = sampleRate;
        const float s = (float) sr;
        // band 0: body, band 1: presence / sand, band 2: air
        band[0].isLow = true;
        band[0].atk = std::exp(-1.0f / (0.003f * s));  band[0].rel = std::exp(-1.0f / (0.090f * s));
        band[1].atk = std::exp(-1.0f / (0.0016f * s)); band[1].rel = std::exp(-1.0f / (0.045f * s));
        band[2].atk = std::exp(-1.0f / (0.0012f * s)); band[2].rel = std::exp(-1.0f / (0.040f * s));
        for (auto& b : band)
            b.refCoef = std::exp(-1.0f / (0.9f * s));
        band[0].a1p = 1.0f - std::exp(-6.2831853f * 260.0f / s);
        for (int c = 0; c < 2; ++c)
        {
            band[0].f[c].set(sr, 160.0);
            band[1].f[c].set(sr, 2600.0);
            band[2].f[c].set(sr, 8000.0);
            exPre[c].set(sr, 4200.0);
            exHp[c].set(sr, 7000.0);
            exHp2[c].set(sr, 7000.0);
        }
        reset();
    }

    void reset()
    {
        for (auto& b : band) { b.env = 0.0f; b.gSm = 0.0f; b.ref = 1.0e-3f; b.f[0].reset(); b.f[1].reset(); b.lp1[0] = b.lp1[1] = 0.0f; }
        exPre[0].reset(); exPre[1].reset(); exHp[0].reset(); exHp[1].reset(); exHp2[0].reset(); exHp2[1].reset();
        exEnv[0] = exEnv[1] = exDc[0] = exDc[1] = 0.0f;
    }

    // amt 0..1; weight and spark 0..1 (0.5 = the standard amount); processes a stereo pair in place
    void process(float* x, float amt, float weight = 0.5f, float spark = 0.6f)
    {
        // ---------- 1. compander / exciter ----------
        // WEIGHT sets how much the body is lifted, SPARKLE how much the air is lifted (and how much new "air" is made)
        const float gMax[kBands] = { 2.0f * amt * (0.4f + 1.2f * weight), 1.7f * amt, 1.9f * amt * (0.35f + 1.1f * spark) };
        float add[2] = { 0.0f, 0.0f };
        float pres[2] = { 0.0f, 0.0f };
        for (int bI = 0; bI < kBands; ++bI)
        {
            Band& b = band[bI];
            float s[2];
            for (int c = 0; c < 2; ++c)
            {
                if (b.isLow)
                {
                    b.lp1[c] += b.a1p * (x[c] - b.lp1[c]);
                    s[c] = b.lp1[c];                        // body: below about 170 Hz
                }
                else
                {
                    float lp, hp;
                    b.f[c].run(x[c], lp, hp);
                    s[c] = x[c] - lp;                       // presence (from 2.6 kHz) and air (from 8 kHz): voice minus its low part,
                                                            // so the lift always adds to the voice and never cancels a part of it
                }
            }
            const float lvl = std::max(std::abs(s[0]), std::abs(s[1]));
            b.env = lvl > b.env ? lvl + (b.env - lvl) * b.atk : lvl + (b.env - lvl) * b.rel;
            // each band is judged against its own long-term average: quieter than usual -> lifted
            b.ref = lvl > b.ref ? lvl + (b.ref - lvl) * 0.9995f : lvl + (b.ref - lvl) * (1.0f - (1.0f - b.refCoef) * 3.0f);
            b.ref = std::max(b.ref, 3.0e-4f);
            const float r = b.env / (1.3f * b.ref + 1.0e-6f);
            const float gT = gMax[bI] / (1.0f + r * r);
            b.gSm += (gT - b.gSm) * 0.02f;                 // the gain itself is smoothed: no ripple, no distortion
            add[0] += s[0] * b.gSm;
            add[1] += s[1] * b.gSm;
            if (bI == 1) { pres[0] = s[0]; pres[1] = s[1]; }
        }

        // ---------- 2. sparkle: new "air" made from the presence band (like an exciter, but only above 7 kHz) ----------
        // the presence band is levelled, squared (this creates content an octave higher), the part above 7 kHz is kept
        // and added back in proportion to how loud the voice is up there. Quiet noise is left alone.
        const float spk = amt * spark * 1.3f;
        for (int c = 0; c < 2; ++c)
        {
            float pl, e;
            exPre[c].run(pres[c], pl, e);                 // e = the voice above about 4 kHz
            exEnv[c] = std::max(std::abs(e), exEnv[c] * 0.9985f);
            const float en = e / (exEnv[c] + 1.0e-4f);
            float sq = en * en;
            exDc[c] += 0.002f * (sq - exDc[c]);
            sq -= exDc[c];
            float lpv, hpv, lp2, hp2;
            exHp[c].run(sq, lpv, hpv);
            exHp2[c].run(hpv, lp2, hp2);
            hpv = hp2;
            const float gate = std::min(1.0f, std::max(0.0f, (exEnv[c] - 0.0015f) / 0.006f));
            add[c] += hpv * exEnv[c] * spk * gate;
        }
        x[0] += add[0];
        x[1] += add[1];
    }
};

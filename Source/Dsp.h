#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

// ---------------------------------------------------------------------------
// Small self-contained DSP building blocks (no JUCE types needed).
// ---------------------------------------------------------------------------

// Circular delay line with linear interpolation.
// read(d) returns the sample that was pushed d samples ago (d >= 1).
struct DelayBuf
{
    std::vector<float> data;
    int w = 0;

    void prepare(int size)
    {
        data.assign((size_t) std::max(8, size), 0.0f);
        w = 0;
    }

    void clear() { std::fill(data.begin(), data.end(), 0.0f); }

    void push(float x)
    {
        data[(size_t) w] = x;
        w = (w + 1) % (int) data.size();
    }

    float read(float d) const
    {
        const int size = (int) data.size();
        d = std::min(std::max(d, 1.0f), (float) (size - 2));
        float p = (float) w - d;
        while (p < 0.0f) p += (float) size;
        if (p >= (float) size) p -= (float) size;      // float rounding can land exactly on the end
        const int i0 = std::min((int) p, size - 1);
        const float f = p - (float) i0;
        const int i1 = (i0 + 1) % size;
        return data[(size_t) i0] * (1.0f - f) + data[(size_t) i1] * f;
    }
};

// Schroeder all-pass built on DelayBuf.
struct Allpass
{
    DelayBuf buf;

    void prepare(int size) { buf.prepare(size + 8); }

    float process(float x, float g, float d)
    {
        const float vd = buf.read(d);
        const float v = x + g * vd;
        buf.push(v);
        return -g * v + vd;
    }
};

// ---------------------------------------------------------------------------
// Biquad filters (RBJ cookbook). Used by the processor and by the EQ display.
// ---------------------------------------------------------------------------
struct BiquadCoef
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
};

namespace dsp_util
{
    constexpr double kPi = 3.14159265358979323846;

    inline BiquadCoef normalise(double b0, double b1, double b2, double a0, double a1, double a2)
    {
        BiquadCoef c;
        c.b0 = b0 / a0;
        c.b1 = b1 / a0;
        c.b2 = b2 / a0;
        c.a1 = a1 / a0;
        c.a2 = a2 / a0;
        return c;
    }

    inline BiquadCoef makePeak(double sr, double f, double dB, double q)
    {
        const double A = std::pow(10.0, dB / 40.0);
        const double w0 = 2.0 * kPi * f / sr;
        const double cw = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * q);
        return normalise(1.0 + alpha * A, -2.0 * cw, 1.0 - alpha * A,
                         1.0 + alpha / A, -2.0 * cw, 1.0 - alpha / A);
    }

    inline BiquadCoef makeHighShelf(double sr, double f, double dB)
    {
        const double A = std::pow(10.0, dB / 40.0);
        const double w0 = 2.0 * kPi * f / sr;
        const double cw = std::cos(w0);
        const double alpha = std::sin(w0) / 2.0 * std::sqrt(2.0);
        const double sA = 2.0 * std::sqrt(A) * alpha;
        return normalise(A * ((A + 1.0) + (A - 1.0) * cw + sA),
                         -2.0 * A * ((A - 1.0) + (A + 1.0) * cw),
                         A * ((A + 1.0) + (A - 1.0) * cw - sA),
                         (A + 1.0) - (A - 1.0) * cw + sA,
                         2.0 * ((A - 1.0) - (A + 1.0) * cw),
                         (A + 1.0) - (A - 1.0) * cw - sA);
    }

    inline BiquadCoef makeHighPass(double sr, double f, double q)
    {
        const double w0 = 2.0 * kPi * f / sr;
        const double cw = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * q);
        return normalise((1.0 + cw) * 0.5, -(1.0 + cw), (1.0 + cw) * 0.5,
                         1.0 + alpha, -2.0 * cw, 1.0 - alpha);
    }

    inline BiquadCoef makeLowPass(double sr, double f, double q)
    {
        const double w0 = 2.0 * kPi * f / sr;
        const double cw = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * q);
        return normalise((1.0 - cw) * 0.5, 1.0 - cw, (1.0 - cw) * 0.5,
                         1.0 + alpha, -2.0 * cw, 1.0 - alpha);
    }

    // Magnitude of the filter at frequency f (Hz).
    inline double magnitude(const BiquadCoef& c, double f, double sr)
    {
        const double w = 2.0 * kPi * f / sr;
        const double cw = std::cos(w), sw = std::sin(w);
        const double c2 = std::cos(2.0 * w), s2 = std::sin(2.0 * w);
        const double nr = c.b0 + c.b1 * cw + c.b2 * c2;
        const double ni = -(c.b1 * sw + c.b2 * s2);
        const double dr = 1.0 + c.a1 * cw + c.a2 * c2;
        const double di = -(c.a1 * sw + c.a2 * s2);
        return std::sqrt((nr * nr + ni * ni) / (dr * dr + di * di + 1.0e-30));
    }
}

struct Biquad
{
    BiquadCoef c;
    double z1 = 0.0, z2 = 0.0;

    float process(float x)
    {
        const double in = (double) x;
        const double y = c.b0 * in + z1;
        z1 = c.b1 * in - c.a1 * y + z2;
        z2 = c.b2 * in - c.a2 * y;
        return (float) y;
    }

    void reset() { z1 = 0.0; z2 = 0.0; }
};

// EQ like the reference: low cut, BODY bell (adjustable frequency), PRESENCE bell (adjustable frequency), AIR shelf.
struct EqSet
{
    BiquadCoef hp, mud, pres, air;
    bool hpOn = false;
    bool mudOn = false, presOn = false, airOn = false;
};

inline EqSet computeEq(double sr, float lowCut, float bodyDb, float presDb, float airDb,
                       float mudF, float presF)
{
    EqSet e;
    e.hpOn = lowCut > 21.0f;
    e.mudOn = std::abs(bodyDb) > 0.02f;
    e.presOn = std::abs(presDb) > 0.02f;
    e.airOn = std::abs(airDb) > 0.02f;
    e.hp = dsp_util::makeHighPass(sr, std::max(20.0f, lowCut), 0.707);
    e.mud = dsp_util::makePeak(sr, mudF, bodyDb, 0.9);
    e.pres = dsp_util::makePeak(sr, presF, presDb, 1.0);
    e.air = dsp_util::makeHighShelf(sr, 10000.0, airDb);
    return e;
}

// ---------------------------------------------------------------------------
// Feedback delay network reverb (8 lines, Hadamard feedback matrix).
// Short lines + little damping = metallic plate; long lines + damping = hall.
// ---------------------------------------------------------------------------
struct FDN8
{
    static constexpr int N = 8;

    DelayBuf line[N];
    float lp[N] = {};
    float hpS[N] = {};
    float hpC = 0.0f;                  // > 0: a gentle low cut inside the loop, so the bass can never build up
    float phase[N] = {};
    float gain[N] = {};
    float lenMs[N] = { 23.1f, 29.9f, 37.3f, 43.1f, 51.7f, 61.3f, 71.9f, 83.9f };

    double sr = 44100.0;
    float scale = 1.0f;
    float targetScale = 1.0f;
    float damp = 0.5f;
    float modDepth = 0.0f;
    float modInc = 0.0f;

    void prepare(double sampleRate, float maxScale)
    {
        sr = sampleRate;
        for (int i = 0; i < N; ++i)
        {
            line[i].prepare((int) (lenMs[i] * 0.001f * (float) sr * maxScale) + 256);
            lp[i] = 0.0f;
            phase[i] = (float) i * 0.131f;
            gain[i] = 0.0f;
        }
        scale = targetScale = 1.0f;
    }

    void clear()
    {
        for (int i = 0; i < N; ++i)
        {
            std::fill(line[i].data.begin(), line[i].data.end(), 0.0f);
            line[i].w = 0;
            lp[i] = 0.0f;
            hpS[i] = 0.0f;
        }
    }

    // Called once per block.
    void setBlock(float t60Seconds, float dampCoef, float scaleTarget, float modDepthSamples, float modIncPerSample)
    {
        targetScale = scaleTarget;
        damp = dampCoef;
        modDepth = modDepthSamples;
        modInc = modIncPerSample;
        const float t60 = std::max(0.05f, t60Seconds);
        for (int i = 0; i < N; ++i)
        {
            const float len = lenMs[i] * 0.001f * (float) sr * targetScale;
            gain[i] = std::pow(10.0f, -3.0f * len / ((float) sr * t60));
        }
    }

    void tick(float inL, float inR, float& outL, float& outR)
    {
        scale += 0.0005f * (targetScale - scale);

        float y[N];
        float a[N];
        for (int i = 0; i < N; ++i)
        {
            phase[i] += modInc * (0.7f + 0.13f * (float) i);
            if (phase[i] >= 1.0f)
                phase[i] -= 1.0f;
            const float d = lenMs[i] * 0.001f * (float) sr * scale
                          + modDepth * std::sin(6.2831853f * phase[i]);
            const float t = line[i].read(d);
            lp[i] += damp * (t - lp[i]);
            float f = lp[i];
            if (hpC > 0.0f)
            {
                hpS[i] += hpC * (f - hpS[i]);
                f -= hpS[i];
            }
            y[i] = f;
            a[i] = f * gain[i];
        }

        // fast Walsh-Hadamard transform (orthogonal mixing, energy preserving)
        for (int len = 1; len < N; len <<= 1)
            for (int i = 0; i < N; i += len * 2)
                for (int j = i; j < i + len; ++j)
                {
                    const float u = a[j];
                    const float v = a[j + len];
                    a[j] = u + v;
                    a[j + len] = u - v;
                }

        const float k = 0.35355339f;
        for (int i = 0; i < N; ++i)
        {
            const float in = ((i & 1) ? inR : inL) * ((i & 2) ? -0.35f : 0.35f);
            line[i].push(in + a[i] * k);
        }

        outL = (y[0] + y[2] + y[4] + y[6]) * 0.45f;
        outR = (y[1] + y[3] + y[5] + y[7]) * 0.45f;
    }
};

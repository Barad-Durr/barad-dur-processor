#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

// PITCH: moves the voice up or down and moves its "throat" (the formants) on its own.
// A phase vocoder: the sound is cut into overlapping frames, every frame is turned into a spectrum,
// the smooth shape of that spectrum (the formants = the size of the throat) is separated from the
// fine comb of harmonics (the pitch). The comb is moved by PITCH, the shape by FORMANT.
// 0 st FORMANT = the throat stays as it was, so a voice pitched down still sounds like the same person
// (just lower); turn FORMANT down and the throat grows (giant), turn it up and it shrinks (small).
template <int NN>
class PitchFormantT
{
public:
    static constexpr int N = NN;
    static constexpr int OS = 8;
    static constexpr int HOP = N / OS;
    static constexpr int kLat = N - 1;

    PitchFormantT()
    {
        pkList.reserve((size_t) (N / 2 + 1));
        hann.resize(N);
        for (int i = 0; i < N; ++i)
            hann[(size_t) i] = 0.5f - 0.5f * std::cos(6.28318530718f * (float) i / (float) N);
        tw.resize(N / 2 * 2);
        for (int i = 0; i < N / 2; ++i)
        {
            tw[(size_t) (2 * i)] = std::cos(-6.28318530718 * i / N);
            tw[(size_t) (2 * i + 1)] = std::sin(-6.28318530718 * i / N);
        }
        rev.resize(N);
        int bits = 0;
        while ((1 << bits) < N) ++bits;
        for (int i = 0; i < N; ++i)
        {
            int r = 0;
            for (int b = 0; b < bits; ++b)
                if (i & (1 << b)) r |= 1 << (bits - 1 - b);
            rev[(size_t) i] = r;
        }
        reset();
    }

    void reset()
    {
        inRing.assign(N, 0.0f);
        outRing.assign(N, 0.0f);
        lastPhase.assign(N / 2 + 1, 0.0f);
        sumPhase.assign(N / 2 + 1, 0.0f);
        T = 0;
        hopCount = 0;
    }

    // pitchSt / formantSt in semitones. Returns the sample that was fed in kLat samples ago, moved.
    float process(float in, float pitchSt, float formantSt)
    {
        inRing[(size_t) (T & (N - 1))] = in;
        if (++hopCount >= HOP)
        {
            hopCount = 0;
            frame(std::pow(2.0f, pitchSt / 12.0f), std::pow(2.0f, formantSt / 12.0f));
        }
        const int o = (int) ((T + 1) & (N - 1));
        const float y = outRing[(size_t) o];
        outRing[(size_t) o] = 0.0f;
        ++T;
        return y;
    }

private:
    std::vector<float> hann, inRing, outRing, lastPhase, sumPhase;
    std::vector<double> tw;
    std::vector<int> rev;
    long long T = 0;
    int hopCount = 0;

    // work buffers (interleaved re, im)
    std::vector<double> bufA = std::vector<double>(2 * N), bufB = std::vector<double>(2 * N);
    std::vector<int> pkList = std::vector<int>(), peakOf = std::vector<int>(N / 2 + 1, 0);
    std::vector<double> peakPh = std::vector<double>(N / 2 + 1, 0.0);
    std::vector<float> mag = std::vector<float>(N / 2 + 1), freq = std::vector<float>(N / 2 + 1),
                       env = std::vector<float>(N / 2 + 1), synW = std::vector<float>(N / 2 + 1),
                       synF = std::vector<float>(N / 2 + 1), white = std::vector<float>(N / 2 + 1), fin = std::vector<float>(N / 2 + 1);

    void fft(std::vector<double>& a, bool inverse)
    {
        for (int i = 0; i < N; ++i)
        {
            const int j = rev[(size_t) i];
            if (j > i)
            {
                std::swap(a[(size_t) (2 * i)], a[(size_t) (2 * j)]);
                std::swap(a[(size_t) (2 * i + 1)], a[(size_t) (2 * j + 1)]);
            }
        }
        for (int len = 2; len <= N; len <<= 1)
        {
            const int half = len / 2, step = N / len;
            for (int i = 0; i < N; i += len)
                for (int k = 0; k < half; ++k)
                {
                    const double wr = tw[(size_t) (2 * k * step)];
                    const double wi = inverse ? -tw[(size_t) (2 * k * step + 1)] : tw[(size_t) (2 * k * step + 1)];
                    const size_t p = (size_t) (2 * (i + k)), q = (size_t) (2 * (i + k + half));
                    const double xr = a[q] * wr - a[q + 1] * wi;
                    const double xi = a[q] * wi + a[q + 1] * wr;
                    a[q] = a[p] - xr;     a[q + 1] = a[p + 1] - xi;
                    a[p] += xr;           a[p + 1] += xi;
                }
        }
    }

    void frame(float P, float F)
    {
        const int half = N / 2;
        // 1. window the last N samples
        for (int n = 0; n < N; ++n)
        {
            bufA[(size_t) (2 * n)] = (double) (inRing[(size_t) ((T - N + 1 + n) & (N - 1))] * hann[(size_t) n]);
            bufA[(size_t) (2 * n + 1)] = 0.0;
        }
        fft(bufA, false);

        const double expct = 6.28318530718 * HOP / N;
        for (int k = 0; k <= half; ++k)
        {
            const double re = bufA[(size_t) (2 * k)], im = bufA[(size_t) (2 * k + 1)];
            mag[(size_t) k] = (float) std::sqrt(re * re + im * im);
            const float ph = (float) std::atan2(im, re);
            double d = (double) ph - (double) lastPhase[(size_t) k] - (double) k * expct;
            lastPhase[(size_t) k] = ph;
            d -= 6.28318530718 * std::floor(d / 6.28318530718 + 0.5);        // wrap to -pi..pi
            freq[(size_t) k] = (float) ((double) k + d * OS / 6.28318530718);
        }

        // 2. spectral envelope (cepstral smoothing of the log magnitude)
        for (int k = 0; k < N; ++k)
        {
            const int kk = k <= half ? k : N - k;
            bufB[(size_t) (2 * k)] = std::log((double) mag[(size_t) kk] + 1.0e-6);
            bufB[(size_t) (2 * k + 1)] = 0.0;
        }
        fft(bufB, true);
        const int Lq = 46;
        for (int q = 0; q < N; ++q)
        {
            const int qq = q <= half ? q : N - q;
            double w = 0.0;
            if (qq < Lq)
                w = 0.5 + 0.5 * std::cos(3.14159265358979 * qq / Lq);
            bufB[(size_t) (2 * q)] *= w / N;
            bufB[(size_t) (2 * q + 1)] = 0.0;
        }
        fft(bufB, false);
        for (int k = 0; k <= half; ++k)
            env[(size_t) k] = (float) std::exp(bufB[(size_t) (2 * k)]);

        // 3. move the fine structure (whitened spectrum) by the pitch ratio
        std::fill(synW.begin(), synW.end(), 0.0f);
        std::fill(synF.begin(), synF.end(), 0.0f);
        for (int k = 0; k <= half; ++k)
            white[(size_t) k] = mag[(size_t) k] / (env[(size_t) k] + 1.0e-9f);
        for (int idx = 0; idx <= half; ++idx)
        {
            const double src = (double) idx / (double) P;               // fractional source bin: the lobes move smoothly
            if (src > (double) half) continue;
            const int k0 = (int) src;
            const float fr = (float) (src - (double) k0);
            const int k1 = std::min(half, k0 + 1);
            synW[(size_t) idx] = white[(size_t) k0] * (1.0f - fr) + white[(size_t) k1] * fr;
            synF[(size_t) idx] = freq[(size_t) std::min(half, (int) std::lround(src))] * P;
        }

        // 4. put the envelope back, moved by the formant ratio
        double eIn = 0.0, eOut = 0.0;
        for (int k = 0; k <= half; ++k)
        {
            eIn += (double) mag[(size_t) k] * mag[(size_t) k];
            const float pos = (float) k / F;
            float e;
            if (pos >= (float) half) e = env[(size_t) half];
            else
            {
                const int i0 = (int) pos;
                const float fr = pos - (float) i0;
                e = env[(size_t) i0] * (1.0f - fr) + env[(size_t) (i0 + 1)] * fr;
            }
            fin[(size_t) k] = synW[(size_t) k] * e;
            eOut += (double) fin[(size_t) k] * fin[(size_t) k];
        }
        // keep the loudness of the frame (moving partials around would otherwise thin it out)
        const float norm = (float) std::sqrt((eIn + 1.0e-12) / (eOut + 1.0e-12));
        // Phases. The partials (peaks of the spectrum) are followed like in a normal phase vocoder; every bin around a
        // peak then keeps its phase relative to that peak ("phase locking"). That keeps each harmonic one clean
        // sine-like line and removes the watery, phasey sound of a plain phase vocoder.
        pkList.clear();
        {
            float mx = 0.0f;
            for (int k = 0; k <= half; ++k) mx = std::max(mx, mag[(size_t) k]);
            for (int k = 2; k <= half - 2; ++k)
            {
                const float m0 = mag[(size_t) k];
                if (m0 > mag[(size_t) k - 1] && m0 >= mag[(size_t) k + 1] && m0 > mag[(size_t) k - 2]
                    && m0 >= mag[(size_t) k + 2] && m0 > 1.0e-3f * mx)
                    pkList.push_back(k);
            }
        }
        if (P < 1.0f) pkList.clear();                 // phase locking only helps when the voice is moved up
        const int nPk = (int) pkList.size();
        if (nPk > 0)
        {
            int cur = 0;
            for (int k = 0; k <= half; ++k)
            {
                while (cur + 1 < nPk && std::abs(k - pkList[(size_t) cur + 1]) < std::abs(k - pkList[(size_t) cur]))
                    ++cur;
                peakOf[(size_t) k] = pkList[(size_t) cur];
            }
            for (int i = 0; i < nPk; ++i)
            {
                const int pk = pkList[(size_t) i];
                const int pOut = std::min(half, (int) std::lround((double) pk * P));
                double tmp = (double) freq[(size_t) pk] * P - (double) pOut;
                tmp = tmp * 6.28318530718 / OS + (double) pOut * expct;
                sumPhase[(size_t) pOut] = (float) std::fmod((double) sumPhase[(size_t) pOut] + tmp, 6.28318530718);
                peakPh[(size_t) pk] = (double) sumPhase[(size_t) pOut];
            }
        }
        for (int k = 0; k <= half; ++k)
        {
            const float m = fin[(size_t) k] * std::min(norm, 8.0f);
            double ph;
            if (nPk > 0)
            {
                const int src = std::min(half, (int) std::lround((double) k / P));
                const int pk = peakOf[(size_t) src];
                ph = peakPh[(size_t) pk] + (double) lastPhase[(size_t) src] - (double) lastPhase[(size_t) pk];
                sumPhase[(size_t) k] = (float) std::fmod(ph, 6.28318530718);
            }
            else
            {
                double tmp = (double) synF[(size_t) k] - (double) k;
                tmp = tmp * 6.28318530718 / OS + (double) k * expct;
                sumPhase[(size_t) k] = (float) std::fmod((double) sumPhase[(size_t) k] + tmp, 6.28318530718);
                ph = (double) sumPhase[(size_t) k];
            }
            bufA[(size_t) (2 * k)] = (double) m * std::cos(ph);
            bufA[(size_t) (2 * k + 1)] = (double) m * std::sin(ph);
        }
        for (int k = half + 1; k < N; ++k)
        {
            bufA[(size_t) (2 * k)] = bufA[(size_t) (2 * (N - k))];
            bufA[(size_t) (2 * k + 1)] = -bufA[(size_t) (2 * (N - k) + 1)];
        }
        bufA[1] = 0.0;
        bufA[(size_t) (2 * half + 1)] = 0.0;
        fft(bufA, true);

        // 5. window again and add to the output (Hann x Hann at 4x overlap sums to 1.5)
        const float sc = 1.0f / ((float) N * (0.375f * OS));
        for (int n = 0; n < N; ++n)
        {
            const size_t slot = (size_t) ((T - N + 1 + n) & (N - 1));
            outRing[slot] += (float) bufA[(size_t) (2 * n)] * hann[(size_t) n] * sc;
        }
    }
};

using PitchFormant = PitchFormantT<2048>;       // best quality (about 43 ms)
using PitchFormantLive = PitchFormantT<512>;    // LIVE recording (about 11 ms)

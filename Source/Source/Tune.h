#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

// Pitch correction ("auto-tune"): finds the pitch of the voice, picks the nearest note of the chosen
// key and scale, and moves the voice to it with a pitch-synchronous overlap-add (PSOLA) shifter.
// It works on the middle (mono) part of the voice and leaves the stereo sides alone.
struct TuneSettings
{
    float retune = 1.0f;     // 0..1, 1 = instant (hard tune)
    float amount = 0.0f;     // 0..1
    int key = 0;             // 0..11 (C..B)
    int scale = 1;           // 0..6
    float humanize = 0.0f;   // 0..1
    float flex = 0.0f;       // 0..1
    float formantSt = 0.0f;  // semitones
    float transSt = 0.0f;    // semitones
};

class TuneEngine
{
public:
    static constexpr int kHistN = 320;
    static constexpr int kHop = 256;

    // for the display (written here, read by the editor)
    std::array<std::atomic<float>, kHistN> histIn {};     // detected note (midi number), 0 = no voice
    std::array<std::atomic<float>, kHistN> histOut {};    // corrected note (midi number), 0 = no voice
    std::atomic<int> histPos { 0 };

    void prepare(double sampleRate)
    {
        fs = (float) sampleRate;
        dec = std::max(1, (int) std::lround(fs / 24000.0f));
        minPeriod = std::max(8, (int) (fs / 900.0f));
        maxPeriod = std::max(minPeriod + 16, (int) (fs / 70.0f));
        kLat = (int) std::ceil(3.2f * (float) maxPeriod) + 64;

        int size = 1;
        while (size < 8 * maxPeriod + 2 * kLat)
            size <<= 1;
        mask = size - 1;
        inL.assign((size_t) size, 0.0f);
        inR.assign((size_t) size, 0.0f);
        inM.assign((size_t) size, 0.0f);
        ola.assign((size_t) size, 0.0f);

        decBuf.assign(4096, 0.0f);
        tmp.assign((size_t) (512 + maxPeriod / dec + 8), 0.0f);
        dn.assign((size_t) (maxPeriod / dec + 8), 1.0f);

        reset();
    }

    int latency() const { return kLat; }

    void reset()
    {
        std::fill(inL.begin(), inL.end(), 0.0f);
        std::fill(inR.begin(), inR.end(), 0.0f);
        std::fill(inM.begin(), inM.end(), 0.0f);
        std::fill(ola.begin(), ola.end(), 0.0f);
        std::fill(decBuf.begin(), decBuf.end(), 0.0f);
        w = 0;
        dw = 0;
        decAcc = 0.0f;
        decCount = 0;
        hopCount = 0;
        psNext = 0.0;
        voiced = false;
        voicedRun = 0;
        unvoicedRun = 0;
        period = fs / 200.0f;
        for (auto& p : periodHist) p = period;
        shiftSm = 0.0f;
        shiftTotal = 0.0f;
        lastTarget = -1;
        wMix = 0.0f;
        wTarget = 0.0f;
        for (auto& v : histIn) v.store(0.0f);
        for (auto& v : histOut) v.store(0.0f);
    }

    // one stereo sample in, one stereo sample out (delayed by latency())
    void process(float& l, float& r, const TuneSettings& s)
    {
        const float m = 0.5f * (l + r);
        const size_t wi = (size_t) (w & (long long) mask);
        inL[wi] = l;
        inR[wi] = r;
        inM[wi] = m;
        ++w;

        decAcc += m;
        if (++decCount >= dec)
        {
            decBuf[(size_t) (dw & 4095)] = decAcc / (float) dec;
            ++dw;
            decAcc = 0.0f;
            decCount = 0;
        }

        if (++hopCount >= kHop)
        {
            hopCount = 0;
            analyse(s);
        }

        const long long rpos = w - 1 - (long long) kLat;
        while (psNext <= (double) rpos + (double) maxPeriod)
            placeGrain(s);

        const size_t ri = (size_t) (rpos & (long long) mask);
        const float wet = ola[ri];
        ola[ri] = 0.0f;
        const float dl = inL[ri], dr = inR[ri];
        const float dm = 0.5f * (dl + dr);

        const float slew = 1.0f / (0.005f * fs);
        wMix += std::max(-slew, std::min(slew, wTarget - wMix));

        l = dl + wMix * (wet - dm);
        r = dr + wMix * (wet - dm);
    }

private:
    float fs = 48000.0f;
    int dec = 2, minPeriod = 53, maxPeriod = 686, kLat = 2300, mask = 16383;

    std::vector<float> inL, inR, inM, ola, decBuf, tmp, dn;
    long long w = 0, dw = 0;
    float decAcc = 0.0f;
    int decCount = 0, hopCount = 0;
    double psNext = 0.0;

    bool voiced = false;
    int voicedRun = 0, unvoicedRun = 0;
    float period = 240.0f;
    float periodHist[3] = { 240.0f, 240.0f, 240.0f };
    float shiftSm = 0.0f, shiftTotal = 0.0f;
    int lastTarget = -1;
    float wMix = 0.0f, wTarget = 0.0f;
    float fmtSt = 0.0f;

public:
    static bool allowed(int pc, int key, int scale)
    {
        static const int masks[7] = {
            0xFFF,                                   // chromatic
            (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11),   // major
            (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),   // minor
            (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 11),   // harmonic minor
            (1 << 0) | (1 << 2) | (1 << 4) | (1 << 7) | (1 << 9),                          // major pentatonic
            (1 << 0) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 10),                         // minor pentatonic
            (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10)    // dorian
        };
        const int rel = ((pc - key) % 12 + 12) % 12;
        return (masks[std::max(0, std::min(6, scale))] >> rel) & 1;
    }

private:
    void analyse(const TuneSettings& s)
    {
        const int N = 512;
        const int maxLag = std::max(8, maxPeriod / dec);
        const int minLag = std::max(2, minPeriod / dec);
        const int total = N + maxLag + 2;

        bool found = false;
        float foundPeriod = period;

        if (dw >= (long long) total && (int) tmp.size() >= total && (int) dn.size() > maxLag + 1)
        {
            for (int i = 0; i < total; ++i)
                tmp[(size_t) i] = decBuf[(size_t) ((dw - total + i) & 4095)];

            float e = 0.0f;
            for (int i = total - N; i < total; ++i)
                e += tmp[(size_t) i] * tmp[(size_t) i];
            e /= (float) N;

            if (e > 1.0e-6f)
            {
                float run = 0.0f;
                dn[0] = 1.0f;
                for (int tau = 1; tau <= maxLag; ++tau)
                {
                    const float* a = tmp.data();
                    const float* b = tmp.data() + tau;
                    float sum = 0.0f;
                    for (int j = 0; j < N; ++j)
                    {
                        const float d = a[j] - b[j];
                        sum += d * d;
                    }
                    run += sum;
                    dn[(size_t) tau] = run > 1.0e-12f ? sum * (float) tau / run : 1.0f;
                }

                int best = -1;
                for (int tau = minLag; tau < maxLag; ++tau)
                {
                    if (dn[(size_t) tau] < 0.15f)
                    {
                        while (tau + 1 < maxLag && dn[(size_t) tau + 1] < dn[(size_t) tau])
                            ++tau;
                        best = tau;
                        break;
                    }
                }
                if (best < 0)
                {
                    float mn = 1.0e9f;
                    int bi = -1;
                    for (int tau = minLag; tau < maxLag; ++tau)
                        if (dn[(size_t) tau] < mn) { mn = dn[(size_t) tau]; bi = tau; }
                    if (mn < 0.35f)
                        best = bi;
                }

                if (best >= 1 && best + 1 <= maxLag)
                {
                    const float a = dn[(size_t) best - 1], b = dn[(size_t) best], c = dn[(size_t) best + 1];
                    const float den = a - 2.0f * b + c;
                    const float delta = std::abs(den) > 1.0e-9f ? 0.5f * (a - c) / den : 0.0f;
                    foundPeriod = ((float) best + std::max(-1.0f, std::min(1.0f, delta))) * (float) dec;
                    found = true;
                }
            }
        }

        if (found)
        {
            ++voicedRun;
            unvoicedRun = 0;
            periodHist[0] = periodHist[1];
            periodHist[1] = periodHist[2];
            periodHist[2] = foundPeriod;
            const float a = periodHist[0], b = periodHist[1], c = periodHist[2];
            period = std::max(std::min(a, b), std::min(std::max(a, b), c));   // median of three
            period = std::max((float) minPeriod, std::min((float) maxPeriod, period));
        }
        else
        {
            ++unvoicedRun;
            voicedRun = 0;
        }

        const bool wasVoiced = voiced;
        if (!voiced && voicedRun >= 2)
            voiced = true;
        if (voiced && unvoicedRun >= 3)
            voiced = false;

        float midiIn = 0.0f, midiOut = 0.0f;
        if (voiced)
        {
            const float f0 = fs / period;
            const float midi = 69.0f + 12.0f * std::log2(f0 / 440.0f);

            // nearest allowed note, with a little stickiness so it does not flicker between two notes
            int cand = (int) std::lround(midi);
            float bestDist = 1.0e9f;
            for (int n = (int) std::lround(midi) - 7; n <= (int) std::lround(midi) + 7; ++n)
            {
                if (!allowed(((n % 12) + 12) % 12, s.key, s.scale))
                    continue;
                const float d = std::abs((float) n - midi);
                if (d < bestDist) { bestDist = d; cand = n; }
            }
            int target = cand;
            if (lastTarget >= 0 && wasVoiced && allowed(((lastTarget % 12) + 12) % 12, s.key, s.scale)
                && std::abs((float) lastTarget - midi) < bestDist + 0.2f)
                target = lastTarget;
            lastTarget = target;

            const float tol = s.flex * 0.5f;
            const float dev = (float) target - midi;
            const float devFlex = dev - std::max(-tol, std::min(tol, dev));
            const float wanted = devFlex * s.amount;

            float tauRet = (1.0f - s.retune);
            tauRet = tauRet * tauRet * 0.35f + s.humanize * 0.15f;
            const float dt = (float) kHop / fs;
            const float alpha = tauRet < 1.0e-4f ? 1.0f : 1.0f - std::exp(-dt / tauRet);

            if (!wasVoiced)
                shiftSm = wanted;
            else
                shiftSm += (wanted - shiftSm) * alpha;

            shiftTotal = shiftSm + s.transSt;
            midiIn = midi;
            midiOut = midi + shiftTotal;
        }
        else
        {
            lastTarget = -1;
            shiftTotal = 0.0f;
        }

        fmtSt = std::max(-8.0f, std::min(8.0f, s.formantSt));
        const bool needShift = voiced && (std::abs(shiftTotal) > 0.02f || std::abs(fmtSt) > 0.05f);
        wTarget = needShift ? 1.0f : 0.0f;

        const int hp = histPos.load();
        histIn[(size_t) hp].store(midiIn);
        histOut[(size_t) hp].store(midiOut);
        histPos.store((hp + 1) % kHistN);
    }

    void placeGrain(const TuneSettings&)
    {
        const bool shifting = voiced && (std::abs(shiftTotal) > 0.02f || std::abs(fmtSt) > 0.05f);
        const float ratio = voiced ? std::pow(2.0f, shiftTotal / 12.0f) : 1.0f;
        const float fr = voiced ? std::pow(2.0f, fmtSt / 12.0f) : 1.0f;
        float tin = voiced ? period : 0.008f * fs;
        tin = std::max((float) minPeriod, std::min((float) maxPeriod, tin));
        const float tout = std::max(tin * 0.25f, std::min(tin * 4.0f, tin / ratio));

        const double t = psNext;
        long long c = (long long) std::llround(t);
        if (shifting)
        {
            const long long lo = (long long) std::floor(t - 0.5 * tin);
            const long long hi = (long long) std::ceil(t + 0.5 * tin);
            float bestV = -1.0e9f;
            for (long long k = lo; k <= hi; ++k)
            {
                const float v = inM[(size_t) ((k - 1) & (long long) mask)]
                              + 2.0f * inM[(size_t) (k & (long long) mask)]
                              + inM[(size_t) ((k + 1) & (long long) mask)];
                if (v > bestV) { bestV = v; c = k; }
            }
        }

        const int h = (int) std::ceil(tin);
        const long long psInt = (long long) std::llround(t);
        const double frac = (double) psInt - t;
        const float gain = tout / tin;
        const long long newest = w - 2;

        for (int o = -h; o <= h; ++o)
        {
            const float u = (float) o + (float) frac;
            if (std::abs(u) >= (float) h)
                continue;
            const float win = 0.5f + 0.5f * std::cos(3.14159265f * u / (float) h);
            const double src = (double) c + (double) u * (double) fr;
            long long i0 = (long long) std::floor(src);
            const float f = (float) (src - (double) i0);
            if (i0 > newest) { i0 = newest; }
            const float a = inM[(size_t) (i0 & (long long) mask)];
            const float b = inM[(size_t) ((i0 + 1) & (long long) mask)];
            ola[(size_t) ((psInt + o) & (long long) mask)] += (a + (b - a) * f) * win * gain;
        }

        psNext += (double) tout;
    }
};

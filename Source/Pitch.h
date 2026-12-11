#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

// PITCH: moves the voice up or down and moves its "throat" (the formants) on its own.
//
// How it works (pitch-synchronous overlap-add, the way good voice shifters do it):
//  1. The voice is followed period by period: the pitch is measured, and a mark is put on every period of the wave.
//  2. The voice is cut into small windowed pieces (one piece = about one period, centred on a mark).
//  3. The pieces are laid down again, closer together (higher pitch) or further apart (lower pitch).
//  4. FORMANT: every piece is read faster or slower before it is laid down. That moves the "size of the throat"
//     (the formants) without touching the pitch.
// A piece is never stretched in time, so the voice stays a real voice: no phasey, watery sound. Parts of the sound
// that are not voiced (breath, "s", "t") are passed through untouched.
class PsolaShifter
{
public:
    void prepare(double sampleRate)
    {
        fs = (float) sampleRate;
        dec = std::max(1, (int) std::lround(fs / 24000.0f));
        minPeriod = std::max(16, (int) (fs / 700.0f));
        live = false;
        setDims();
        const int size = 16384;
        mask = size - 1;
        inL.assign((size_t) size, 0.0f);
        inR.assign((size_t) size, 0.0f);
        inM.assign((size_t) size, 0.0f);
        lpM.assign((size_t) size, 0.0f);
        outL.assign((size_t) size, 0.0f);
        outR.assign((size_t) size, 0.0f);
        wsum.assign((size_t) size, 0.0f);
        decBuf.assign(4096, 0.0f);
        tmp.assign((size_t) (kN + maxPeriod / dec + 16), 0.0f);
        dn.assign((size_t) (maxPeriod / dec + 16), 1.0f);
        lpA = 1.0f - std::exp(-6.28318531f * 1100.0f / fs);
        reset();
    }

    int latency() const { return kLat; }

    // LIVE (for recording): shorter pieces and a higher lowest pitch = less delay, a little less smooth
    void setLive(bool on)
    {
        if (on == live) return;
        live = on;
        setDims();
        reset();
    }

    void reset()
    {
        std::fill(inL.begin(), inL.end(), 0.0f);
        std::fill(inR.begin(), inR.end(), 0.0f);
        std::fill(inM.begin(), inM.end(), 0.0f);
        std::fill(lpM.begin(), lpM.end(), 0.0f);
        std::fill(outL.begin(), outL.end(), 0.0f);
        std::fill(outR.begin(), outR.end(), 0.0f);
        std::fill(wsum.begin(), wsum.end(), 0.0f);
        std::fill(decBuf.begin(), decBuf.end(), 0.0f);
        w = 0; dw = 0; decAcc = 0.0f; decCount = 0; hopCount = 0;
        lp1 = lp2 = 0.0f;
        voiced = false; voicedRun = 0; unvoicedRun = 0;
        period = fs / 200.0f;
        for (auto& p : periodHist) p = period;
        infoPos = 0; infoCount = 0;
        nMarks = 0; markHead = 0; markChainOk = false;
        nextS = 0.0;
        nextSInit = false;
    }

    // one stereo sample in, one out (delayed by latency())
    void process(float& l, float& r, float pitchSt, float formantSt)
    {
        const float m = 0.5f * (l + r);
        const size_t wi = (size_t) (w & (long long) mask);
        inL[wi] = l;
        inR[wi] = r;
        inM[wi] = m;
        lp1 += (m - lp1) * lpA;
        lp2 += (lp1 - lp2) * lpA;
        lpM[wi] = lp2;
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
            analyse();
        }

        const long long tp = w - 1 - (long long) kLat;       // the output time that is read now
        if (!nextSInit)
        {
            nextS = (double) std::max<long long>(0, tp);
            nextSInit = true;
        }
        if (tp >= 0)
        {
            const double ahead = (double) woMaxNow;
            int guard = 0;
            while (nextS - ahead <= (double) tp && guard++ < 64)
                placeGrain(pitchSt, formantSt);

            const size_t ri = (size_t) (tp & (long long) mask);
            const float g = wsum[ri];
            const float dl = inL[ri], dr = inR[ri];
            // where the pieces do not cover the time completely, a bit of the untouched voice fills the hole
            const float fill = std::max(0.0f, 0.6f - g);
            const float inv = 1.0f / std::max(g, 0.6f);
            l = (outL[ri] + dl * fill) * inv;
            r = (outR[ri] + dr * fill) * inv;
            outL[ri] = outR[ri] = wsum[ri] = 0.0f;
        }
        else
        {
            l = 0.0f; r = 0.0f;
        }
    }

private:
    static constexpr int kN = 400;
    static constexpr int kHop = 240;

    struct Info { long long tc = 0; bool voiced = false; float period = 240.0f; };
    struct Mark { double pos = 0.0; };

    float fs = 48000.0f;
    bool live = false;
    int dec = 2, minPeriod = 68, maxPeriod = 600, kLat = 2000, mask = 16383;
    float capMul = 1.3f;
    int woMaxNow = 700;

    std::vector<float> inL, inR, inM, lpM, outL, outR, wsum, decBuf, tmp, dn;
    long long w = 0, dw = 0;
    float decAcc = 0.0f, lp1 = 0.0f, lp2 = 0.0f, lpA = 0.1f;
    int decCount = 0, hopCount = 0;

    bool voiced = false;
    int voicedRun = 0, unvoicedRun = 0;
    float period = 240.0f;
    float periodHist[3] = { 240.0f, 240.0f, 240.0f };
    std::array<Info, 256> infoRing {};
    int infoPos = 0, infoCount = 0;

    std::array<Mark, 128> marks {};
    int nMarks = 0, markHead = 0;
    bool markChainOk = false;
    double nextS = 0.0;
    bool nextSInit = false;

    void setDims()
    {
        maxPeriod = std::max(minPeriod + 16, (int) (fs / (live ? 130.0f : 85.0f)));
        capMul = live ? 1.0f : 1.3f;
        woMaxNow = (int) std::ceil(capMul * (float) maxPeriod) + 2;
        // the output must be read late enough that every piece that touches it has been laid down:
        // piece reach + input reach + distance to the nearest mark + search margin
        kLat = (int) std::ceil((2.0f * capMul + 0.5f + 0.35f) * (float) maxPeriod) + 40;
    }

    // ---------- pitch analysis (same idea as the tuner: difference function on a decimated copy) ----------
    void analyse()
    {
        const int N = kN;
        const int maxLag = std::max(8, maxPeriod / dec);
        const int minLag = std::max(2, minPeriod / dec);
        const int total = N + maxLag + 2;
        bool found = false;
        float foundPeriod = period;
        float centreBack = (float) (total / 2 * dec);

        if (dw >= (long long) total)
        {
            for (int i = 0; i < total; ++i)
                tmp[(size_t) i] = decBuf[(size_t) ((dw - total + i) & 4095)];
            float e = 0.0f;
            for (int i = total - N; i < total; ++i) e += tmp[(size_t) i] * tmp[(size_t) i];
            e /= (float) N;
            if (e > 1.0e-7f)
            {
                float run = 0.0f;
                dn[0] = 1.0f;
                for (int tau = 1; tau <= maxLag; ++tau)
                {
                    float sum = 0.0f;
                    const float* a = tmp.data();
                    const float* b = tmp.data() + tau;
                    for (int j = 0; j < N; ++j) { const float d = a[j] - b[j]; sum += d * d; }
                    run += sum;
                    dn[(size_t) tau] = run > 1.0e-12f ? sum * (float) tau / run : 1.0f;
                }
                int best = -1;
                for (int tau = minLag; tau < maxLag; ++tau)
                    if (dn[(size_t) tau] < 0.15f)
                    {
                        while (tau + 1 < maxLag && dn[(size_t) tau + 1] < dn[(size_t) tau]) ++tau;
                        best = tau;
                        break;
                    }
                if (best < 0)
                {
                    float mn = 1.0e9f; int bi = -1;
                    for (int tau = minLag; tau < maxLag; ++tau)
                        if (dn[(size_t) tau] < mn) { mn = dn[(size_t) tau]; bi = tau; }
                    if (mn < 0.35f) best = bi;
                }
                if (best >= 0 && voicedRun > 0)
                {
                    const float prevLag = period / (float) dec;
                    if (std::abs(std::log2((float) best / prevLag)) > 0.35f)
                    {
                        const int lo = std::max(minLag, (int) (prevLag * 0.9f));
                        const int hi = std::min(maxLag - 1, (int) (prevLag * 1.1f) + 1);
                        int bi = -1; float mn = 1.0e9f;
                        for (int tau = lo; tau <= hi; ++tau)
                            if (dn[(size_t) tau] < mn) { mn = dn[(size_t) tau]; bi = tau; }
                        if (bi > 0 && mn < 0.25f) best = bi;
                    }
                }
                if (best >= 1 && best + 1 <= maxLag)
                {
                    const float a = dn[(size_t) best - 1], b = dn[(size_t) best], c = dn[(size_t) best + 1];
                    const float den = a - 2.0f * b + c;
                    const float delta = std::abs(den) > 1.0e-9f ? 0.5f * (a - c) / den : 0.0f;
                    foundPeriod = ((float) best + std::max(-1.0f, std::min(1.0f, delta))) * (float) dec;
                    centreBack = (float) (total - (N + best) / 2) * (float) dec;
                    found = true;
                }
            }
        }

        if (found)
        {
            ++voicedRun; unvoicedRun = 0;
            periodHist[0] = periodHist[1]; periodHist[1] = periodHist[2]; periodHist[2] = foundPeriod;
            const float a = periodHist[0], b = periodHist[1], c = periodHist[2];
            period = std::max(std::min(a, b), std::min(std::max(a, b), c));
            period = std::max((float) minPeriod, std::min((float) maxPeriod, period));
        }
        else { ++unvoicedRun; voicedRun = 0; }

        if (!voiced && voicedRun >= 2) voiced = true;
        if (voiced && unvoicedRun >= 3) voiced = false;

        Info inf;
        inf.tc = w - 1 - (long long) centreBack;
        inf.voiced = voiced;
        inf.period = period;
        infoRing[(size_t) (infoPos & 255)] = inf;
        ++infoPos;
        infoCount = std::min(infoCount + 1, 256);
    }

    Info infoAt(double t) const
    {
        if (infoCount == 0) return Info();
        const int n = std::min(infoCount, 256);
        Info e = infoRing[(size_t) ((infoPos - 1) & 255)];
        for (int i = 0; i < n; ++i)
        {
            e = infoRing[(size_t) ((infoPos - 1 - i) & 255)];
            if ((double) e.tc <= t) return e;
        }
        return e;
    }

    // ---------- reading the input ----------
    float lpAt(double p) const
    {
        const long long i0 = (long long) std::floor(p);
        const float f = (float) (p - (double) i0);
        const float a = lpM[(size_t) (i0 & (long long) mask)];
        const float b = lpM[(size_t) ((i0 + 1) & (long long) mask)];
        return a + (b - a) * f;
    }

    static float cubic(const std::vector<float>& buf, long long mask, double p)
    {
        const long long i0 = (long long) std::floor(p);
        const float f = (float) (p - (double) i0);
        const float y0 = buf[(size_t) ((i0 - 1) & mask)];
        const float y1 = buf[(size_t) (i0 & mask)];
        const float y2 = buf[(size_t) ((i0 + 1) & mask)];
        const float y3 = buf[(size_t) ((i0 + 2) & mask)];
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

    // ---------- marks: one per period, all at the same point of the wave ----------
    void pushMark(double pos)
    {
        markHead = (markHead + 1) % (int) marks.size();
        marks[(size_t) markHead].pos = pos;
        nMarks = std::min(nMarks + 1, (int) marks.size());
    }

    double lastMark() const { return marks[(size_t) markHead].pos; }

    // make marks until there is one that reaches `upTo`
    void ensureMarks(double upTo)
    {
        int guard = 0;
        while ((nMarks == 0 || lastMark() < upTo) && guard++ < 48)
        {
            const double limit = (double) (w - 1) - (double) maxPeriod * 0.6;      // never look further than the input we have
            if (nMarks == 0 || !markChainOk)
            {
                // start a new chain: the highest point of the (low-passed) wave in the next period
                const double from = nMarks == 0 ? std::max(upTo - 2.0 * (double) maxPeriod, 0.0) : lastMark() + 1.0;
                const Info inf = infoAt(from);
                const float T = inf.period;
                if (from + (double) T > limit) return;
                double bestP = from; float bestV = -1.0e9f;
                for (int k = 0; k < (int) T; ++k)
                {
                    const float v = lpAt(from + (double) k);
                    if (v > bestV) { bestV = v; bestP = from + (double) k; }
                }
                pushMark(bestP);
                markChainOk = true;
                continue;
            }
            const double prev = lastMark();
            const Info inf = infoAt(prev);
            if (!inf.voiced)
            {
                markChainOk = false;
                pushMark(prev + 0.006 * (double) fs);       // a placeholder so the time keeps moving
                continue;
            }
            const float T = inf.period;
            const double cand = prev + (double) T;
            if (cand + 0.3 * (double) T + (double) T * 0.5 > limit) return;
            // fine adjustment: the new piece should look like the previous one
            const int half = std::max(8, (int) (T * 0.5f));
            const int Wd = std::max(3, (int) (T * 0.2f));
            float bestScore = -1.0e9f; int bestD = 0;
            std::array<float, 512> sc {};
            const int nsc = std::min(2 * Wd + 1, 512);
            for (int d = -Wd; d <= Wd && d + Wd < nsc; ++d)
            {
                float dot = 0.0f, e1 = 1.0e-9f, e2 = 1.0e-9f;
                for (int j = -half; j < half; j += 2)
                {
                    const float a = lpAt(prev + (double) j);
                    const float b = lpAt(cand + (double) d + (double) j);
                    dot += a * b; e1 += a * a; e2 += b * b;
                }
                const float s = dot / std::sqrt(e1 * e2) - 0.02f * (float) std::abs(d) / (float) Wd;
                sc[(size_t) (d + Wd)] = s;
                if (s > bestScore) { bestScore = s; bestD = d; }
            }
            double frac = 0.0;
            if (bestD > -Wd && bestD < Wd)
            {
                const float a = sc[(size_t) (bestD - 1 + Wd)], b = sc[(size_t) (bestD + Wd)], c = sc[(size_t) (bestD + 1 + Wd)];
                const float den = a - 2.0f * b + c;
                if (std::abs(den) > 1.0e-9f) frac = std::max(-0.5, std::min(0.5, (double) (0.5f * (a - c) / den)));
            }
            pushMark(cand + (double) bestD + frac);
        }
    }

    // the mark nearest to time t (or t itself if there is none)
    double nearestMark(double t, bool& ok) const
    {
        ok = false;
        double best = t, bd = 1.0e12;
        for (int i = 0; i < nMarks; ++i)
        {
            const double p = marks[(size_t) ((markHead - i + (int) marks.size()) % (int) marks.size())].pos;
            const double d = std::abs(p - t);
            if (d < bd) { bd = d; best = p; ok = true; }
            if (p < t - 2.0 * (double) maxPeriod) break;
        }
        return best;
    }

    // ---------- one piece ----------
    void placeGrain(float pitchSt, float formantSt)
    {
        const double sj = nextS;
        const Info inf = infoAt(sj);
        const bool vc = inf.voiced;
        const float Tin = vc ? inf.period : 0.006f * fs;
        const float Pr = vc ? std::pow(2.0f, pitchSt / 12.0f) : 1.0f;
        const float Fr = vc ? std::pow(2.0f, formantSt / 12.0f) : 1.0f;
        const float Tout = Tin / Pr;

        double c = sj;                 // centre of the piece in the input
        if (vc)
        {
            ensureMarks(sj + (double) Tin);
            bool ok = false;
            const double mk = nearestMark(sj, ok);
            if (ok && std::abs(mk - sj) < (double) Tin * 1.2) c = mk;
        }

        // length of the piece: long enough to overlap the next one, never longer than the cap
        float Wo = std::max(Tout, Tin / Fr);
        Wo = std::min(Wo, capMul * Tin);
        if (Wo * Fr > capMul * Tin) Wo = capMul * Tin / Fr;
        Wo = std::max(Wo, 4.0f);

        const long long oc = (long long) std::llround(sj);
        const double fracOff = sj - (double) oc;
        const int n0 = (int) std::ceil(Wo);
        for (int n = -n0; n <= n0; ++n)
        {
            const float u = (float) n / Wo;
            if (u <= -1.0f || u >= 1.0f) continue;
            const float win = 0.5f + 0.5f * std::cos(3.14159265f * u);
            const double x = c + ((double) n - fracOff) * (double) Fr;
            const size_t oi = (size_t) ((oc + n) & (long long) mask);
            outL[oi] += win * cubic(inL, (long long) mask, x);
            outR[oi] += win * cubic(inR, (long long) mask, x);
            wsum[oi] += win;
        }
        nextS += (double) std::max(8.0f, Tout);
    }
};

using PitchFormant = PsolaShifter;

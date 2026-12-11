#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

// Pitch correction ("auto-tune"): finds the pitch of the voice, picks the nearest note of the chosen
// key and scale, and moves the voice to it. The mover is a resampling shifter whose overlapping grains
// are lined up by waveform matching (WSOLA), so a wrong pitch estimate cannot make the voice rough, and
// when no shift is needed the voice passes through untouched. It works on the middle (mono) part of
// the voice and leaves the stereo sides alone.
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
        live = false;
        setDims();

        // the buffers are made for the larger (normal) mode, the LIVE mode only uses less of them
        int size = 1;
        while (size < 2 * kLat + 4 * H)
            size <<= 1;
        mask = size - 1;
        inL.assign((size_t) size, 0.0f);
        inR.assign((size_t) size, 0.0f);
        inM.assign((size_t) size, 0.0f);
        xl.assign((size_t) size, 0.0f);
        ola.assign((size_t) size, 0.0f);
        decBuf.assign(4096, 0.0f);
        setArrays();

        lpA = 1.0f - std::exp(-6.28318531f * 1200.0f / fs);
        reset();
    }

    int latency() const { return kLat; }

    // LIVE (for recording): shorter windows and a higher lowest pitch = about half the delay, a little less smooth.
    // Only uses memory that prepare() already made, so it is safe to call while playing.
    void setLive(bool on)
    {
        if (on == live)
            return;
        live = on;
        setDims();
        setArrays();
        reset();
    }

    void setDims()
    {
        maxPeriod = std::max(minPeriod + 16, (int) (fs / (live ? 110.0f : 75.0f)));
        H = std::max(64, (int) std::lround((live ? 0.0045f : 0.012f) * fs));
        H += H & 1;
        maxW = std::max(16, (int) (0.3f * (float) maxPeriod) + 8);
        kLat = maxPeriod + maxW + (int) std::ceil(2.0f * (float) H * kMaxRatio) + 32;
    }

    void setArrays()
    {
        win.assign((size_t) (2 * H), 0.0f);
        for (int j = 0; j < 2 * H; ++j)
            win[(size_t) j] = 0.5f - 0.5f * std::cos(6.28318531f * (float) j / (float) (2 * H));
        tmpl.assign((size_t) (H / 2 + 2), 0.0f);
        scoreBuf.assign((size_t) (2 * maxW + 8), 0.0f);
        cumNew.assign((size_t) (2 * H + 2), 0.0);
        cumPrev.assign((size_t) (2 * H + 2), 0.0);
        tmp.assign((size_t) (kN + maxPeriod / dec + 16), 0.0f);
        dn.assign((size_t) (maxPeriod / dec + 16), 1.0f);
    }

    void reset()
    {
        std::fill(inL.begin(), inL.end(), 0.0f);
        std::fill(inR.begin(), inR.end(), 0.0f);
        std::fill(inM.begin(), inM.end(), 0.0f);
        std::fill(xl.begin(), xl.end(), 0.0f);
        std::fill(ola.begin(), ola.end(), 0.0f);
        std::fill(decBuf.begin(), decBuf.end(), 0.0f);
        w = 0;
        dw = 0;
        decAcc = 0.0f;
        decCount = 0;
        hopCount = 0;
        lp1 = lp2 = 0.0f;
        nextGrain = 0;
        haveGrain = false;
        sPrev = 0.0;
        alphaPrev = 1.0f;
        voiced = false;
        voicedRun = 0;
        unvoicedRun = 0;
        period = fs / 200.0f;
        for (auto& p : periodHist) p = period;
        shiftSm = 0.0f;
        shiftTotal = 0.0f;
        lastTarget = -1;
        infoCount = 0;
        infoPos = 0;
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
        lp1 += (m - lp1) * lpA;
        lp2 += (lp1 - lp2) * lpA;
        xl[wi] = lp2;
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
        while (nextGrain <= rpos)
            placeGrain();

        const size_t ri = (size_t) (rpos & (long long) mask);
        const float wet = ola[ri];
        ola[ri] = 0.0f;
        const float dl = inL[ri], dr = inR[ri];
        const float dm = 0.5f * (dl + dr);

        l = dl + (wet - dm);
        r = dr + (wet - dm);
    }

private:
    static constexpr int kN = 400;                 // pitch detector window (at the decimated rate)
    static constexpr float kMaxRatio = 1.28f;      // never move more than about 4 semitones

    struct Info { long long tc = 0; bool voiced = false; float shift = 0.0f; float period = 240.0f; };

    float fs = 48000.0f;
    bool live = false;
    int dec = 2, minPeriod = 53, maxPeriod = 640, kLat = 2400, mask = 16383, H = 576, maxW = 200;

    std::vector<float> inL, inR, inM, xl, ola, win, tmpl, decBuf, tmp, dn;
    long long w = 0, dw = 0;
    float decAcc = 0.0f, lp1 = 0.0f, lp2 = 0.0f, lpA = 0.1f;
    int decCount = 0, hopCount = 0;

    long long nextGrain = 0;
    bool haveGrain = false;
    double sPrev = 0.0;
    float alphaPrev = 1.0f;

    bool voiced = false;
    int voicedRun = 0, unvoicedRun = 0;
    float period = 240.0f;
    float periodHist[3] = { 240.0f, 240.0f, 240.0f };
    float shiftSm = 0.0f, shiftTotal = 0.0f, midiPrevRaw = 60.0f, slopeSm = 0.0f;
    int lastTarget = -1;

    std::array<Info, 256> infoRing {};
    int infoPos = 0, infoCount = 0;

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
    Info lookup(long long t) const
    {
        if (infoCount == 0)
            return Info();
        const int n = std::min(infoCount, (int) infoRing.size());
        Info e = infoRing[(size_t) ((infoPos - 1) & 255)];
        for (int i = 0; i < n; ++i)
        {
            e = infoRing[(size_t) ((infoPos - 1 - i) & 255)];
            if (e.tc <= t)
                return e;
        }
        return e;
    }

    void analyse(const TuneSettings& s)
    {
        const int N = kN;
        const int maxLag = std::max(8, maxPeriod / dec);
        const int minLag = std::max(2, minPeriod / dec);
        const int total = N + maxLag + 2;

        bool found = false;
        float foundPeriod = period;
        float centreBack = (float) (total / 2 * dec);

        if (dw >= (long long) total && (int) tmp.size() >= total && (int) dn.size() > maxLag + 1)
        {
            for (int i = 0; i < total; ++i)
                tmp[(size_t) i] = decBuf[(size_t) ((dw - total + i) & 4095)];

            float e = 0.0f;
            for (int i = total - N; i < total; ++i)
                e += tmp[(size_t) i] * tmp[(size_t) i];
            e /= (float) N;

            if (e > 1.0e-7f)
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

                // stay with the pitch we already follow when the detector jumps an octave
                if (best >= 0 && voicedRun > 0)
                {
                    const float prevLag = period / (float) dec;
                    if (std::abs(std::log2((float) best / prevLag)) > 0.35f)
                    {
                        const int lo = std::max(minLag, (int) (prevLag * 0.9f));
                        const int hi = std::min(maxLag - 1, (int) (prevLag * 1.1f) + 1);
                        int bi = -1;
                        float mn = 1.0e9f;
                        for (int tau = lo; tau <= hi; ++tau)
                            if (dn[(size_t) tau] < mn) { mn = dn[(size_t) tau]; bi = tau; }
                        if (bi > 0 && mn < 0.25f)
                            best = bi;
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
        const bool wasVoicedPrev = wasVoiced;
        if (!voiced && voicedRun >= 2)
            voiced = true;
        if (voiced && unvoicedRun >= 3)
            voiced = false;

        float midiIn = 0.0f, midiOut = 0.0f;
        if (voiced)
        {
            const float f0 = fs / period;
            const float midiRaw = 69.0f + 12.0f * std::log2(f0 / 440.0f);
            // The correction always arrives a little late, so on a vibrato it would trail behind the voice.
            // The pitch is therefore extrapolated slightly along its (smoothed) slope: the vibrato is flattened
            // properly, with no wobble left over, and the smoothing of the slope keeps the reading calm.
            if (wasVoicedPrev) slopeSm += ((midiRaw - midiPrevRaw) - slopeSm) * 0.5f;
            else slopeSm = 0.0f;
            midiPrevRaw = midiRaw;
            const float midi = midiRaw + 1.2f * slopeSm;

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
            // a stronger feel: the AMOUNT knob reaches nearly full correction well before the end
            const float amtEff = 1.0f - std::pow(1.0f - std::max(0.0f, std::min(1.0f, s.amount)), 2.5f);
            const float wanted = devFlex * amtEff;

            // SPEED: left = slow and natural (about 60 ms), the middle already follows the vibrato, right = instant
            float tauRet = (1.0f - s.retune);
            tauRet = tauRet * tauRet * tauRet * 0.048f + s.humanize * 0.15f;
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

        Info inf;
        inf.tc = w - 1 - (long long) centreBack;
        inf.voiced = voiced;
        inf.shift = shiftTotal;
        inf.period = period;
        infoRing[(size_t) (infoPos & 255)] = inf;
        ++infoPos;
        infoCount = std::min(infoCount + 1, 256);

        const int hp = histPos.load();
        histIn[(size_t) hp].store(midiIn);
        histOut[(size_t) hp].store(midiOut);
        histPos.store((hp + 1) % kHistN);
    }

    float xlAt(double p) const
    {
        const long long i0 = (long long) std::floor(p);
        const float f = (float) (p - (double) i0);
        const float a = xl[(size_t) (i0 & (long long) mask)];
        const float b = xl[(size_t) ((i0 + 1) & (long long) mask)];
        return a + (b - a) * f;
    }

    float inAt(double p) const
    {
        const long long i0 = (long long) std::floor(p);
        const float f = (float) (p - (double) i0);
        const float y0 = inM[(size_t) ((i0 - 1) & (long long) mask)];
        const float y1 = inM[(size_t) (i0 & (long long) mask)];
        const float y2 = inM[(size_t) ((i0 + 1) & (long long) mask)];
        const float y3 = inM[(size_t) ((i0 + 2) & (long long) mask)];
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

    // The pitch change (in semitones) at output time t. It is a smooth curve: between two analysis frames the value
    // slides, so a jump from one note to the next is a quick glide of a few milliseconds and not a hard step.
    float shiftAt(long long t) const
    {
        if (infoCount == 0)
            return 0.0f;
        const int n = std::min(infoCount, (int) infoRing.size());
        Info e1 = infoRing[(size_t) ((infoPos - 1) & 255)];
        for (int i = 0; i < n; ++i)
        {
            const Info e0 = infoRing[(size_t) ((infoPos - 1 - i) & 255)];
            if (e0.tc <= t)
            {
                const float s0 = e0.voiced ? e0.shift : 0.0f;
                if (i == 0)
                    return s0;
                const float s1 = e1.voiced ? e1.shift : 0.0f;
                const float span = (float) std::max<long long>(1, e1.tc - e0.tc);
                const float f = std::max(0.0f, std::min(1.0f, (float) (t - e0.tc) / span));
                return s0 + (s1 - s0) * f;
            }
            e1 = e0;
        }
        return 0.0f;
    }

    // Read positions of a grain: cum[j] = how far the read position has moved after j output samples.
    // Two overlapping grains follow the same pitch curve, so in the overlap they carry the same waveform.
    void buildCurve(long long gk, std::vector<double>& cum)
    {
        const int len = 2 * H;
        const int step = 16;
        double acc = 0.0;
        float a0 = alphaFromShift(shiftAt(gk));
        cum[0] = 0.0;
        for (int j = 0; j < len; j += step)
        {
            const float a1 = alphaFromShift(shiftAt(gk + j + step));
            for (int k = 0; k < step && j + k < len; ++k)
            {
                const float f = (float) k / (float) step;
                acc += (double) (a0 + (a1 - a0) * f);
                cum[(size_t) (j + k + 1)] = acc;
            }
            a0 = a1;
        }
    }

    static float alphaFromShift(float st)
    {
        return std::max(1.0f / kMaxRatio, std::min(kMaxRatio, std::pow(2.0f, st / 12.0f)));
    }

    // One grain of the shifter. Grain k covers output positions [kH, kH + 2H) and reads the input along the pitch curve
    // (alpha > 1 raises the pitch). Its start in the input is chosen so that its first half continues the waveform of
    // the previous grain, which keeps the voice smooth.
    void placeGrain()
    {
        const long long gk = nextGrain;
        const Info inf = lookup(gk + H);
        const bool vc = inf.voiced;
        const float P = std::max((float) minPeriod, std::min((float) maxPeriod, inf.period));
        buildCurve(gk, cumNew);

        double s = (double) gk;
        if (haveGrain)
        {
            double sc = sPrev + cumPrev[(size_t) H];            // where the previous grain would be reading now
            if (vc)
            {
                // keep the read position close to real time by jumping whole periods
                for (int k = 0; k < 4; ++k)
                {
                    const double drift = sc - (double) gk;
                    if (drift > 0.6 * (double) P) sc -= (double) P;
                    else if (drift < -0.6 * (double) P) sc += (double) P;
                    else break;
                }
                const int W = std::max(6, std::min(maxW, (int) (0.3f * P)));
                const int cnt = H / 2;
                for (int j = 0; j < cnt; ++j)
                    tmpl[(size_t) j] = xlAt(sPrev + cumPrev[(size_t) (H + 2 * j)]);
                float eT = 1.0e-9f;
                for (int j = 0; j < cnt; ++j) eT += tmpl[(size_t) j] * tmpl[(size_t) j];

                float bestScore = -1.0e9f;
                int bestD = 0;
                std::vector<float>& sc2 = scoreBuf;
                sc2.assign((size_t) (2 * W + 1), -1.0e9f);
                for (int d = -W; d <= W; ++d)
                {
                    const double base = sc + (double) d;
                    float dot = 0.0f, eC = 1.0e-9f;
                    for (int j = 0; j < cnt; ++j)
                    {
                        const float c = xlAt(base + cumNew[(size_t) (2 * j)]);
                        dot += c * tmpl[(size_t) j];
                        eC += c * c;
                    }
                    const float sco = dot / std::sqrt(eT * eC) - 0.02f * (float) std::abs(d) / (float) W;
                    sc2[(size_t) (d + W)] = sco;
                    if (sco > bestScore) { bestScore = sco; bestD = d; }
                }
                double frac = 0.0;
                if (bestD > -W && bestD < W)
                {
                    const float sm1 = sc2[(size_t) (bestD - 1 + W)];
                    const float s0 = sc2[(size_t) (bestD + W)];
                    const float sp1 = sc2[(size_t) (bestD + 1 + W)];
                    const float den = sm1 - 2.0f * s0 + sp1;
                    if (std::abs(den) > 1.0e-9f)
                        frac = std::max(-0.5, std::min(0.5, (double) (0.5f * (sm1 - sp1) / den)));
                }
                s = sc + (double) bestD + frac;
            }
            else
                s = sc;
            if (std::abs(s - (double) gk) > (double) maxPeriod + 2.0 * (double) maxW)
                s = (double) gk;
        }

        for (int j = 0; j < 2 * H; ++j)
        {
            const double p = s + cumNew[(size_t) j];
            ola[(size_t) ((gk + j) & (long long) mask)] += inAt(p) * win[(size_t) j];
        }

        std::swap(cumPrev, cumNew);
        sPrev = s;
        haveGrain = true;
        nextGrain += H;
    }

    std::vector<double> cumNew, cumPrev;
    std::vector<float> scoreBuf;
};

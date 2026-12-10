#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr float kTwoPi = 6.28318530718f;

    inline void advance(float& phase, float inc)
    {
        phase += inc;
        if (phase >= 1.0f)
            phase -= std::floor(phase);
    }

    inline float dbToLin(float db) { return std::pow(10.0f, db * 0.05f); }
}

juce::AudioProcessorValueTreeState::ParameterLayout BaradProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const ParamDef* defs = paramDefs();

    for (int i = 0; i < NumParams; ++i)
    {
        const auto& d = defs[i];
        if (isInternal(i))
            continue;
        if (d.isBool)
        {
            layout.add(std::make_unique<juce::AudioParameterBool>(
                juce::ParameterID { d.id, 1 }, d.name, d.def > 0.5f));
        }
        else
        {
            layout.add(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID { d.id, 1 }, d.name,
                juce::NormalisableRange<float>(d.mn, d.mx, 0.0f, d.skew), d.def));
        }
    }
    return layout;
}

BaradProcessor::BaradProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "STATE", createLayout())
{
    for (int i = 0; i < NumParams; ++i)
        raw[(size_t) i] = isInternal(i) ? nullptr : apvts.getRawParameterValue(paramDefs()[i].id);
}

void BaradProcessor::loadEffective(float* v) const
{
    for (int i = 0; i < NumParams; ++i)
        v[i] = raw[(size_t) i] != nullptr ? raw[(size_t) i]->load() : paramDefs()[i].def;
    deriveParams(v);
}

bool BaradProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void BaradProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    const float fs = (float) sr;

    for (int ch = 0; ch < 2; ++ch)
    {
        flgBuf[ch].prepare((int) (fs * 0.03f) + 8);
        chBuf[ch].prepare((int) (fs * 0.1f) + 8);
        dlyBuf[ch].prepare((int) (fs * 1.2f) + 8);
        verbPre[ch].prepare((int) (fs * 0.25f) + 8);
        verbAp1[ch].prepare((int) (fs * 0.03f));
        verbAp2[ch].prepare((int) (fs * 0.03f));
        stutBuf[ch].assign((size_t) sr, 0.0f);
        eqHp[ch].reset(); eqMud[ch].reset(); eqPres[ch].reset(); eqAir[ch].reset();
        dessLp[ch].reset();
        held[ch] = 0.0f;
        dlyLp[ch] = 0.0f;
    }
    dblBuf.prepare((int) (fs * 0.1f) + 8);
    tune.prepare(sr);
    setLatencySamples(tune.latency());
    for (int ch = 0; ch < 2; ++ch)
        mixDly[ch].prepare(tune.latency() + 16);
    punchFast = punchSlow = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
    {
        satPre[ch].reset(); satFat[ch].reset(); satDePre[ch].reset(); satDeFat[ch].reset(); satPost[ch].reset();
        satPrev[ch] = satDcX[ch] = satDcY[ch] = 0.0f;
    }
    satLastAmt = -1.0f;
    verb.prepare(sr, 1.8f);
    ghostFdn.prepare(sr, 3.2f);

    fftPos = 0;
    specSm.fill(-120.0f);
    for (auto& v : spectrum) v.store(-120.0f);
    for (auto& v : histPeak) v.store(0.0f);
    for (auto& v : scopeL) v.store(0.0f);
    for (auto& v : scopeR) v.store(0.0f);

    for (int k = 0; k < 6; ++k) lastEq[k] = -999.0f;
    lastDessFreq = -1.0f;

    gEnv = 0.0f; gGain = 1.0f; gOpen = true;
    cGr = 0.0f; cRms = 0.0f; cAvgGr = 0.0f;
    envHigh = envFull = 0.0f; dessG = 1.0f;
    crushCount = 0;
    stutWrite = 0; stutStart = 0; stutLen = 1; stutPos = 0; stutWasOn = false;
    helPhase = panPhase = uwPhase = flgPhase = chPhase = 0.0f;
    dblPh1 = 0.0f; dblPh2 = 0.37f;
    ghoHp = 0.0f;
    env = 0.0f; envG = 0.0f;
    relCoef = std::exp(-1.0f / (0.25f * fs));
    limG = 1.0f;
    dlyTimeSm = 0.32f * fs;
    scopeCount = 0; histCount = 0; histMax = 0.0f;

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    uwFilter.prepare(spec);
    uwFilter.setType(juce::dsp::StateVariableTPTFilterType::lowpass);
    uwFilter.setResonance(0.9f);
    uwFilter.reset();

    dryBuf.setSize(2, samplesPerBlock);

    float init[NumParams];
    loadEffective(init);
    for (int i = 0; i < NumParams; ++i)
    {
        sm[(size_t) i].reset(sampleRate, 0.03);
        sm[(size_t) i].setCurrentAndTargetValue(init[i]);
    }
}

void BaradProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || n == 0)
        return;

    if (dryBuf.getNumSamples() < n)
        dryBuf.setSize(2, n, false, false, true);

    for (int ch = 0; ch < 2; ++ch)
        dryBuf.copyFrom(ch, 0, buffer, ch, 0, n);

    float eff[NumParams];
    loadEffective(eff);
    for (int i = 0; i < NumParams; ++i)
        sm[(size_t) i].setTargetValue(eff[i]);

    auto tgt = [&eff](int i) { return eff[i]; };

    const float fs = (float) sr;
    const bool stutOn = tgt(pStut) > 0.02f;
    const bool pingOn = tgt(pPing) > 0.5f;

    // ---------------- per-block coefficients ----------------
    {
        const float tone = tgt(pTone);
        const float vals[6] = { tgt(pLowCut),
                                tgt(pBody) - (tone - 0.5f) * 6.0f,
                                tgt(pPres) + (tone - 0.5f) * 8.0f,
                                tgt(pAir) + (tone - 0.5f) * 4.0f + (tgt(pAirMacro) - 0.5f) * 12.0f,
                                tgt(pMudF), tgt(pPresF) };
        bool changed = false;
        for (int k = 0; k < 6; ++k)
            if (std::abs(vals[k] - lastEq[k]) > 1.0e-4f)
                changed = true;

        if (changed)
        {
            for (int k = 0; k < 6; ++k) lastEq[k] = vals[k];
            eqNow = computeEq(sr, vals[0], vals[1], vals[2], vals[3], vals[4], vals[5]);
            for (int ch = 0; ch < 2; ++ch)
            {
                eqHp[ch].c = eqNow.hp;
                eqMud[ch].c = eqNow.mud;
                eqPres[ch].c = eqNow.pres;
                eqAir[ch].c = eqNow.air;
            }
        }

        const float df = tgt(pDessFreq);
        if (std::abs(df - lastDessFreq) > 0.5f)
        {
            lastDessFreq = df;
            for (int ch = 0; ch < 2; ++ch)
                dessLp[ch].c = dsp_util::makeLowPass(sr, df, 0.707);
        }
    }

    const bool gateOn = tgt(pGateThr) > -79.5f;
    const float gThr = dbToLin(tgt(pGateThr));
    const float gAtkC = 1.0f - std::exp(-1.0f / (0.001f * fs));
    const float gRelC = 1.0f - std::exp(-1.0f / (std::max(1.0f, tgt(pGateRel)) * 0.001f * fs));

    const float cAmt = tgt(pCompress);
    const float cRatio = std::max(1.0f, tgt(pRatio));
    const float cAtk = std::exp(-1.0f / (std::max(0.05f, tgt(pAttack)) * 0.001f * fs));
    const float cRel = std::exp(-1.0f / (std::max(1.0f, tgt(pRelease)) * 0.001f * fs));

    const float ghoRelCoef = std::exp(-1.0f / ((0.1f + 1.1f * tgt(pGhostRise)) * fs));

    const float limCeil = dbToLin(tgt(pLimCeil));
    const float limRelC = 1.0f - std::exp(-1.0f / (std::max(1.0f, tgt(pLimRel)) * 0.001f * fs));

    {
        const float metal = tgt(pVerbMetal);
        verb.setBlock(tgt(pVerbDecay), 0.3f + 0.65f * metal,
                      tgt(pVerbSize) * (1.15f - 0.7f * metal),
                      (1.0f - metal) * 0.0006f * fs, 0.5f / fs);
        ghostFdn.setBlock(tgt(pGhostLen), 0.25f + 0.7f * tgt(pGhostBright), 2.0f,
                          0.0005f * fs, 0.3f / fs);
    }

    const int stutSize = (int) stutBuf[0].size();

    const float punchAmt = (tgt(pPunch) - 0.5f) * 2.0f;
    const float pfA = 1.0f - std::exp(-1.0f / (0.001f * fs)), pfR = 1.0f - std::exp(-1.0f / (0.03f * fs));
    const float psA = 1.0f - std::exp(-1.0f / (0.02f * fs)), psR = 1.0f - std::exp(-1.0f / (0.15f * fs));
    const float latF = (float) tune.latency();

    const float satAmt = tgt(pSat);
    const float satTrim = dbToLin(-1.2f * satAmt);
    if (satAmt > 0.002f && std::abs(satAmt - satLastAmt) > 0.003f)
    {
        satLastAmt = satAmt;
        const double tilt = 8.0 * satAmt, fat = 4.0 * satAmt;
        for (int ch = 0; ch < 2; ++ch)
        {
            satPre[ch].c   = dsp_util::makeHighShelf(fs, 3500.0, tilt);
            satDePre[ch].c = dsp_util::makeHighShelf(fs, 3500.0, -tilt * 0.85);
            satFat[ch].c   = dsp_util::makePeak(fs, 140.0, fat, 0.7);
            satDeFat[ch].c = dsp_util::makePeak(fs, 140.0, -fat * 0.8, 0.7);
            satPost[ch].c  = dsp_util::makeHighShelf(fs, 7000.0, 2.0 * satAmt);
        }
    }

    TuneSettings ts;
    ts.retune = tgt(pTuneRetune);
    ts.amount = tgt(pTuneAmt);
    ts.key = (int) std::lround(tgt(pTuneKey));
    ts.scale = (int) std::lround(tgt(pTuneScale));
    ts.humanize = tgt(pTuneHuman);
    ts.flex = tgt(pTuneFlex);
    ts.formantSt = tgt(pTuneFormant);
    ts.transSt = tgt(pTuneTrans);

    const float* dry[2] = { dryBuf.getReadPointer(0), dryBuf.getReadPointer(1) };
    float* io[2] = { buffer.getWritePointer(0), buffer.getWritePointer(1) };

    float peakOut[2] = { 0.0f, 0.0f };
    float peakIn = 0.0f;
    float minComp = 0.0f, minDess = 1.0f, minLim = 1.0f;
    float lastSwell = 1.0f;

    for (int s = 0; s < n; ++s)
    {
        float pv[NumParams];
        for (int i = 0; i < NumParams; ++i)
            pv[i] = sm[(size_t) i].getNextValue();

        const float inGain = dbToLin(pv[pIn]);
        const float dryL = dry[0][s] * inGain;
        const float dryR = dry[1][s] * inGain;
        float x[2] = { dryL, dryR };

        const float inLevel = std::max(std::abs(x[0]), std::abs(x[1]));
        peakIn = std::max(peakIn, inLevel);

        // feed the spectrum analyser (the voice as it comes in)
        fftFifo[(size_t) fftPos++] = 0.5f * (x[0] + x[1]);
        if (fftPos >= kFftSize)
        {
            fftPos = 0;
            std::copy(fftFifo.begin(), fftFifo.end(), fftData.begin());
            std::fill(fftData.begin() + kFftSize, fftData.end(), 0.0f);
            window.multiplyWithWindowingTable(fftData.data(), (size_t) kFftSize);
            fft.performFrequencyOnlyForwardTransform(fftData.data());
            for (int k = 0; k < kFftSize / 2; ++k)
            {
                const float db = 20.0f * std::log10(fftData[(size_t) k] / ((float) kFftSize * 0.25f) + 1.0e-7f);
                float& sv = specSm[(size_t) k];
                sv = db > sv ? sv + (db - sv) * 0.6f : sv + (db - sv) * 0.2f;
                spectrum[(size_t) k].store(sv);
            }
        }

        // envelope follower, used to duck reverb / delay and to swell the ghost
        env = std::max(inLevel, env * relCoef);
        const float duck = 1.0f - std::min(1.0f, env * 4.0f) * 0.85f;
        envG = std::max(inLevel, envG * ghoRelCoef);
        const float swell = 1.0f - std::min(1.0f, envG * 4.0f) * 0.9f;
        lastSwell = swell;

        // ---- 1. gate ----
        if (gateOn)
        {
            gEnv = std::max(inLevel, gEnv * 0.9995f);
            if (gOpen)
            {
                if (gEnv < gThr * 0.7f) gOpen = false;
            }
            else if (gEnv > gThr)
            {
                gOpen = true;
            }
            const float target = gOpen ? 1.0f : 0.03f;
            gGain += (target - gGain) * (target > gGain ? gAtkC : gRelC);
            x[0] *= gGain;
            x[1] *= gGain;
        }
        else
        {
            gOpen = true;
            gGain = 1.0f;
        }

        // ---- 1b. pitch correction (adds a fixed delay, which the host is told about) ----
        tune.process(x[0], x[1], ts);

        // ---- 2. equalizer ----
        for (int ch = 0; ch < 2; ++ch)
        {
            float v = x[ch];
            if (eqNow.hpOn)   v = eqHp[ch].process(v);
            if (eqNow.mudOn)  v = eqMud[ch].process(v);
            if (eqNow.presOn) v = eqPres[ch].process(v);
            if (eqNow.airOn)  v = eqAir[ch].process(v);
            x[ch] = v;
        }

        // ---- 2b. punch: more or less attack on the front of every word ----
        if (std::abs(punchAmt) > 0.02f)
        {
            const float lv = std::max(std::abs(x[0]), std::abs(x[1]));
            punchFast += (lv - punchFast) * (lv > punchFast ? pfA : pfR);
            punchSlow += (lv - punchSlow) * (lv > punchSlow ? psA : psR);
            const float tr = juce::jlimit(0.0f, 1.0f, (punchFast - punchSlow) / (punchSlow + 1.0e-4f));
            const float pg = dbToLin(punchAmt * 6.0f * tr);
            x[0] *= pg;
            x[1] *= pg;
        }

        // ---- 3. compressor (stereo linked) ----
        // The classic fixed-threshold compressor. At the top of the COMPRESS knob the voice is also pushed
        // harder into it (up to +12 dB of drive), so 100% squeezes 10-15 dB. A part of what it squeezes is
        // given back as loudness, and the MAKEUP knob adds more.
        if (cAmt > 0.001f)
        {
            const float cThr = tgt(pCompThr);
            const float drive = dbToLin(12.0f * cAmt);
            x[0] *= drive;
            x[1] *= drive;

            const float lvl = std::max(std::abs(x[0]), std::abs(x[1]));
            const float lvlDb = 20.0f * std::log10(std::max(lvl, 1.0e-6f));
            const float over = lvlDb - cThr;
            float grT = 0.0f;
            if (2.0f * over < -6.0f)
                grT = 0.0f;
            else if (2.0f * std::abs(over) <= 6.0f)
            {
                const float t = over + 3.0f;
                grT = (1.0f / cRatio - 1.0f) * t * t / 12.0f;
            }
            else
                grT = (1.0f / cRatio - 1.0f) * over;

            cGr = grT + (grT < cGr ? cAtk : cRel) * (cGr - grT);
            minComp = std::min(minComp, cGr);

            const float autoMake = 0.25f * (-cThr) * (1.0f - 1.0f / cRatio);
            const float g = dbToLin(cGr + autoMake + tgt(pMakeup));
            x[0] *= g;
            x[1] *= g;
        }
        else
        {
            cGr = 0.0f;
            const float mk = dbToLin(tgt(pMakeup));
            x[0] *= mk;
            x[1] *= mk;
        }

        // ---- 3b. saturation: tube-style harmonics, extra top and body ----
        // The voice is tilted (more top and low-mid) before a soft asymmetric curve, so the curve makes
        // harmonics mostly up high and in the body. The tilt is taken back afterwards, so you keep the
        // tone of the voice and only get the added shine and weight.
        if (satAmt > 0.002f)
        {
            const float k = 1.0f + 7.0f * satAmt * satAmt + 2.0f * satAmt;
            const float bias = 0.3f * satAmt;
            const float tb = std::tanh(bias);
            const float norm = 1.0f / (k * (1.0f - tb * tb));
            const float wet = std::min(1.0f, satAmt * 1.6f);
            for (int ch = 0; ch < 2; ++ch)
            {
                const float in = x[ch];
                const float u = satFat[ch].process(satPre[ch].process(in));
                const float mid = 0.5f * (satPrev[ch] + u);
                satPrev[ch] = u;
                const float s1 = (std::tanh(k * mid + bias) - tb) * norm;
                const float s2 = (std::tanh(k * u + bias) - tb) * norm;
                float y = 0.5f * (s1 + s2);
                y = satDeFat[ch].process(satDePre[ch].process(y));
                y = satPost[ch].process(y);
                const float dcOut = y - satDcX[ch] + 0.9985f * satDcY[ch];
                satDcX[ch] = y;
                satDcY[ch] = dcOut;
                x[ch] = (in + (dcOut - in) * wet) * satTrim;
            }
        }

        // ---- 4. de-esser ----
        const bool listenOn = tgt(pDessListen) > 0.5f;
        if (pv[pDessAmt] > 0.001f || listenOn)
        {
            float low[2], high[2];
            for (int ch = 0; ch < 2; ++ch)
            {
                low[ch] = dessLp[ch].process(x[ch]);
                high[ch] = x[ch] - low[ch];
            }
            const float eh = std::max(std::abs(high[0]), std::abs(high[1]));
            const float ef = std::max(std::abs(x[0]), std::abs(x[1]));
            envHigh = std::max(eh, envHigh * 0.995f);
            envFull = std::max(ef, envFull * 0.999f);
            const float sib = envHigh / (envFull + 1.0e-5f);
            const float red = juce::jlimit(0.0f, 1.0f, (sib - 0.4f) / 0.4f) * pv[pDessAmt] * 0.85f;
            const float tg = 1.0f - red;
            dessG += (tg - dessG) * (tg < dessG ? 0.1f : 0.01f);
            minDess = std::min(minDess, dessG);
            for (int ch = 0; ch < 2; ++ch)
                x[ch] = listenOn ? high[ch] : low[ch] + high[ch] * dessG;
        }
        else
        {
            dessG = 1.0f;
        }

        // ---- Barad-Dur effects ----
        const float speedHz = 0.5f * std::pow(32.0f, pv[pSpeed]);
        advance(helPhase, 6.0f * std::pow(8.0f, pv[pSpeed]) / fs);
        advance(panPhase, speedHz * 0.25f / fs);
        advance(uwPhase, (0.3f + speedHz * 0.1f) / fs);
        advance(flgPhase, pv[pFlgRate] / fs);
        advance(chPhase, pv[pChRate] / fs);
        advance(dblPh1, 0.31f / fs);
        advance(dblPh2, 0.43f / fs);

        // drive
        const float dst = pv[pDist];
        const float drive = 1.0f + 30.0f * dst * dst;
        const float distBlend = std::min(1.0f, dst * 5.0f);
        const float distComp = 1.0f / (1.0f + dst * 2.0f);

        // crusher
        const bool crushOn = pv[pBits] > 0.001f || pv[pRate] > 0.001f;
        const float bitsV = 16.0f - 13.0f * pv[pBits];
        const float levels = std::pow(2.0f, bitsV - 1.0f);
        const int crushFactor = 1 + (int) (pv[pRate] * pv[pRate] * 40.0f);
        if (crushCount >= crushFactor)
            crushCount = 0;
        const float cm = pv[pCrushMix];

        // underwater
        const float und = pv[pUnder];
        if (und > 0.001f)
        {
            float cutoff = 20000.0f * std::pow(0.02f, und);
            cutoff *= std::pow(2.0f, 0.6f * und * std::sin(kTwoPi * uwPhase));
            uwFilter.setCutoffFrequency(juce::jlimit(100.0f, 18000.0f, cutoff));
        }

        // pan (equal power)
        const float pan = pv[pPan];
        const float panPos = pan * std::sin(kTwoPi * panPhase);
        const float panAngle = (panPos + 1.0f) * 3.14159265f * 0.25f;
        const float panGain[2] = { std::cos(panAngle) * 1.41421356f, std::sin(panAngle) * 1.41421356f };

        // helicopter gate: fast, almost square chopping
        const float heliShape = 0.5f + 0.5f * std::tanh(3.0f * std::sin(kTwoPi * helPhase));
        const float heliAmt = pv[pHeli];
        const float heliGain = 1.0f - heliAmt * 0.96f * (1.0f - heliShape);
        const float stutMix = std::min(1.0f, pv[pStut] * 2.0f);

        // stutter: repeat the last slice that went through
        if (stutOn && !stutWasOn)
        {
            const float rateHz = 4.0f * std::pow(8.0f, pv[pSpeed]);
            stutLen = juce::jlimit(64, stutSize / 2, (int) (fs / rateHz));
            stutStart = (stutWrite - stutLen + stutSize) % stutSize;
            stutPos = 0;
        }
        stutWasOn = stutOn;

        const float flgMix = pv[pFlgMix];
        const float flgFb = pv[pFlgFb] * 0.93f;

        for (int ch = 0; ch < 2; ++ch)
        {
            float v = x[ch];

            // drive
            if (dst > 0.001f)
            {
                const float d = std::tanh(v * drive) * distComp;
                v = v + (d - v) * distBlend;
            }

            // bit / rate crusher
            if (crushOn)
            {
                if (crushCount == 0)
                    held[ch] = std::round(v * levels) / levels;
                v = v * (1.0f - cm) + held[ch] * cm;
            }

            // underwater
            if (und > 0.001f)
                v = uwFilter.processSample(ch, v);

            // flanger (metallic: negative feedback comb)
            if (flgMix > 0.001f)
            {
                const float lfo = 0.5f + 0.5f * std::sin(kTwoPi * (flgPhase + 0.25f * (float) ch));
                const float d = (0.0006f + 0.006f * pv[pFlgDepth] * lfo) * fs;
                const float delayed = flgBuf[ch].read(d);
                flgBuf[ch].push(v - delayed * flgFb);
                v = (v + delayed * flgMix * 1.2f) / (1.0f + 0.5f * flgMix);
            }

            // helicopter
            if (heliAmt > 0.001f)
                v *= heliGain;

            // stutter
            if (stutOn)
            {
                const int idx = (stutStart + stutPos) % stutSize;
                const float e = std::min(1.0f, std::min((float) stutPos / 64.0f,
                                                         (float) (stutLen - stutPos) / 64.0f));
                v = v * (1.0f - stutMix) + stutBuf[ch][(size_t) idx] * e * stutMix;
            }
            else
            {
                stutBuf[ch][(size_t) stutWrite] = v;
            }

            // pan
            if (pan > 0.001f)
                v *= panGain[ch];

            x[ch] = v;
        }

        if (stutOn)
        {
            if (++stutPos >= stutLen)
                stutPos = 0;
        }
        else
        {
            stutWrite = (stutWrite + 1) % stutSize;
        }
        if (crushOn)
            crushCount = (crushCount + 1) % crushFactor;

        // ---- double (two detuned, spread voices) ----
        if (pv[pDblAmt] > 0.001f)
        {
            const float mid = 0.5f * (x[0] + x[1]);
            dblBuf.push(mid);
            const float det = pv[pDblDet];
            const float md = (0.3f + 2.2f * det) * 0.0015f;
            const float t1 = pv[pDblTime] * 0.001f;
            const float v1 = dblBuf.read((t1 + md * std::sin(kTwoPi * dblPh1)) * fs);
            const float v2 = dblBuf.read((t1 * 1.48f + md * std::sin(kTwoPi * dblPh2)) * fs);
            const float w = pv[pDblWidth];
            const float vL = v1 * (0.5f + 0.5f * w) + v2 * (0.5f - 0.5f * w);
            const float vR = v2 * (0.5f + 0.5f * w) + v1 * (0.5f - 0.5f * w);
            x[0] += vL * pv[pDblAmt] * 0.8f;
            x[1] += vR * pv[pDblAmt] * 0.8f;
        }

        // ---- chorus ----
        if (pv[pChMix] > 0.001f)
        {
            const float m = pv[pChMix];
            for (int ch = 0; ch < 2; ++ch)
            {
                const float lfo = std::sin(kTwoPi * (chPhase + 0.5f * (float) ch));
                const float d = (0.014f + 0.0045f * pv[pChDepth] * lfo) * fs;
                const float wet = chBuf[ch].read(d);
                chBuf[ch].push(x[ch]);
                x[ch] = x[ch] * (1.0f - 0.4f * m) + wet * m * 0.8f;
            }
        }

        const float ghostIn = 0.5f * (x[0] + x[1]);

        // ---- delay (ducked by the voice) ----
        {
            const float t = pv[pDlyTime] * 0.001f * fs;
            dlyTimeSm += 0.001f * (t - dlyTimeSm);
            const float dL = dlyBuf[0].read(dlyTimeSm);
            const float dR = dlyBuf[1].read(dlyTimeSm);
            const float tc = 0.05f + 0.9f * pv[pDlyTone];
            dlyLp[0] += tc * (dL - dlyLp[0]);
            dlyLp[1] += tc * (dR - dlyLp[1]);
            const float fb = pv[pDlyFb];
            if (pingOn)
            {
                const float mono = 0.5f * (x[0] + x[1]);
                dlyBuf[0].push(mono + fb * dlyLp[1]);
                dlyBuf[1].push(fb * dlyLp[0]);
            }
            else
            {
                dlyBuf[0].push(x[0] + fb * dlyLp[0]);
                dlyBuf[1].push(x[1] + fb * dlyLp[1]);
            }
            const float dm = juce::jlimit(0.0f, 1.0f, pv[pDlyMix] + pv[pSpace] * 0.15f);
            x[0] += dlyLp[0] * dm * duck;
            x[1] += dlyLp[1] * dm * duck;
        }

        // ---- reverb (metallic plate / hall) ----
        {
            const float vm = juce::jlimit(0.0f, 1.0f, pv[pVerbMix] + pv[pSpace] * 0.35f);
            if (vm > 0.001f)
            {
                float in[2];
                const float bg = pv[pVerbBloom] * 0.65f;
                const float preSamples = std::max(1.0f, pv[pVerbPre] * 0.001f * fs);
                for (int ch = 0; ch < 2; ++ch)
                {
                    verbPre[ch].push(x[ch]);
                    float p = verbPre[ch].read(preSamples);
                    p = verbAp1[ch].process(p, bg, 0.0113f * fs);
                    p = verbAp2[ch].process(p, bg, 0.0187f * fs);
                    in[ch] = p;
                }
                float oL = 0.0f, oR = 0.0f;
                verb.tick(in[0], in[1], oL, oR);
                const float vg = vm * 1.1f * (1.0f - 0.5f * std::min(1.0f, env * 4.0f));
                x[0] += oL * vg;
                x[1] += oR * vg;
            }
        }

        // ---- ghost: bright, long tail that blooms out of the words ----
        if (pv[pGhost] > 0.001f)
        {
            ghoHp += 0.04f * (ghostIn - ghoHp);
            const float hpIn = ghostIn - ghoHp;
            float gL = 0.0f, gR = 0.0f;
            ghostFdn.tick(hpIn, hpIn, gL, gR);
            const float ga = pv[pGhost] * 1.6f * swell;
            x[0] += gL * ga;
            x[1] += gR * ga;
        }

        // ---- dry / wet, output level, limiter ----
        const float mixV = pv[pMix];
        const float outGain = dbToLin(pv[pOut]);
        const float push = 1.0f;
        mixDly[0].push(dryL);
        mixDly[1].push(dryR);
        const float dryDL = mixDly[0].read(latF + 1.0f);
        const float dryDR = mixDly[1].read(latF + 1.0f);
        float y[2] = { (dryDL * (1.0f - mixV) + x[0] * mixV) * outGain * push,
                       (dryDR * (1.0f - mixV) + x[1] * mixV) * outGain * push };

        const float pk = std::max(std::abs(y[0]), std::abs(y[1]));
        const float tgl = pk > limCeil ? limCeil / pk : 1.0f;
        if (tgl < limG)
            limG = tgl;
        else
            limG += (1.0f - limG) * limRelC;
        minLim = std::min(minLim, limG);

        for (int ch = 0; ch < 2; ++ch)
        {
            const float o = juce::jlimit(-limCeil, limCeil, y[ch] * limG);
            io[ch][s] = o;
            peakOut[ch] = std::max(peakOut[ch], std::abs(o));
        }

        // ---- data for the display ----
        histMax = std::max(histMax, std::max(std::abs(io[0][s]), std::abs(io[1][s])));
        if (++histCount >= 1024)
        {
            histCount = 0;
            const int hp = histPos.load(std::memory_order_relaxed);
            histPeak[(size_t) hp].store(histMax);
            histPos.store((hp + 1) % kHist, std::memory_order_relaxed);
            histMax = 0.0f;
        }
        if (++scopeCount >= 8)
        {
            scopeCount = 0;
            const int sp = scopePos.load(std::memory_order_relaxed);
            scopeL[(size_t) sp].store(io[0][s]);
            scopeR[(size_t) sp].store(io[1][s]);
            scopePos.store((sp + 1) % kScope, std::memory_order_relaxed);
        }
    }

    outPeak[0].store(peakOut[0]);
    outPeak[1].store(peakOut[1]);
    inPeak.store(peakIn);
    compGR.store(minComp);
    dessGR.store(20.0f * std::log10(std::max(minDess, 1.0e-4f)));
    limGR.store(20.0f * std::log10(std::max(minLim, 1.0e-4f)));
    gateOpen.store(gOpen ? 1.0f : 0.0f);
    ghostSwell.store(lastSwell);
}

juce::AudioProcessorEditor* BaradProcessor::createEditor()
{
    return new BaradEditor(*this);
}

void BaradProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary(*xml, destData);
}

void BaradProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts.state.getType()))
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BaradProcessor();
}

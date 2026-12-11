#pragma once

#include <algorithm>
#include <juce_audio_processors/juce_audio_processors.h>

// All plugin parameters live in one table. The order here must match ParamDefs below.
enum ParamIndex
{
    pIn, pTone, pSpace, pAirMacro, pOut, pMix,
    pGateThr, pGateRel,
    pLowCut, pBody, pPres, pAir, pMudF, pPresF,
    pCompress, pCompThr, pRatio, pAttack, pRelease, pMakeup, pCompMix,
    pDessAmt, pDessFreq, pDessListen,
    pDist,
    pBits, pRate, pCrushMix, pUnder,
    pFlgMix, pFlgRate, pFlgDepth, pFlgFb, pPan, pSpeed,
    pDblAmt, pDblWidth, pDblDet,
    pChMix, pChRate, pChDepth,
    pDlyMix, pDlyTime, pDlyFb, pDlyTone,
    pVerbMix, pVerbDecay, pVerbSize, pVerbBloom, pVerbPre, pVerbMetal,
    pGhost, pGhostLen, pGhostBright, pGhostRise,
    pLimCeil, pLimGain, pLimRel,
    pHeli, pStut, pPing,
    pTuneRetune, pTuneAmt, pTuneKey, pTuneScale, pTuneHuman, pTuneFlex, pTuneFormant, pTuneTrans,
    pDblTime, pPunch, pSat,
    pOnTune, pOnGate, pOnEq, pOnComp, pOnSat, pOnDess, pOnDouble, pOnChorus, pOnDelay, pOnVerb, pOnGhost, pOnLimit, pOnSfx,
    pVerbLow,
    NumParams
};

struct ParamDef
{
    const char* id;
    const char* name;
    float mn, mx, def, skew;
    const char* unit;
    int decimals;
    bool isBool;
};

inline const ParamDef* paramDefs()
{
    static const ParamDef defs[NumParams] = {
        { "in",           "IN",         -12.0f, 12.0f,  0.0f,   1.0f, "dB", 1, false },
        { "tone",         "TONE",         0.0f,  1.0f,  0.5f,   1.0f, "%",  0, false },
        { "space",        "SPACE",        0.0f,  1.0f,  0.0f,   1.0f, "%",  0, false },
        { "airMacro",     "AIR",          0.0f,  1.0f,  0.5f,   1.0f, "%",  0, false },
        { "out",          "OUT",       -12.0f, 12.0f,  0.0f,   1.0f, "dB", 1, false },
        { "mix",          "MIX",          0.0f,  1.0f,  1.0f,   1.0f, "%",  0, false },

        { "gateThr",      "THRESHOLD",  -80.0f, -20.0f, -80.0f, 1.0f, "dB", 0, false },
        { "gateRel",      "RELEASE",     20.0f, 500.0f, 120.0f, 0.5f, "ms", 0, false },

        { "lowCut",       "LOW CUT",     20.0f, 400.0f,  20.0f, 0.4f, "Hz", 0, false },
        { "body",         "BODY",       -12.0f, 12.0f,  0.0f,   1.0f, "dB", 1, false },
        { "pres",         "PRESENCE", -12.0f, 12.0f,  0.0f,   1.0f, "dB", 1, false },
        { "air",          "AIR",        -12.0f, 12.0f,  0.0f,   1.0f, "dB", 1, false },
        { "mudF",         "MUD FREQ",  100.0f, 800.0f, 250.0f, 0.5f, "Hz", 0, false },
        { "presF",        "PRES FREQ", 1500.0f, 8000.0f, 3500.0f, 0.5f, "Hz", 0, false },

        { "compress",     "COMPRESS",     0.0f,  1.0f,   0.0f,  1.0f, "%",  0, false },
        { "compThr",      "THRESHOLD",  -40.0f,  0.0f,   0.0f,  1.0f, "dB", 1, false },
        { "ratio",        "RATIO",        1.0f, 20.0f,   3.0f,  0.5f, ":1", 1, false },
        { "attack",       "ATTACK",       0.1f, 80.0f,  10.0f,  0.4f, "ms", 1, false },
        { "release",      "RELEASE",     20.0f, 800.0f, 120.0f, 0.5f, "ms", 0, false },
        { "makeup",       "MAKEUP",     -18.0f, 18.0f,   0.0f,  1.0f, "dB", 1, false },
        { "compMix",      "MIX",          0.0f,  1.0f,   1.0f,  1.0f, "%",  0, false },

        { "dessAmt",      "AMOUNT",       0.0f,  1.0f,   0.0f,  1.0f, "%",  0, false },
        { "dessFreq",     "FREQUENCY",  3000.0f, 10000.0f, 6500.0f, 1.0f, "Hz", 0, false },

        { "dessListen",   "LISTEN",       0.0f,  1.0f,   0.0f,  1.0f, "",   0, true },
        { "distortion",   "DRIVE",        0.0f,  1.0f,   0.0f,  1.0f, "%",  0, false },

        { "bits",         "CRUSH",         0.0f,  1.0f,   0.0f,  1.0f, "%",  0, false },
        { "rate",         "RATE",         0.0f,  1.0f,   0.0f,  1.0f, "%",  0, false },
        { "crushMix",     "MIX",          0.0f,  1.0f,   1.0f,  1.0f, "%",  0, false },
        { "underwater",   "UNDERWATER",   0.0f,  1.0f,   0.0f,  1.0f, "%",  0, false },

        { "flangerMix",   "FLANGER",      0.0f,  1.0f,   0.0f,  1.0f, "%",  0, false },
        { "flangerRate",  "RATE",         0.05f, 5.0f,   0.35f, 0.4f, "Hz", 2, false },
        { "flangerDepth", "DEPTH",        0.0f,  1.0f,   0.7f,  1.0f, "%",  0, false },
        { "flangerFb",    "FEEDBACK",     0.0f,  1.0f,   0.5f,  1.0f, "%",  0, false },
        { "pan",          "PAN",          0.0f,  1.0f,   0.0f,  1.0f, "%",  0, false },
        { "speed",        "SPEED",        0.0f,  1.0f,   0.5f,  1.0f, "%",  0, false },

        { "dblAmt",       "MIX",          0.0f,  1.0f,   0.0f,  1.0f, "%",  0, false },
        { "dblWidth",     "WIDTH",        0.0f,  1.0f,   0.9f,  1.0f, "%",  0, false },
        { "dblDet",       "DETUNE",       0.0f,  1.0f,   0.45f,  1.0f, "%",  0, false },

        { "chMix",        "MIX",          0.0f,  1.0f,   0.0f,  1.0f, "%",  0, false },
        { "chRate",       "RATE",         0.1f,  4.0f,   0.8f,  0.5f, "Hz", 2, false },
        { "chDepth",      "DEPTH",        0.0f,  1.0f,   0.55f,  1.0f, "%",  0, false },

        { "dlyMix",       "MIX",          0.0f,  1.0f,   0.0f,  1.0f, "%",  0, false },
        { "dlyTime",      "TIME",        60.0f, 1000.0f, 320.0f, 0.5f, "ms", 0, false },
        { "dlyFb",        "FEEDBACK",     0.0f,  0.9f,   0.28f, 1.0f, "%",  0, false },
        { "dlyTone",      "TONE",         0.0f,  1.0f,   0.6f,  1.0f, "%",  0, false },

        { "verbMix",      "MIX",          0.0f,  1.0f,   0.0f,  1.0f, "%",  0, false },
        { "verbDecay",    "DECAY",        0.3f, 10.0f,   4.5f,  0.4f, "s",  2, false },
        { "verbSize",     "SIZE",         0.5f,  1.5f,   1.0f,  1.0f, "x",  2, false },
        { "verbBloom",    "SPACE",        0.0f,  1.0f,   0.6f,  1.0f, "%",  0, false },
        { "verbPre",      "PRE-DELAY",    0.0f, 200.0f,  50.0f, 0.6f, "ms", 0, false },
        { "verbMetal",    "TONE",         0.0f,  1.0f,   0.65f,  1.0f, "%",  0, false },

        { "ghost",        "MIX",          0.0f,  1.0f,   0.0f,  1.0f, "%",  0, false },
        { "ghostLen",     "LENGTH",       1.0f, 12.0f,   6.0f,  0.5f, "s",  1, false },
        { "ghostBright",  "BRIGHT",       0.0f,  1.0f,   0.6f,  1.0f, "%",  0, false },
        { "ghostRise",    "RISE",         0.0f,  1.0f,   0.5f,  1.0f, "%",  0, false },

        { "limCeil",      "CEILING",    -12.0f,  0.0f,  -0.3f,  1.0f, "dB", 1, false },
        { "limGain",      "THRESHOLD",  -24.0f,  0.0f,   0.0f,  1.0f, "dB", 1, false },
        { "limRel",       "RELEASE",     10.0f, 500.0f,  80.0f, 0.5f, "ms", 0, false },

        { "helicopter",   "HELICOPTER",   0.0f,  1.0f,   0.0f,  1.0f, "%",  0, false },
        { "stutter",      "STUTTER",      0.0f,  1.0f,   0.0f,  1.0f, "%",  0, false },
        { "pingpong",     "PING-PONG",    0.0f,  1.0f,   0.0f,  1.0f, "",   0, true },

        { "tuneRetune",   "SPEED",        0.0f,  1.0f,   1.0f,  1.0f, "%",  0, false },
        { "tuneAmt",      "AMOUNT",       0.0f,  1.0f,   0.0f,  1.0f, "%",  0, false },
        { "tuneKey",      "KEY",          0.0f, 11.0f,   0.0f,  1.0f, "",   0, false },
        { "tuneScale",    "SCALE",        0.0f,  6.0f,   0.0f,  1.0f, "",   0, false },
        { "tuneHuman",    "HUMANIZE",     0.0f,  1.0f,   0.0f,  1.0f, "%",  0, false },
        { "tuneFlex",     "FLEX",         0.0f,  1.0f,   0.0f,  1.0f, "%",  0, false },
        { "tuneFormant",  "FORMANT",    -12.0f, 12.0f,   0.0f,  1.0f, "st", 1, false },
        { "tuneTrans",    "TRANSPOSE",  -12.0f, 12.0f,   0.0f,  1.0f, "st", 1, false },
        { "dblTime",      "TIMING",       5.0f, 50.0f,  21.0f,  1.0f, "ms", 1, false },
        { "punch",        "PUNCH",        0.0f,  1.0f,   0.5f,  1.0f, "%",  0, false },
        { "saturate",     "SATURATE",     0.0f,  1.0f,   0.0f,  1.0f, "%",  0, false },
        { "onTune", "TUNE ON", 0.0f, 1.0f, 1.0f, 1.0f, "", 0, true },
        { "onGate", "GATE ON", 0.0f, 1.0f, 1.0f, 1.0f, "", 0, true },
        { "onEq", "EQ ON", 0.0f, 1.0f, 1.0f, 1.0f, "", 0, true },
        { "onComp", "COMP ON", 0.0f, 1.0f, 1.0f, 1.0f, "", 0, true },
        { "onSat", "SATURATE ON", 0.0f, 1.0f, 1.0f, 1.0f, "", 0, true },
        { "onDess", "DE-ESS ON", 0.0f, 1.0f, 1.0f, 1.0f, "", 0, true },
        { "onDouble", "DOUBLE ON", 0.0f, 1.0f, 1.0f, 1.0f, "", 0, true },
        { "onChorus", "CHORUS ON", 0.0f, 1.0f, 1.0f, 1.0f, "", 0, true },
        { "onDelay", "DELAY ON", 0.0f, 1.0f, 1.0f, 1.0f, "", 0, true },
        { "onVerb", "VERB ON", 0.0f, 1.0f, 1.0f, 1.0f, "", 0, true },
        { "onGhost", "GHOST ON", 0.0f, 1.0f, 1.0f, 1.0f, "", 0, true },
        { "onLimit", "LIMIT ON", 0.0f, 1.0f, 1.0f, 1.0f, "", 0, true },
        { "onSfx", "SFX ON", 0.0f, 1.0f, 1.0f, 1.0f, "", 0, true },
        { "verbLow",      "LOW CUT",     20.0f, 600.0f, 140.0f, 0.4f, "Hz", 0, false }
    };
    return defs;
}

// Text shown under a knob, e.g. "-3.5 dB" or "75 %"
inline juce::String formatParam(int index, float value)
{
    const auto& d = paramDefs()[index];
    const juce::String unit(d.unit);
    if (index == pTuneKey)
    {
        static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return names[std::max(0, std::min(11, (int) std::lround(value)))];
    }
    if (index == pTuneScale)
    {
        static const char* names[7] = { "CHROMATIC", "MAJOR", "MINOR", "HARM. MINOR", "MAJ. PENTA", "MIN. PENTA", "DORIAN" };
        return names[std::max(0, std::min(6, (int) std::lround(value)))];
    }
    if (unit == "%")
        return juce::String((int) std::lround(value * 100.0f)) + " %";
    if (unit == "Hz" && value >= 1000.0f)
        return juce::String(value / 1000.0f, 2) + " kHz";
    return juce::String(value, d.decimals) + (unit.isEmpty() ? juce::String() : " " + unit);
}

// Settings that are not shown as knobs: they are worked out from the knobs that are shown.
inline bool isInternal(int i)
{
    switch (i)
    {
        case pSpace:
        case pGateRel:
        case pCompThr: case pRatio: case pAttack: case pRelease: case pCompMix:
        case pRate: case pCrushMix: case pStut:
        case pFlgRate: case pFlgDepth: case pFlgFb:
        case pGhostLen: case pGhostBright: case pGhostRise:
        case pLimCeil: case pLimRel:
        case pTuneHuman: case pTuneFlex: case pTuneFormant: case pTuneTrans:
            return true;
        default:
            return false;
    }
}

// v[] holds the knob values (internal ones may hold anything). This fills in the internal ones.
inline void deriveParams(float* v)
{
    v[pGateRel] = 120.0f;

    // one COMP knob: fixed threshold that gets lower and a ratio that gets higher as you turn it up.
    const float a = v[pCompress];
    v[pCompThr] = -18.0f - 22.0f * a;
    v[pRatio] = 1.0f + 9.0f * a;
    v[pAttack] = 5.0f;  v[pRelease] = 110.0f;
    v[pCompMix] = 1.0f;
    v[pStut] = 0.0f;

    v[pRate] = v[pBits] * 0.7f;
    v[pCrushMix] = std::min(1.0f, v[pBits] * 4.0f);
    v[pFlgRate] = 0.3f;   v[pFlgDepth] = 0.75f;  v[pFlgFb] = 0.6f;
    v[pGhostLen] = 7.0f;  v[pGhostBright] = 0.85f; v[pGhostRise] = 0.5f;
    v[pLimCeil] = -0.3f;  v[pLimRel] = 80.0f;
}

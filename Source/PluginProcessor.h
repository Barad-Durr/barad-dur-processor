#pragma once

#include <array>
#include <atomic>
#include <vector>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Params.h"
#include "Dsp.h"
#include "Flanger.h"
#include "Tune.h"
#include "Pitch.h"
#include "RevVerb.h"
#include "Room.h"
#include "Delay.h"
#include "Drive.h"
#include "Sat.h"
#include "Cosmos.h"

class BaradProcessor : public juce::AudioProcessor
{
public:
    BaradProcessor();
    ~BaradProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Barad-Dur Processor"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 14.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;

    double getSampleRateForUi() const { return sr; }

    TuneEngine tune;     // pitch correction; its history is drawn on the TUNE screen

    // ---- live data for the editor (written by the audio thread, read by the UI) ----
    std::atomic<float> outPeak[2] { { 0.0f }, { 0.0f } };
    std::atomic<float> inPeak { 0.0f };
    std::atomic<float> compGR { 0.0f };      // dB, <= 0
    std::atomic<float> dessGR { 0.0f };      // dB, <= 0
    std::atomic<float> limGR { 0.0f };       // dB, <= 0
    std::atomic<float> satLift[3] { { 0.0f }, { 0.0f }, { 0.0f } };   // dB lifted in body / presence / air
    std::atomic<float> gateOpen { 1.0f };    // 1 = open
    std::atomic<float> gateGainNow { 1.0f };
    std::atomic<float> pitStNow { 0.0f }, pitFormNow { 0.0f };   // for the PITCH screen
    std::atomic<float> limThrDb { 0.0f };   // where the limiter starts to act, in dB of the voice level before the limiter
    std::atomic<float> ghostSwell { 1.0f };

    static constexpr int kHist = 128;
    static constexpr int kScope = 512;
    std::array<std::atomic<float>, kHist> histPeak {};
    std::array<std::atomic<float>, kHist> histCompIn {}, histCompOut {};   // voice before / after the compressor
    std::array<std::atomic<float>, kHist> histInPk {};      // voice level entering the chain (peak per step)
    std::array<std::atomic<float>, kHist> histGate {};      // gate gain 0..1
    std::array<std::atomic<float>, kHist> histOutL {}, histOutR {};   // output peak per channel (delay screen)
    std::array<std::atomic<float>, kHist> histLimIn {};     // level before the limiter's push
    std::array<std::atomic<float>, kHist> histLimGR {};
    std::array<std::atomic<float>, kHist> histPit {};       // pitch offset in semitones (PITCH screen)     // limiter gain (linear)
    std::atomic<int> histPos { 0 };
    std::array<std::atomic<float>, kScope> scopeL {};
    std::array<std::atomic<float>, kScope> scopeR {};
    std::atomic<int> scopePos { 0 };

    // live spectrum of the incoming voice (dB, one value per FFT bin), for the EQ screen
    static constexpr int kFftOrder = 11;
    static constexpr int kFftSize = 1 << kFftOrder;
    std::array<std::atomic<float>, kFftSize / 2> spectrum {};

public:
    int ghostLatency() const { return ghostLat; }
    int pitchLatency() const { return pitLat(); }
    bool isLive() const { return liveMode; }
private:
    double sr = 44100.0;

    std::array<std::atomic<float>*, NumParams> raw {};
    std::array<juce::SmoothedValue<float>, NumParams> sm;

    // gate
    float gEnv = 0.0f, gGain = 1.0f;
    bool gOpen = true;

    // eq (per channel)
    Biquad eqHp[2], eqMud[2], eqPres[2], eqAir[2];
    float lastEq[6] = { -999.0f, -999.0f, -999.0f, -999.0f, -999.0f, -999.0f };
    EqSet eqNow;

    // compressor
    float cGr = 0.0f, cRms = 0.0f, cAvgGr = 0.0f;

    // punch (transient shaper) and the delayed dry signal for the MIX knob
    float punchFast = 0.0f, punchSlow = 0.0f;
    DelayBuf mixDly[2];

    // saturation: compander exciter + console saturator (Abbey Road style chain)
    SatChain satChain;

    // drive level matching
    float dEnvIn = 0.0f, dEnvOut = 0.0f, dGainSm = 1.0f, dSumIn = 0.0f, dSumOut = 0.0f;

    // de-esser
    Biquad dessLp[2];
    float lastDessFreq = -1.0f;
    float envHigh = 0.0f, envFull = 0.0f, dessG = 1.0f;

    // drive + crusher
    HeavyDrive heavy;
    float dLpI[2] = { 0, 0 }, dLpO[2] = { 0, 0 }, dHI = 0.0f, dHO = 0.0f, dGH = 1.0f, dHSumI = 0.0f, dHSumO = 0.0f;   // keeps the top of the voice at its own level
    float held[2] = { 0.0f, 0.0f };
    float crushAcc = 1.0f;

    // underwater
    juce::dsp::StateVariableTPTFilter<float> uwFilter;
    float uwPhase = 0.0f;

    // flanger
    JetFlanger flanger;

    // helicopter / stutter
    float helPhase = 0.0f;
    std::vector<float> stutBuf[2];
    int stutWrite = 0, stutStart = 0, stutLen = 1, stutPos = 0;
    bool stutWasOn = false;

    // pan
    float panPhase = 0.0f;

    // double / chorus
    DelayBuf dblBuf;
    float dblPh1 = 0.0f, dblPh2 = 0.37f;
    DelayBuf chBuf[2];
    float chPhase = 0.0f;

    // delay
    LoFiDelay delay;

    // reverb + ghost
    RoomVerb room;
    CosmicVerb verbCosmic;
    ReverseVerb ghostRev;
    // PITCH stage
    PitchFormant pitFx[2];
    PitchFormantLive pitFxLive[2];
    bool liveMode = false;
    int pitLat() const { return liveMode ? PitchFormantLive::kLat : PitchFormant::kLat; }
    DelayBuf pitDly[2];
    bool pitchActive = false;
    float pitOnsetEnv = 0.0f, pitSilence = 0.0f, pitScoopEnv = 0.0f, pitDriftNz = 0.0f, pitDriftTgt = 0.0f;
    float pitPh1 = 0.0f, pitPh2 = 0.0f, pitStSm = 0.0f, pitFSm = 0.0f, pitEnvIn = 0.0f, pitEnvOut = 0.0f, pitGain = 1.0f;
    int pitDriftCount = 0;
    juce::Random pitRng { 4711 };
    DelayBuf ghostDly[2];
    int ghostLat = 0;
    bool ghostActive = false;
    float ghoHp = 0.0f, ghoHp2 = 0.0f, ghoLp[2] = { 0.0f, 0.0f };

    // envelopes
    float env = 0.0f, relCoef = 0.999f;
    float envG = 0.0f;

    // limiter
    float limG = 1.0f, limGs = 1.0f;
    int limLook = 72;
    DelayBuf limDly[2];

    // meters
    int scopeCount = 0, histCount = 0;
    float histMax = 0.0f, cpkIn = 0.0f, cpkOut = 0.0f;
    float hInMax = 0.0f, hLimIn = 0.0f, hLimGmin = 1.0f, hOutL = 0.0f, hOutR = 0.0f;
    float limEnvIn = 0.0f, limEnvOut = 0.0f, limAuto = 1.0f;

    void loadEffective(float* v) const;

    juce::dsp::FFT fft { kFftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) kFftSize, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, kFftSize> fftFifo {};
    std::array<float, kFftSize * 2> fftData {};
    std::array<float, kFftSize / 2> specSm {};
    int fftPos = 0;

    juce::AudioBuffer<float> dryBuf;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BaradProcessor)
};

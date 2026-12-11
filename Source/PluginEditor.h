#pragma once

#include <algorithm>
#include <array>
#include <memory>
#include <vector>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

enum PageId
{
    PgHome, PgTune, PgPitch, PgGate, PgEq, PgComp, PgSat, PgDess, PgDouble, PgChorus, PgDelay, PgVerb, PgGhost, PgLimit, PgSfx,
    NumPages
};

// Black + violet neon look, all drawn in code.
class NeonLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float startAngle, float endAngle,
                          juce::Slider&) override;
    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& b,
                          bool highlighted, bool down) override;
    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour& backgroundColour,
                              bool highlighted, bool down) override;
    void drawButtonText(juce::Graphics& g, juce::TextButton& b, bool highlighted, bool down) override;
};

// A knob with its name above and its value below.
class KnobControl : public juce::Component
{
public:
    KnobControl(BaradProcessor& p, int paramIndex);
    void paint(juce::Graphics&) override;
    void resized() override;

    void setCompact(bool c) { compact = c; resized(); repaint(); }

    int index;
    juce::Slider slider;
    bool compact = false;
    juce::String labelOverride;

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// The big display on the left: changes with the selected tab.
class ScreenView : public juce::Component, private juce::Timer
{
public:
    explicit ScreenView(BaradProcessor& p);
    ~ScreenView() override;

    void setPage(int newPage);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    void timerCallback() override;

    float getP(int index) const;
    void setP(int index, float value);

    void paintHome(juce::Graphics&, juce::Rectangle<float>);
    void paintTune(juce::Graphics&, juce::Rectangle<float>);
    void paintGate(juce::Graphics&, juce::Rectangle<float>);
    void paintEq(juce::Graphics&, juce::Rectangle<float>);
    void paintComp(juce::Graphics&, juce::Rectangle<float>);
    void paintSat(juce::Graphics&, juce::Rectangle<float>);
    void paintDess(juce::Graphics&, juce::Rectangle<float>);
    void paintDrive(juce::Graphics&, juce::Rectangle<float>);
    void paintCrush(juce::Graphics&, juce::Rectangle<float>);
    void paintStereo(juce::Graphics&, juce::Rectangle<float>);
    void paintSfx(juce::Graphics&, juce::Rectangle<float>);
    void paintPitch(juce::Graphics&, juce::Rectangle<float>);
    void paintChop(juce::Graphics&, juce::Rectangle<float>);
    void paintUnder(juce::Graphics&, juce::Rectangle<float>);
    void paintDelay(juce::Graphics&, juce::Rectangle<float>);
    void paintVerb(juce::Graphics&, juce::Rectangle<float>);
    void paintGhost(juce::Graphics&, juce::Rectangle<float>);
    void paintLimit(juce::Graphics&, juce::Rectangle<float>);

    // EQ helpers
    juce::Rectangle<float> eqPlot() const;
    float eqX(float freq) const;
    float eqY(float db) const;
    float eqFreqFromX(float x) const;
    float eqDbFromY(float y) const;
    float eqResponseDb(float freq, const EqSet& e) const;
    EqSet currentEq() const;
    juce::Point<float> eqDotPos(int dot) const;

    BaradProcessor& proc;
    int page = PgEq;
    int dragDot = -1;

    float uiIn = 0.0f, uiOut[2] = { 0.0f, 0.0f };
    float uiPhase = 0.0f;
    float uiComp = 0.0f, uiDess = 0.0f, uiLim = 0.0f;
    float tuneCenter = 60.0f;
    juce::Image frameImg;                 // the metal frame, drawn once
    float satHist[3][160] = {};           // SATURATE screen: how much each band was lifted, over time
    int satHistPos = 0;

    // voice "hits" that start the delay / reverb pictures
    struct Hit { float born, strength; };
    std::vector<Hit> hits;
    float uiTime = 0.0f, hitSlow = 0.0f, lastHit = -10.0f;

    // sparks that fly out of every hit (REVERB screen) and the measured stereo picture (DOUBLE / CHORUS)
    struct Glint { float x, y, vx, vy, life, maxLife, size; };
    std::vector<Glint> glints;
    juce::Random uiRng;
    float stCorr = 1.0f, stWidth = 0.0f;


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ScreenView)
};

// The little "rack meter" under the knobs on pages that would otherwise be half empty:
// level meters, gain-reduction meters with a dB scale, the saturation lift, ...
class MeterModule : public juce::Component
{
public:
    explicit MeterModule(BaradProcessor& p) : proc(p) { setInterceptsMouseClicks(false, false); }
    void setPage(int pg);
    int rowCount() const;            // 0 = this page has no meter
    int wantedHeight() const;
    void tick();                     // 30 times a second
    void paint(juce::Graphics&) override;

private:
    struct Row
    {
        juce::String name, text;
        float v = 0.0f, hold = -1.0f;      // 0..1
        int scale = 0;                      // 0 = level -60..0, 1 = GR 24 dB, 2 = GR 12 dB, 3 = lift 9 dB
        bool pink = false;
        float marker = -1.0f;               // 0..1, e.g. the gate threshold
    };
    void buildRows(std::vector<Row>& rows) const;
    static float lvl(float lin) { return juce::jlimit(0.0f, 1.0f, (20.0f * std::log10(std::max(lin, 1.0e-5f)) + 60.0f) / 60.0f); }

    BaradProcessor& proc;
    int page = PgHome;
    float inS = 0.0f, outS[2] = { 0.0f, 0.0f }, grS = 0.0f, lift[3] = { 0.0f, 0.0f, 0.0f };
    float hold[3] = { 0.0f, 0.0f, 0.0f };
    int holdT[3] = { 0, 0, 0 };
    bool gateOpen = true;
};

// The glowing ON / OFF lamp on top of a section tab.
class PowerLed : public juce::Component
{
public:
    PowerLed(BaradProcessor& p, int paramIndex, juce::Component* tabToRepaint);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void refresh();
    bool isOn() const { return on; }

private:
    BaradProcessor& proc;
    int index;
    juce::Component* tab;
    bool on = true;
};

class BaradEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BaradEditor(BaradProcessor&);
    ~BaradEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:

    void timerCallback() override;
    void buildCache();
    void setPage(int newPage);
    void layoutPage();

    BaradProcessor& baradProc;
    NeonLookAndFeel lnf;

    std::vector<std::unique_ptr<juce::TextButton>> tabs;
    std::vector<std::unique_ptr<PowerLed>> leds;                 // one per tab (empty for HOME / PRESETS)
    std::vector<std::unique_ptr<juce::TextButton>> keyBtns;      // TUNE page: 12 keys
    std::vector<std::unique_ptr<juce::TextButton>> scaleBtns;    // TUNE page: 7 scales
    void setParamValue(int index, float value);
    std::unique_ptr<juce::ToggleButton> liveBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> liveAtt;
    std::unique_ptr<juce::ToggleButton> pingBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> pingAtt;
    std::unique_ptr<juce::ToggleButton> listenBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> listenAtt;
    std::vector<std::unique_ptr<KnobControl>> knobs;      // one slot per parameter (empty for switches)

    ScreenView screen;
    MeterModule meters { baradProc };

    juce::Image cache, stripImg;
    int page = PgHome;
    float meterSm[2] = { 0.0f, 0.0f };

    struct Spark { float x, y, v, s, ph; };
    std::array<Spark, 18> sparks {};
    float hdrPhase = 0.0f;
    juce::Random hdrRng;

    // living syrup in the bottom bar (outside the working area)
    struct Drop { float x, y, vx, vy, life, size; bool bubble; };
    std::vector<Drop> drops;
    std::array<float, NumParams> lastNorm {};
    bool lastInit = false;
    float act = 0.0f, tilt = 0.0f, fill = 0.0f, fillTarget = 0.0f, outLv = 0.0f, fxPhase = 0.0f;
    float rippleAmp = 0.0f, cupLevel = 1.0f;
    juce::Random fxRng;

    static juce::Rectangle<float> trough() { return { 10.0f, 584.0f, 920.0f, 66.0f }; }
    void updateFx();
    float poolY(float x, juce::Rectangle<float> inner, float phaseShift) const;
    void paintBar(juce::Graphics&);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BaradEditor)
};

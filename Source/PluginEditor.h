#pragma once

#include <algorithm>
#include <array>
#include <memory>
#include <vector>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

enum PageId
{
    PgHome, PgTune, PgGate, PgEq, PgComp, PgSat, PgDess, PgDouble, PgChorus, PgDelay, PgVerb, PgGhost, PgLimit, PgSfx, PgPresets,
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

    // voice "hits" that start the delay / reverb pictures
    struct Hit { float born, strength; };
    std::vector<Hit> hits;
    float uiTime = 0.0f, hitSlow = 0.0f, lastHit = -10.0f;


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ScreenView)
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
    void applyPreset(int index);

    BaradProcessor& baradProc;
    NeonLookAndFeel lnf;

    std::vector<std::unique_ptr<juce::TextButton>> tabs;
    std::vector<std::unique_ptr<PowerLed>> leds;                 // one per tab (empty for HOME / PRESETS)
    std::vector<std::unique_ptr<juce::TextButton>> presetButtons;
    std::vector<std::unique_ptr<juce::TextButton>> keyBtns;      // TUNE page: 12 keys
    std::vector<std::unique_ptr<juce::TextButton>> scaleBtns;    // TUNE page: 7 scales
    void setParamValue(int index, float value);
    std::unique_ptr<juce::ToggleButton> pingBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> pingAtt;
    std::unique_ptr<juce::ToggleButton> listenBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> listenAtt;
    std::vector<std::unique_ptr<KnobControl>> knobs;      // one slot per parameter (empty for switches)

    ScreenView screen;

    juce::Image cache;
    int page = PgHome;
    juce::String presetName { "INIT" };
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
    float act = 0.0f, tilt = 0.0f, fill = 0.25f, outLv = 0.0f, fxPhase = 0.0f;
    float rippleAmp = 0.0f, cupLevel = 1.0f;
    juce::Random fxRng;

    static juce::Rectangle<float> trough() { return { 10.0f, 584.0f, 920.0f, 66.0f }; }
    void updateFx();
    float poolY(float x, juce::Rectangle<float> inner, float phaseShift) const;
    void paintBar(juce::Graphics&);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BaradEditor)
};

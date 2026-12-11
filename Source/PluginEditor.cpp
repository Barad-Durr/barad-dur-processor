#include "PluginEditor.h"
#include "Assets.h"
#include "Presets.h"

namespace
{
    const juce::Colour kBg      (8, 6, 16);
    const juce::Colour kPanel   (18, 12, 34);
    const juce::Colour kPanel2  (26, 17, 48);
    const juce::Colour kViolet  (176, 80, 255);
    const juce::Colour kPink    (255, 70, 200);
    const juce::Colour kLight   (235, 220, 255);
    const juce::Colour kDim     (130, 112, 170);

    const char* const kTabNames[NumPages] = {
        "HOME", "TUNE", "GATE", "EQ", "COMP", "SATURATE", "DE-ESS", "DOUBLE", "CHORUS", "DELAY", "VERB", "GHOST", "LIMIT", "SFX", "PRESETS"
    };

    const std::vector<int>& pageKnobs(int page)
    {
        static const std::vector<std::vector<int>> t = {
            { pTone, pAirMacro },
            { pTuneRetune, pTuneAmt },
            { pGateThr },
            { pLowCut, pBody, pPres, pAir },
            { pCompress, pMakeup },
            { pSat },
            { pDessAmt, pDessFreq },
            { pDblAmt, pDblWidth },
            { pChMix, pChDepth },
            { pDlyMix, pDlyFb },
            { pVerbDecay, pVerbMix, pVerbBloom, pVerbSize },
            { pGhost },
            { pLimGain },
            { pDist, pBits, pFlgMix, pUnder, pPan, pSpeed, pHeli },
            {}
        };
        return t[(size_t) page];
    }

    // the small knobs in the strip under the two big panels
    const std::vector<int>& secondaryKnobs(int page)
    {
        static const std::vector<std::vector<int>> t = {
            { pIn, pPunch, pMix, pOut },
            {},
            {},
            { pMudF, pPresF },
            {},
            {},
            {},
            { pDblDet, pDblTime },
            { pChRate },
            { pDlyTime, pDlyTone },
            { pVerbPre, pVerbMetal },
            {},
            {},
            {},
            {}
        };
        return t[(size_t) page];
    }

    void glowText(juce::Graphics& g, const juce::String& text, juce::Rectangle<int> r,
                  juce::Colour c, juce::Justification j)
    {
        for (int i = 3; i >= 1; --i)
        {
            g.setColour(c.withAlpha(0.10f));
            for (int dx = -i; dx <= i; dx += i)
                for (int dy = -i; dy <= i; dy += i)
                    g.drawText(text, r.translated(dx, dy), j, false);
        }
        g.setColour(c.brighter(0.5f));
        g.drawText(text, r, j, false);
    }

    void glowLine(juce::Graphics& g, const juce::Path& p, juce::Colour c, float w)
    {
        g.setColour(c.withAlpha(0.12f));
        g.strokePath(p, juce::PathStrokeType(w * 5.0f));
        g.setColour(c.withAlpha(0.25f));
        g.strokePath(p, juce::PathStrokeType(w * 2.5f));
        g.setColour(c.brighter(0.4f));
        g.strokePath(p, juce::PathStrokeType(w));
    }

    juce::Font monoFont(float size, bool bold = false)
    {
        return juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), size * 0.9f,
                                            bold ? juce::Font::bold : juce::Font::plain));
    }

    // a rectangle with its corners cut off at 45 degrees (sharp, "hardware" look)
    juce::Path chamfer(juce::Rectangle<float> r, float c)
    {
        juce::Path p;
        p.startNewSubPath(r.getX() + c, r.getY());
        p.lineTo(r.getRight() - c, r.getY());
        p.lineTo(r.getRight(), r.getY() + c);
        p.lineTo(r.getRight(), r.getBottom() - c);
        p.lineTo(r.getRight() - c, r.getBottom());
        p.lineTo(r.getX() + c, r.getBottom());
        p.lineTo(r.getX(), r.getBottom() - c);
        p.lineTo(r.getX(), r.getY() + c);
        p.closeSubPath();
        return p;
    }

    // the live spectrum as a smooth hill (log frequency 20 Hz - 20 kHz), smoothed between FFT bins
    juce::Path makeSpectrumPath(const BaradProcessor& proc, juce::Rectangle<float> r, float heightScale)
    {
        const double sr = juce::jmax(8000.0, proc.getSampleRateForUi());
        const int bins = BaradProcessor::kFftSize / 2;
        const int px = juce::jmax(4, (int) r.getWidth());
        std::vector<float> lv((size_t) px + 1, 0.0f);
        auto S = [&](int b) { return proc.spectrum[(size_t) juce::jlimit(1, bins - 1, b)].load(); };
        for (int i = 0; i <= px; ++i)
        {
            const float f0 = 20.0f * std::pow(1000.0f, (float) i / (float) px);
            const float f1 = 20.0f * std::pow(1000.0f, (float) (i + 1) / (float) px);
            const float pos = f0 / (float) (sr * 0.5) * (float) bins;
            const int i1 = (int) std::floor(pos);
            const float t = pos - (float) i1;
            const float p0 = S(i1 - 1), p1 = S(i1), p2 = S(i1 + 1), p3 = S(i1 + 2);
            float m = 0.5f * ((2.0f * p1) + (-p0 + p2) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t * t
                              + (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t * t * t);
            const int b0 = (int) pos;
            const int b1 = (int) (f1 / (float) (sr * 0.5) * (float) bins);
            if (b1 > b0 + 1)
            {
                float mx = -120.0f;
                for (int b = b0; b <= b1; ++b)
                    mx = std::max(mx, S(b));
                m = 0.5f * (m + mx);
            }
            lv[(size_t) i] = juce::jlimit(0.0f, 1.0f, (m + 100.0f) / 70.0f);
        }
        for (int pass = 0; pass < 3; ++pass)
        {
            const auto c = lv;
            for (int i = 1; i < px; ++i)
                lv[(size_t) i] = 0.25f * c[(size_t) i - 1] + 0.5f * c[(size_t) i] + 0.25f * c[(size_t) i + 1];
        }
        juce::Path sp;
        sp.startNewSubPath(r.getX(), r.getBottom());
        for (int i = 0; i <= px; ++i)
            sp.lineTo(r.getX() + r.getWidth() * (float) i / (float) px,
                      r.getBottom() - lv[(size_t) i] * r.getHeight() * heightScale);
        sp.lineTo(r.getRight(), r.getBottom());
        sp.closeSubPath();
        return sp;
    }

    void drawScrew(juce::Graphics& g, float cx, float cy)
    {
        juce::ColourGradient cg(juce::Colour(150, 140, 175), cx - 2.0f, cy - 2.0f,
                                juce::Colour(30, 24, 48), cx + 3.0f, cy + 3.0f, false);
        g.setGradientFill(cg);
        g.fillEllipse(cx - 3.5f, cy - 3.5f, 7.0f, 7.0f);
        g.setColour(juce::Colour(10, 6, 20));
        g.drawLine(cx - 2.0f, cy + 1.0f, cx + 2.0f, cy - 1.0f, 1.2f);
    }

    // metal bezel + dark glass with cut corners, used for the screen and the knob panel
    void drawGlassPanel(juce::Graphics& g, juce::Rectangle<float> r)
    {
        const auto outer = chamfer(r, 12.0f);
        juce::ColourGradient bez(juce::Colour(74, 64, 98), r.getX(), r.getY(),
                                 juce::Colour(14, 10, 26), r.getX(), r.getBottom(), false);
        g.setGradientFill(bez);
        g.fillPath(outer);
        g.setColour(juce::Colours::white.withAlpha(0.16f));
        g.strokePath(outer, juce::PathStrokeType(1.0f));
        g.setColour(kViolet.withAlpha(0.35f));
        g.strokePath(chamfer(r.reduced(1.5f), 11.0f), juce::PathStrokeType(1.0f));

        const auto in = r.reduced(6.0f);
        const auto inner = chamfer(in, 8.0f);
        juce::ColourGradient glass(juce::Colour(24, 12, 48).withAlpha(0.88f), in.getX(), in.getY(),
                                   juce::Colour(5, 3, 11).withAlpha(0.9f), in.getX(), in.getBottom(), false);
        g.setGradientFill(glass);
        g.fillPath(inner);

        g.saveState();
        g.reduceClipRegion(inner);
        g.setColour(juce::Colours::white.withAlpha(0.02f));
        for (float y = in.getY(); y < in.getBottom(); y += 3.0f)
            g.fillRect(in.getX(), y, in.getWidth(), 1.0f);
        juce::ColourGradient gloss(juce::Colours::white.withAlpha(0.06f), in.getX(), in.getY(),
                                   juce::Colours::transparentWhite, in.getX(), in.getY() + in.getHeight() * 0.25f, false);
        g.setGradientFill(gloss);
        g.fillRect(in.withHeight(in.getHeight() * 0.25f));
        g.restoreState();

        g.setColour(kViolet.withAlpha(0.55f));
        g.strokePath(inner, juce::PathStrokeType(1.2f));

        drawScrew(g, r.getX() + 4.0f + 5.0f, r.getBottom() - 9.0f);
        drawScrew(g, r.getRight() - 9.0f, r.getBottom() - 9.0f);
    }

    void drawScreenFrame(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title)
    {
        drawGlassPanel(g, r);
        g.setColour(kDim);
        g.setFont(monoFont(11.0f, true));
        g.drawText(title, r.reduced(20.0f, 10.0f).removeFromTop(16.0f).toNearestInt(),
                   juce::Justification::centredLeft, false);
    }

    void drawGrid(juce::Graphics& g, juce::Rectangle<float> r, int nx, int ny)
    {
        g.setColour(kViolet.withAlpha(0.10f));
        for (int i = 0; i <= nx; ++i)
        {
            const float x = r.getX() + r.getWidth() * (float) i / (float) nx;
            g.drawVerticalLine((int) x, r.getY(), r.getBottom());
        }
        for (int j = 0; j <= ny; ++j)
        {
            const float y = r.getY() + r.getHeight() * (float) j / (float) ny;
            g.drawHorizontalLine((int) y, r.getX(), r.getRight());
        }
    }

    void drawBar(juce::Graphics& g, juce::Rectangle<float> r, float v01, juce::Colour c)
    {
        g.setColour(juce::Colour(30, 20, 54));
        g.fillRoundedRectangle(r, 3.0f);
        v01 = juce::jlimit(0.0f, 1.0f, v01);
        auto f = r.withWidth(r.getWidth() * v01);
        g.setColour(c.withAlpha(0.35f));
        g.fillRoundedRectangle(f.expanded(0.0f, 1.5f), 3.0f);
        g.setColour(c);
        g.fillRoundedRectangle(f, 3.0f);
        if (f.getWidth() > 3.0f)
        {
            g.setColour(juce::Colours::white.withAlpha(0.25f));
            g.fillRoundedRectangle(f.withHeight(f.getHeight() * 0.4f).reduced(1.0f, 0.5f), 2.0f);
        }
    }
}

// =============================================================================
// Look and feel
// =============================================================================
void NeonLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                       float sliderPos, float startAngle, float endAngle,
                                       juce::Slider& s)
{
    const auto b = juce::Rectangle<float>((float) x, (float) y, (float) width, (float) height);
    const auto c = b.getCentre();
    const float r = (float) juce::jmin(width, height) * 0.5f;
    const bool hot = s.isMouseOverOrDragging();

    if (s.isMouseButtonDown())
    {
        juce::ColourGradient halo(kPink.withAlpha(0.38f), c.x, c.y, juce::Colours::transparentBlack,
                                  c.x + r * 1.25f, c.y, true);
        g.setGradientFill(halo);
        g.fillEllipse(c.x - r * 1.25f, c.y - r * 1.25f, r * 2.5f, r * 2.5f);
    }

    // LED ring
    const int leds = 23;
    const float ringR = r - 3.0f;
    for (int i = 0; i < leds; ++i)
    {
        const float t = (float) i / (float) (leds - 1);
        const float a = startAngle + t * (endAngle - startAngle);
        const float px = c.x + std::sin(a) * ringR;
        const float py = c.y - std::cos(a) * ringR;
        const bool lit = t <= sliderPos + 0.001f;
        const auto col = kViolet.brighter(0.6f).interpolatedWith(juce::Colours::white, 0.35f * t);
        if (lit)
        {
            g.setColour(col.withAlpha(0.22f));
            g.fillEllipse(px - 3.6f, py - 3.6f, 7.2f, 7.2f);
            g.setColour(col);
            g.fillEllipse(px - 1.8f, py - 1.8f, 3.6f, 3.6f);
        }
        else
        {
            g.setColour(juce::Colours::white.withAlpha(0.38f));
            g.fillEllipse(px - 1.3f, py - 1.3f, 2.6f, 2.6f);
        }
    }

    // metal disc: shadow, knurled edge, brushed face
    const float dr = r - 12.0f;
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.fillEllipse(c.x - dr + 1.0f, c.y - dr + 4.0f, dr * 2.0f, dr * 2.0f);

    g.setColour(juce::Colour(14, 9, 26));
    g.fillEllipse(c.x - dr, c.y - dr, dr * 2.0f, dr * 2.0f);
    g.setColour(juce::Colour(96, 92, 112));
    for (int i = 0; i < 40; ++i)
    {
        const float a2 = (float) i / 40.0f * juce::MathConstants<float>::twoPi;
        g.drawLine(c.x + std::sin(a2) * (dr - 2.5f), c.y - std::cos(a2) * (dr - 2.5f),
                   c.x + std::sin(a2) * dr, c.y - std::cos(a2) * dr, 1.0f);
    }
    const float fr = dr - 3.5f;
    juce::ColourGradient grad(juce::Colour(112, 108, 126), c.x - fr * 0.5f, c.y - fr * 0.7f,
                              juce::Colour(20, 18, 28), c.x + fr * 0.6f, c.y + fr * 0.8f, false);
    grad.addColour(0.45, juce::Colour(58, 55, 70));
    g.setGradientFill(grad);
    g.fillEllipse(c.x - fr, c.y - fr, fr * 2.0f, fr * 2.0f);
    const float cr = fr * 0.55f;
    juce::ColourGradient cap(juce::Colour(40, 38, 50), c.x, c.y - cr, juce::Colour(12, 11, 18), c.x, c.y + cr, false);
    g.setGradientFill(cap);
    g.fillEllipse(c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f);
    g.setColour(hot ? kViolet : juce::Colours::white.withAlpha(0.18f));
    g.drawEllipse(c.x - fr, c.y - fr, fr * 2.0f, fr * 2.0f, 1.0f);
    g.setColour(juce::Colours::white.withAlpha(0.10f));
    g.drawEllipse(c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f, 1.0f);

    // pointer
    const float a = startAngle + sliderPos * (endAngle - startAngle);
    juce::Path p;
    p.addRectangle(-1.1f, -fr + 3.0f, 2.2f, fr * 0.55f);
    p.applyTransform(juce::AffineTransform::rotation(a).translated(c.x, c.y));
    g.setColour(kViolet.withAlpha(0.35f));
    g.strokePath(p, juce::PathStrokeType(4.0f));
    g.setColour(juce::Colours::white);
    g.fillPath(p);
}

void NeonLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool hl, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced(2.0f);
    const bool on = b.getToggleState();
    const auto shape = chamfer(r, 7.0f);
    g.setColour(on ? kViolet.withAlpha(0.28f) : juce::Colour(24, 16, 44));
    g.fillPath(shape);
    g.setColour(on ? kPink : (hl ? kViolet : kViolet.withAlpha(0.45f)));
    g.strokePath(shape, juce::PathStrokeType(on ? 1.6f : 1.1f));
    g.setColour(on ? kLight : kDim);
    g.setFont(monoFont(12.0f, true));
    g.drawText(b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, false);
}

void NeonLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                           bool hl, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced(1.0f);
    const bool on = b.getToggleState();
    if (b.getRadioGroupId() != 0)
    {
        // tab: a bold metal-violet plate, lit up when selected, dark when its effect is switched off
        const bool fxOff = (bool) b.getProperties().getWithDefault("off", false);
        auto pr = b.getLocalBounds().toFloat().reduced(1.5f, 1.0f);
        const auto plate = chamfer(pr, 6.0f);
        juce::Colour top, bot;
        if (on)       { top = juce::Colour(132, 70, 240); bot = juce::Colour(60, 24, 132); }
        else if (fxOff) { top = juce::Colour(38, 30, 54); bot = juce::Colour(15, 12, 27); }
        else          { top = juce::Colour(62, 36, 112); bot = juce::Colour(24, 13, 50); }
        if (hl && !on) { top = top.brighter(0.25f); bot = bot.brighter(0.2f); }
        if (on)
        {
            g.setColour(kViolet.withAlpha(0.22f));
            g.strokePath(plate, juce::PathStrokeType(5.0f));
        }
        g.setGradientFill(juce::ColourGradient(top, 0.0f, pr.getY(), bot, 0.0f, pr.getBottom(), false));
        g.fillPath(plate);
        g.setColour(juce::Colours::white.withAlpha(on ? 0.30f : 0.12f));
        g.drawLine(pr.getX() + 7.0f, pr.getY() + 1.5f, pr.getRight() - 7.0f, pr.getY() + 1.5f, 1.0f);
        g.setColour(on ? kPink : kViolet.withAlpha(hl ? 0.85f : 0.55f));
        g.strokePath(plate, juce::PathStrokeType(on ? 1.8f : 1.3f));
        if (on)
        {
            g.setColour(kPink);
            g.fillRect(pr.getX() + 8.0f, pr.getBottom() - 3.0f, pr.getWidth() - 16.0f, 2.0f);
        }
    }
    else
    {
        const auto shape = chamfer(r, 5.0f);
        g.setColour(down ? kViolet.withAlpha(0.35f) : (hl ? kPanel2.brighter(0.15f) : kPanel2));
        g.fillPath(shape);
        g.setColour(on ? kPink : kViolet.withAlpha(hl ? 0.9f : 0.45f));
        g.strokePath(shape, juce::PathStrokeType(on ? 1.6f : 1.0f));
    }
}

void NeonLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool on = b.getToggleState();
    const bool tab = b.getRadioGroupId() != 0;
    const bool fxOff = (bool) b.getProperties().getWithDefault("off", false);
    const bool hasLed = (bool) b.getProperties().getWithDefault("led", false);
    g.setFont(monoFont(tab ? (b.getButtonText().length() > 6 ? 10.5f : 12.0f) : (b.getHeight() < 30 ? 10.5f : 11.5f), true));
    if (tab)
        g.setColour(on ? juce::Colours::white : (fxOff ? kDim.withAlpha(0.55f) : juce::Colour(210, 196, 245)));
    else
        g.setColour(on ? kLight : kDim);
    auto tr = b.getLocalBounds();
    if (tab && hasLed)
        tr.removeFromTop(15);
    g.drawText(b.getButtonText(), tr, juce::Justification::centred, false);
}

// =============================================================================
// Knob
// =============================================================================
KnobControl::KnobControl(BaradProcessor& p, int paramIndex) : index(paramIndex)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.2f,
                               juce::MathConstants<float>::pi * 2.8f, true);
    slider.setDoubleClickReturnValue(true, paramDefs()[index].def);
    slider.setPopupDisplayEnabled(false, false, nullptr);
    addAndMakeVisible(slider);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        p.apvts, paramDefs()[index].id, slider);
    slider.onValueChange = [this] { repaint(); };
}

void KnobControl::resized()
{
    auto r = getLocalBounds();
    if (compact)
    {
        r.removeFromTop(12);
        const int s = juce::jmin(r.getHeight(), 56);
        slider.setBounds(r.removeFromLeft(s));
        return;
    }
    r.removeFromTop(18);
    r.removeFromBottom(18);
    slider.setBounds(r);
}

void KnobControl::paint(juce::Graphics& g)
{
    auto r = getLocalBounds();
    if (compact)
    {
        g.setFont(monoFont(9.5f, true));
        g.setColour(kDim);
        g.drawText(paramDefs()[index].name, r.removeFromTop(12), juce::Justification::centredLeft, false);
        const auto sb = slider.getBounds();
        g.setFont(monoFont(13.0f, true));
        g.setColour(kLight);
        g.drawText(formatParam(index, (float) slider.getValue()),
                   juce::Rectangle<int>(sb.getRight() + 8, sb.getY(), getWidth() - sb.getRight() - 8, sb.getHeight()),
                   juce::Justification::centredLeft, false);
        return;
    }
    g.setFont(monoFont(getWidth() < 100 ? 10.0f : 11.0f, true));
    g.setColour(kDim.brighter(0.5f));
    g.drawText(labelOverride.isNotEmpty() ? labelOverride : juce::String(paramDefs()[index].name),
               r.removeFromTop(18), juce::Justification::centred, false);
    g.setFont(monoFont(12.0f, true));
    g.setColour(kLight);
    g.drawText(formatParam(index, (float) slider.getValue()), r.removeFromBottom(18),
               juce::Justification::centred, false);
}

// =============================================================================
// Screen
// =============================================================================
ScreenView::ScreenView(BaradProcessor& p) : proc(p)
{
    startTimerHz(30);
}

ScreenView::~ScreenView() { stopTimer(); }

void ScreenView::setPage(int newPage)
{
    page = newPage;
    repaint();
}

float ScreenView::getP(int i) const
{
    float v[NumParams];
    for (int k = 0; k < NumParams; ++k)
    {
        auto* r = isInternal(k) ? nullptr : proc.apvts.getRawParameterValue(paramDefs()[k].id);
        v[k] = r != nullptr ? r->load() : paramDefs()[k].def;
    }
    deriveParams(v);
    return v[i];
}

void ScreenView::setP(int i, float v)
{
    if (auto* prm = proc.apvts.getParameter(paramDefs()[i].id))
        prm->setValueNotifyingHost(prm->convertTo0to1(juce::jlimit(paramDefs()[i].mn, paramDefs()[i].mx, v)));
}

void ScreenView::timerCallback()
{
    auto sm = [](float& cur, float target) { cur = target > cur ? target : cur * 0.85f + target * 0.15f; };
    sm(uiIn, proc.inPeak.load());
    sm(uiOut[0], proc.outPeak[0].load());
    sm(uiOut[1], proc.outPeak[1].load());
    uiPhase += 0.07f;
    uiTime += 1.0f / 30.0f;
    // a new "hit": the voice suddenly gets louder than its own recent average
    hitSlow += (uiIn - hitSlow) * 0.06f;
    if (uiIn > hitSlow * 1.5f + 0.02f && uiTime - lastHit > 0.2f)
    {
        lastHit = uiTime;
        hits.push_back({ uiTime, juce::jlimit(0.25f, 1.0f, uiIn * 2.5f) });
    }
    hits.erase(std::remove_if(hits.begin(), hits.end(), [this](const Hit& h) { return uiTime - h.born > 14.0f; }), hits.end());
    if (hits.size() > 40) hits.erase(hits.begin());
    uiComp = uiComp * 0.8f + proc.compGR.load() * 0.2f;
    uiDess = uiDess * 0.8f + proc.dessGR.load() * 0.2f;
    uiLim  = uiLim * 0.8f + proc.limGR.load() * 0.2f;
    repaint();
}

void ScreenView::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    static const char* titles[NumPages] = {
        "LIVE VOICE", "PITCH CORRECTION  -  grey = you, purple = tuned", "NOISE GATE", "EQUALIZER  -  drag the dots", "COMPRESSOR  -  grey = you, purple = after", "SATURATION  -  harmonics", "DE-ESSER", "DOUBLER  /  STEREO FIELD",
        "CHORUS  /  STEREO FIELD", "DELAY", "REVERB", "GHOST", "LIMITER", "SOUND FX  -  each lane lights up when its knob is on", "PRESETS"
    };
    drawScreenFrame(g, r, titles[page]);
    auto area = r.reduced(16.0f, 30.0f);
    area.removeFromBottom(2.0f);

    switch (page)
    {
        case PgHome:    paintHome(g, area); break;
        case PgTune:    paintTune(g, area); break;
        case PgGate:    paintGate(g, area); break;
        case PgEq:      paintEq(g, area); break;
        case PgComp:    paintComp(g, area); break;
        case PgSat:     paintSat(g, area); break;
        case PgDess:    paintDess(g, area); break;
        case PgSfx:     paintSfx(g, area); break;
        case PgDouble:
        case PgChorus:  paintStereo(g, area); break;
        case PgDelay:   paintDelay(g, area); break;
        case PgVerb:    paintVerb(g, area); break;
        case PgGhost:   paintGhost(g, area); break;
        case PgLimit:   paintLimit(g, area); break;
        default:
            g.setColour(kDim);
            g.setFont(monoFont(14.0f));
            g.drawFittedText("Pick a preset on the right.\nEvery knob stays free after loading it.",
                             area.toNearestInt(), juce::Justification::centred, 3);
            break;
    }

}

void ScreenView::paintHome(juce::Graphics& g, juce::Rectangle<float> a)
{
    auto wave = a.removeFromTop(a.getHeight() - 70.0f);
    drawGrid(g, wave, 8, 4);
    const int n = BaradProcessor::kHist;
    const int pos = proc.histPos.load();
    const float mid = wave.getCentreY();
    juce::Path p;
    for (int i = 0; i < n; ++i)
    {
        const float v = juce::jlimit(0.0f, 1.0f, proc.histPeak[(size_t) ((pos + i) % n)].load());
        const float x = wave.getX() + wave.getWidth() * (float) i / (float) (n - 1);
        const float h = std::pow(v, 0.6f) * wave.getHeight() * 0.48f;
        p.startNewSubPath(x, mid - h);
        p.lineTo(x, mid + h);
    }
    glowLine(g, p, kViolet, 2.0f);

    auto m = a.reduced(0.0f, 8.0f);
    auto one = [&](const char* label, float v) {
        auto row = m.removeFromTop(16.0f);
        g.setColour(kDim);
        g.setFont(monoFont(11.0f, true));
        g.drawText(label, row.removeFromLeft(48.0f).toNearestInt(), juce::Justification::centredLeft, false);
        drawBar(g, row.reduced(0.0f, 4.0f), std::pow(juce::jlimit(0.0f, 1.0f, v), 0.5f), kViolet.interpolatedWith(kPink, v));
        m.removeFromTop(4.0f);
    };
    one("IN", uiIn);
    one("OUT L", uiOut[0]);
    one("OUT R", uiOut[1]);
}

void ScreenView::paintTune(juce::Graphics& g, juce::Rectangle<float> a)
{
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    auto noteName = [](int n) { return juce::String(names[((n % 12) + 12) % 12]) + juce::String(n / 12 - 1); };

    const auto& tune = proc.tune;
    const int N = TuneEngine::kHistN;
    const int head = tune.histPos.load();
    const int key = (int) std::lround(getP(pTuneKey));
    const int scale = (int) std::lround(getP(pTuneScale));

    // keep the view centred on where the voice is
    float sum = 0.0f;
    int cnt = 0;
    for (int i = N - 60; i < N; ++i)
    {
        const float v = tune.histIn[(size_t) ((head + i) % N)].load();
        if (v > 0.0f) { sum += v; ++cnt; }
    }
    if (cnt > 0)
        tuneCenter += (sum / (float) cnt - tuneCenter) * 0.06f;

    auto plot = a;
    auto lab = plot.removeFromLeft(44.0f);
    const float span = 15.0f;
    const float lo = tuneCenter - span * 0.5f;
    auto yOf = [&](float midi) { return plot.getBottom() - (midi - lo) / span * plot.getHeight(); };

    g.setFont(monoFont(10.0f, true));
    for (int n = (int) std::ceil(lo); n <= (int) std::floor(lo + span); ++n)
    {
        const bool ok = TuneEngine::allowed(((n % 12) + 12) % 12, key, scale);
        const float y = yOf((float) n);
        g.setColour(kViolet.withAlpha(ok ? 0.22f : 0.06f));
        g.drawHorizontalLine((int) y, plot.getX(), plot.getRight());
        g.setColour(ok ? kLight : kDim.withAlpha(0.5f));
        g.drawText(noteName(n), juce::Rectangle<float>(lab.getX(), y - 7.0f, lab.getWidth() - 6.0f, 14.0f).toNearestInt(),
                   juce::Justification::centredRight, false);
    }

    g.saveState();
    g.reduceClipRegion(plot.toNearestInt());

    juce::Path pin, pout;
    bool penIn = false, penOut = false;
    for (int i = 0; i < N; ++i)
    {
        const int idx = (head + i) % N;
        const float x = plot.getX() + plot.getWidth() * (float) i / (float) (N - 1);
        const float vi = tune.histIn[(size_t) idx].load();
        const float vo = tune.histOut[(size_t) idx].load();
        if (vi > 0.0f)
        {
            if (!penIn) { pin.startNewSubPath(x, yOf(vi)); penIn = true; } else pin.lineTo(x, yOf(vi));
        }
        else penIn = false;
        if (vo > 0.0f)
        {
            if (!penOut) { pout.startNewSubPath(x, yOf(vo)); penOut = true; } else pout.lineTo(x, yOf(vo));
        }
        else penOut = false;
    }
    g.setColour(kLight.withAlpha(0.45f));
    g.strokePath(pin, juce::PathStrokeType(1.2f));
    glowLine(g, pout, kViolet, 1.8f);
    g.restoreState();

    // readout: what you sang, how far off, and where it was moved to
    const int last = (head + N - 1) % N;
    const float li = tune.histIn[(size_t) last].load();
    const float lo2 = tune.histOut[(size_t) last].load();
    juce::String text = "LISTENING...";
    if (li > 0.0f)
    {
        const int nIn = (int) std::lround(li);
        const int cents = (int) std::lround((li - (float) nIn) * 100.0f);
        text = noteName(nIn) + "  " + (cents >= 0 ? "+" : "") + juce::String(cents) + " ct   >   "
             + noteName((int) std::lround(lo2));
    }
    auto box = juce::Rectangle<float>(plot.getCentreX() - 120.0f, plot.getY() + 8.0f, 240.0f, 26.0f);
    g.setColour(juce::Colour(10, 6, 22).withAlpha(0.75f));
    g.fillPath(chamfer(box, 6.0f));
    g.setColour(kViolet.withAlpha(0.6f));
    g.strokePath(chamfer(box, 6.0f), juce::PathStrokeType(1.1f));
    g.setColour(kLight);
    g.setFont(monoFont(13.0f, true));
    g.drawText(text, box.toNearestInt(), juce::Justification::centred, false);

    g.setFont(monoFont(10.0f));
    g.setColour(kDim);
    g.drawText("GREY = IN    PURPLE = TUNED", plot.removeFromBottom(18.0f).toNearestInt(),
               juce::Justification::centredRight, false);
}

void ScreenView::paintGate(juce::Graphics& g, juce::Rectangle<float> a)
{
    const bool open = proc.gateOpen.load() > 0.5f;
    const float thr = getP(pGateThr);
    auto bar = a.removeFromTop(30.0f);
    drawBar(g, bar.reduced(0.0f, 6.0f), std::pow(juce::jlimit(0.0f, 1.0f, uiIn), 0.5f), kViolet);
    // threshold marker
    const float tx = bar.getX() + bar.getWidth() * std::pow(juce::Decibels::decibelsToGain(thr), 0.5f);
    g.setColour(kPink);
    g.fillRect(tx - 1.0f, bar.getY() + 2.0f, 2.0f, bar.getHeight() - 4.0f);

    g.setColour(open ? kPink : kDim);
    g.setFont(monoFont(40.0f, true));
    const bool active = thr > -79.5f;
    g.drawText(!active ? "OFF" : (open ? "OPEN" : "CLOSED"), a.toNearestInt(), juce::Justification::centred, false);
}

juce::Rectangle<float> ScreenView::eqPlot() const
{
    return getLocalBounds().toFloat().reduced(16.0f, 30.0f).reduced(0.0f, 8.0f);
}

float ScreenView::eqX(float f) const
{
    const auto r = eqPlot();
    return r.getX() + r.getWidth() * std::log(f / 20.0f) / std::log(1000.0f);
}

float ScreenView::eqY(float db) const
{
    const auto r = eqPlot();
    return r.getCentreY() - db / 15.0f * r.getHeight() * 0.5f;
}

float ScreenView::eqFreqFromX(float x) const
{
    const auto r = eqPlot();
    return 20.0f * std::pow(1000.0f, (x - r.getX()) / r.getWidth());
}

float ScreenView::eqDbFromY(float y) const
{
    const auto r = eqPlot();
    return (r.getCentreY() - y) / (r.getHeight() * 0.5f) * 15.0f;
}

EqSet ScreenView::currentEq() const
{
    return computeEq(proc.getSampleRateForUi(), getP(pLowCut), getP(pBody), getP(pPres), getP(pAir),
                     getP(pMudF), getP(pPresF));
}

float ScreenView::eqResponseDb(float f, const EqSet& e) const
{
    const double sr = proc.getSampleRateForUi();
    double m = 1.0;
    if (e.hpOn)   m *= dsp_util::magnitude(e.hp, f, sr);
    if (e.mudOn)  m *= dsp_util::magnitude(e.mud, f, sr);
    if (e.presOn) m *= dsp_util::magnitude(e.pres, f, sr);
    if (e.airOn)  m *= dsp_util::magnitude(e.air, f, sr);
    return (float) (20.0 * std::log10(std::max(m, 1.0e-6)));
}

juce::Point<float> ScreenView::eqDotPos(int d) const
{
    switch (d)
    {
        case 0: return { eqX(getP(pLowCut)), eqY(0.0f) };
        case 1: return { eqX(getP(pMudF)), eqY(getP(pBody)) };
        case 2: return { eqX(getP(pPresF)), eqY(getP(pPres)) };
        default: return { eqX(10000.0f), eqY(getP(pAir)) };
    }
}

void ScreenView::paintEq(juce::Graphics& g, juce::Rectangle<float>)
{
    const auto r = eqPlot();
    drawGrid(g, r, 10, 6);
    g.setColour(kViolet.withAlpha(0.35f));
    g.drawHorizontalLine((int) eqY(0.0f), r.getX(), r.getRight());

    g.setFont(monoFont(10.0f));
    g.setColour(kDim);
    const float marks[] = { 100.0f, 1000.0f, 10000.0f };
    const char* names[] = { "100", "1k", "10k" };
    for (int i = 0; i < 3; ++i)
        g.drawText(names[i], (int) eqX(marks[i]) - 14, (int) r.getBottom() - 14, 28, 12,
                   juce::Justification::centred, false);

    // live spectrum of the incoming voice (smooth hill behind the curve)
    {
        const auto sp = makeSpectrumPath(proc, r, 0.8f);
        juce::ColourGradient fillG(kPink.withAlpha(0.30f), 0.0f, r.getY(), kViolet.withAlpha(0.04f), 0.0f, r.getBottom(), false);
        g.setGradientFill(fillG);
        g.fillPath(sp);
        g.setColour(kPink.withAlpha(0.55f));
        g.strokePath(sp, juce::PathStrokeType(1.0f));
    }

    const EqSet e = currentEq();
    juce::Path line, fill;
    const int steps = 200;
    for (int i = 0; i <= steps; ++i)
    {
        const float f = 20.0f * std::pow(1000.0f, (float) i / (float) steps);
        const float y = juce::jlimit(r.getY(), r.getBottom(), eqY(eqResponseDb(f, e)));
        const float x = eqX(f);
        if (i == 0) { line.startNewSubPath(x, y); fill.startNewSubPath(x, eqY(0.0f)); fill.lineTo(x, y); }
        else        { line.lineTo(x, y); fill.lineTo(x, y); }
    }
    fill.lineTo(r.getRight(), eqY(0.0f));
    fill.closeSubPath();
    g.setColour(kViolet.withAlpha(0.14f));
    g.fillPath(fill);
    glowLine(g, line, kViolet, 2.0f);

    for (int d = 0; d < 4; ++d)
    {
        const auto p = eqDotPos(d);
        const bool act = (d == dragDot);
        g.setColour(kPink.withAlpha(act ? 0.45f : 0.25f));
        g.fillEllipse(p.x - 12.0f, p.y - 12.0f, 24.0f, 24.0f);
        g.setColour(kPink);
        g.fillEllipse(p.x - 6.0f, p.y - 6.0f, 12.0f, 12.0f);
        g.setColour(kBg);
        g.fillEllipse(p.x - 2.5f, p.y - 2.5f, 5.0f, 5.0f);
    }
}

void ScreenView::mouseDown(const juce::MouseEvent& e)
{
    if (page != PgEq)
        return;

    dragDot = -1;
    float best = 22.0f;
    for (int d = 0; d < 4; ++d)
    {
        const float dist = eqDotPos(d).getDistanceFrom(e.position);
        if (dist < best) { best = dist; dragDot = d; }
    }
    if (dragDot < 0)
        return;

    if (e.getNumberOfClicks() > 1)
    {
        // double click = reset that dot
        if (dragDot == 0) setP(pLowCut, 20.0f);
        if (dragDot == 1) { setP(pBody, 0.0f); setP(pMudF, 250.0f); }
        if (dragDot == 2) { setP(pPres, 0.0f); setP(pPresF, 3500.0f); }
        if (dragDot == 3) setP(pAir, 0.0f);
        dragDot = -1;
        return;
    }

    static const int ids[4][2] = { { pLowCut, -1 }, { pMudF, pBody }, { pPresF, pPres }, { -1, pAir } };
    for (int k = 0; k < 2; ++k)
        if (ids[dragDot][k] >= 0)
            if (auto* prm = proc.apvts.getParameter(paramDefs()[ids[dragDot][k]].id))
                prm->beginChangeGesture();
    repaint();
}

void ScreenView::mouseDrag(const juce::MouseEvent& e)
{
    if (page != PgEq || dragDot < 0)
        return;

    const float f = eqFreqFromX(e.position.x);
    const float db = juce::jlimit(-12.0f, 12.0f, eqDbFromY(e.position.y));
    switch (dragDot)
    {
        case 0: setP(pLowCut, juce::jlimit(20.0f, 400.0f, f)); break;
        case 1: setP(pMudF, juce::jlimit(100.0f, 800.0f, f)); setP(pBody, db); break;
        case 2: setP(pPresF, juce::jlimit(1500.0f, 8000.0f, f)); setP(pPres, db); break;
        default: setP(pAir, db); break;
    }
}

void ScreenView::mouseUp(const juce::MouseEvent&)
{
    if (page != PgEq || dragDot < 0)
        return;

    static const int ids[4][2] = { { pLowCut, -1 }, { pMudF, pBody }, { pPresF, pPres }, { -1, pAir } };
    for (int k = 0; k < 2; ++k)
        if (ids[dragDot][k] >= 0)
            if (auto* prm = proc.apvts.getParameter(paramDefs()[ids[dragDot][k]].id))
                prm->endChangeGesture();
    dragDot = -1;
    repaint();
}

void ScreenView::paintComp(juce::Graphics& g, juce::Rectangle<float> a)
{
    // live picture of the squeeze: a moving voice, grey = before, purple = after the compressor
    {
        auto wave = a.removeFromBottom(122.0f);
        a.removeFromBottom(10.0f);
        g.setColour(juce::Colour(14, 9, 26));
        g.fillRect(wave);
        g.setColour(kViolet.withAlpha(0.25f));
        g.drawRect(wave, 1.0f);
        g.drawHorizontalLine((int) wave.getCentreY(), wave.getX(), wave.getRight());

        // the real voice: grey = what comes in, purple = what leaves the compressor
        const float half = wave.getHeight() * 0.5f - 4.0f;
        const float cy = wave.getCentreY();
        const int n = BaradProcessor::kHist;
        const int pos = proc.histPos.load();
        const float cw = wave.getWidth() / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const size_t idx = (size_t) ((pos + i) % n);
            const float x = wave.getX() + cw * (float) i;
            const float vi = std::pow(juce::jlimit(0.0f, 1.0f, proc.histCompIn[idx].load()), 0.5f) * half;
            const float vo = std::pow(juce::jlimit(0.0f, 1.0f, proc.histCompOut[idx].load()), 0.5f) * half;
            g.setColour(kDim.withAlpha(0.55f));
            g.fillRect(x, cy - vi, juce::jmax(1.0f, cw - 0.6f), vi * 2.0f);
            g.setColour(kViolet.withAlpha(0.95f));
            g.fillRect(x, cy - vo, juce::jmax(1.0f, cw - 0.6f), vo * 2.0f);
        }
    }

    auto side = a.removeFromRight(34.0f);
    a.removeFromRight(10.0f);
    auto plot = a.reduced(4.0f);
    const float sz = std::min(plot.getWidth(), plot.getHeight());
    plot = juce::Rectangle<float>(plot.getX() + (plot.getWidth() - sz) * 0.5f, plot.getY(), sz, sz);
    drawGrid(g, plot, 6, 6);

    const float thr = getP(pCompThr), ratio = std::max(1.0f, getP(pRatio)), mk = getP(pMakeup);
    const float mx = getP(pCompMix);
    auto xy = [&](float inDb, float outDb) {
        return juce::Point<float>(plot.getX() + (inDb + 60.0f) / 60.0f * plot.getWidth(),
                                  plot.getBottom() - juce::jlimit(0.0f, 1.0f, (outDb + 60.0f) / 60.0f) * plot.getHeight());
    };
    g.setColour(kViolet.withAlpha(0.3f));
    g.drawLine(plot.getX(), plot.getBottom(), plot.getRight(), plot.getY(), 1.0f);

    juce::Path p;
    for (int i = 0; i <= 120; ++i)
    {
        const float in = -60.0f + 60.0f * (float) i / 120.0f;
        const float over = in - thr;
        float gr;
        if (2.0f * over < -6.0f) gr = 0.0f;
        else if (2.0f * std::abs(over) <= 6.0f) gr = (1.0f / ratio - 1.0f) * (over + 3.0f) * (over + 3.0f) / 12.0f;
        else gr = (1.0f / ratio - 1.0f) * over;
        const float full = in + gr + mk;
        const float out = in + (full - in) * mx;
        const auto pt = xy(in, out);
        if (i == 0) p.startNewSubPath(pt); else p.lineTo(pt);
    }
    glowLine(g, p, kViolet, 2.2f);

    // gain reduction bar
    g.setColour(kDim);
    g.setFont(monoFont(10.0f, true));
    g.drawText("GR", side.removeFromTop(14.0f).toNearestInt(), juce::Justification::centred, false);
    g.setColour(juce::Colour(30, 20, 54));
    g.fillRoundedRectangle(side, 3.0f);
    const float h = juce::jlimit(0.0f, 1.0f, -uiComp / 24.0f) * side.getHeight();
    g.setColour(kPink);
    g.fillRoundedRectangle(side.withHeight(h), 3.0f);
}

void ScreenView::paintSat(juce::Graphics& g, juce::Rectangle<float> a)
{
    const float amt = getP(pSat);
    const float k = 0.6f + 1.2f * amt;
    const float bias = 0.05f * amt;
    const float tb = std::tanh(bias);
    const float norm = 1.0f / (std::tanh(k + bias) - tb);
    auto shape = [&](float v) { return (std::tanh(k * v + bias) - tb) * norm; };

    auto wave = a.removeFromTop(a.getHeight() * 0.5f - 6.0f);
    a.removeFromTop(12.0f);
    g.setColour(juce::Colour(14, 9, 26));
    g.fillRect(wave);
    g.setColour(kViolet.withAlpha(0.25f));
    g.drawRect(wave, 1.0f);
    const float cy = wave.getCentreY(), half = wave.getHeight() * 0.42f;

    juce::Path clean, hot;
    for (int i = 0; i <= 240; ++i)
    {
        const float x = wave.getX() + wave.getWidth() * (float) i / 240.0f;
        const float ph = uiPhase * 0.8f + (float) i * 0.075f;
        const float s = std::sin(ph) * 0.85f;
        const float yc = cy - s * half;
        const float yh = cy - juce::jlimit(-1.0f, 1.0f, shape(s)) * half;
        if (i == 0) { clean.startNewSubPath(x, yc); hot.startNewSubPath(x, yh); }
        else { clean.lineTo(x, yc); hot.lineTo(x, yh); }
    }
    g.setColour(kDim.withAlpha(0.6f));
    g.strokePath(clean, juce::PathStrokeType(1.2f));
    glowLine(g, hot, kViolet, 2.0f);

    // which harmonics the curve adds: 1 = the note itself, then 2, 3, 4 ...
    g.setColour(kDim);
    g.setFont(monoFont(10.0f, true));
    g.drawText("HARMONICS", a.removeFromTop(14.0f).toNearestInt(), juce::Justification::centredLeft, false);
    float mag[12] = {};
    float top = 0.0001f;
    for (int h = 1; h <= 12; ++h)
    {
        float re = 0.0f, im = 0.0f;
        for (int n = 0; n < 128; ++n)
        {
            const float ph = 6.2831853f * (float) n / 128.0f;
            const float v = shape(0.85f * std::sin(ph));
            re += v * std::cos(h * ph);
            im += v * std::sin(h * ph);
        }
        mag[h - 1] = std::sqrt(re * re + im * im) / 64.0f;
        if (h > 1) top = std::max(top, mag[h - 1]);
    }
    const float bw = a.getWidth() / 12.0f;
    for (int h = 0; h < 12; ++h)
    {
        const float v = h == 0 ? 1.0f : juce::jlimit(0.0f, 1.0f, mag[h] / std::max(0.05f, top) * std::min(1.0f, mag[h] * 6.0f));
        auto bar = juce::Rectangle<float>(a.getX() + (float) h * bw + 5.0f, a.getBottom() - 20.0f - v * (a.getHeight() - 40.0f),
                                          bw - 10.0f, v * (a.getHeight() - 40.0f));
        g.setColour(h == 0 ? kDim : (h % 2 == 1 ? kPink : kViolet));
        g.fillRect(bar);
        g.setColour(kDim);
        g.setFont(monoFont(9.0f));
        g.drawText(juce::String(h + 1), juce::Rectangle<float>(a.getX() + (float) h * bw, a.getBottom() - 16.0f, bw, 14.0f).toNearestInt(),
                   juce::Justification::centred, false);
    }
}

void ScreenView::paintDess(juce::Graphics& g, juce::Rectangle<float> a)
{
    const float freq = getP(pDessFreq);
    auto plot = a.removeFromTop(a.getHeight() - 90.0f);
    drawGrid(g, plot, 10, 4);

    auto fx = [&](float f) { return plot.getX() + plot.getWidth() * std::log(f / 20.0f) / std::log(1000.0f); };

    // live spectrum of the voice
    {
        const auto sp = makeSpectrumPath(proc, plot, 0.85f);
        g.setGradientFill(juce::ColourGradient(kViolet.withAlpha(0.32f), 0.0f, plot.getY(), kViolet.withAlpha(0.04f), 0.0f, plot.getBottom(), false));
        g.fillPath(sp);
        g.setColour(kViolet.withAlpha(0.7f));
        g.strokePath(sp, juce::PathStrokeType(1.0f));
    }

    // the band the de-esser works on
    const float x0 = fx(freq);
    g.setColour(kPink.withAlpha(0.16f));
    g.fillRect(x0, plot.getY(), plot.getRight() - x0, plot.getHeight());
    g.setColour(kPink);
    g.drawVerticalLine((int) x0, plot.getY(), plot.getBottom());
    g.setFont(monoFont(11.0f, true));
    g.drawText(formatParam(pDessFreq, freq) + "  and up", juce::Rectangle<int>((int) x0 + 6, (int) plot.getY() + 4, 140, 16),
               juce::Justification::centredLeft, false);

    g.setColour(kDim);
    g.drawText("REDUCTION", a.removeFromTop(22.0f).toNearestInt(), juce::Justification::centredLeft, false);
    drawBar(g, a.removeFromTop(16.0f), -uiDess / 12.0f, kPink);
    g.setColour(kLight);
    g.setFont(monoFont(26.0f, true));
    g.drawText(juce::String(uiDess, 1) + " dB", a.toNearestInt(), juce::Justification::centred, false);
}

void ScreenView::paintDrive(juce::Graphics& g, juce::Rectangle<float> a)
{
    const float dst = getP(pDist);
    const float drive = 1.0f + 30.0f * dst * dst;
    const float blend = std::min(1.0f, dst * 5.0f);
    const float comp = 1.0f / (1.0f + dst * 2.0f);
    drawGrid(g, a, 8, 6);
    juce::Path p;
    for (int i = 0; i <= 160; ++i)
    {
        const float x = -1.0f + 2.0f * (float) i / 160.0f;
        const float y = x + (std::tanh(x * drive) * comp - x) * blend;
        const float px = a.getX() + (x + 1.0f) * 0.5f * a.getWidth();
        const float py = a.getCentreY() - juce::jlimit(-1.0f, 1.0f, y) * a.getHeight() * 0.45f;
        if (i == 0) p.startNewSubPath(px, py); else p.lineTo(px, py);
    }
    glowLine(g, p, kViolet, 2.2f);
}

void ScreenView::paintCrush(juce::Graphics& g, juce::Rectangle<float> a)
{
    const float bitsV = 16.0f - 13.0f * getP(pBits);
    const float levels = std::pow(2.0f, bitsV - 1.0f);
    const int hold = 1 + (int) (getP(pRate) * getP(pRate) * 40.0f);
    const float mix = getP(pCrushMix);
    drawGrid(g, a, 8, 6);
    juce::Path p;
    const int n = 200;
    float held = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float s = std::sin(6.2831853f * 2.0f * (float) i / (float) n);
        if (i % hold == 0)
            held = std::round(s * std::min(levels, 64.0f)) / std::min(levels, 64.0f);
        const float y = s * (1.0f - mix) + held * mix;
        const float px = a.getX() + a.getWidth() * (float) i / (float) (n - 1);
        const float py = a.getCentreY() - y * a.getHeight() * 0.42f;
        if (i == 0) p.startNewSubPath(px, py); else p.lineTo(px, py);
    }
    glowLine(g, p, kPink, 2.0f);
}

void ScreenView::paintStereo(juce::Graphics& g, juce::Rectangle<float> a)
{
    const float sz = std::min(a.getWidth(), a.getHeight());
    auto sq = juce::Rectangle<float>(a.getCentreX() - sz * 0.5f, a.getCentreY() - sz * 0.5f, sz, sz);
    g.setColour(kViolet.withAlpha(0.25f));
    g.drawLine(sq.getX(), sq.getBottom(), sq.getRight(), sq.getY());
    g.drawLine(sq.getX(), sq.getY(), sq.getRight(), sq.getBottom());
    g.drawLine(sq.getCentreX(), sq.getY(), sq.getCentreX(), sq.getBottom());
    g.drawEllipse(sq.reduced(sz * 0.05f), 1.0f);
    g.setFont(monoFont(10.0f, true));
    g.setColour(kDim);
    g.drawText("L", (int) sq.getX() + 2, (int) sq.getY() + 2, 20, 12, juce::Justification::centredLeft, false);
    g.drawText("R", (int) sq.getRight() - 22, (int) sq.getY() + 2, 20, 12, juce::Justification::centredRight, false);

    const int n = BaradProcessor::kScope;
    const int pos = proc.scopePos.load();
    for (int i = 0; i < n; ++i)
    {
        const int idx = (pos + i) % n;
        const float l = proc.scopeL[(size_t) idx].load();
        const float r = proc.scopeR[(size_t) idx].load();
        const float mid = (l + r) * 0.5f, side = (l - r) * 0.5f;
        const float px = sq.getCentreX() + juce::jlimit(-1.0f, 1.0f, side * 1.6f) * sq.getWidth() * 0.5f;
        const float py = sq.getCentreY() - juce::jlimit(-1.0f, 1.0f, mid * 1.6f) * sq.getHeight() * 0.5f;
        const float age = (float) i / (float) n;
        g.setColour(kViolet.interpolatedWith(kPink, age).withAlpha(0.15f + 0.6f * age));
        g.fillEllipse(px - 1.5f, py - 1.5f, 3.0f, 3.0f);
    }
}

void ScreenView::paintSfx(juce::Graphics& g, juce::Rectangle<float> a)
{
    struct Lane { const char* name; float v; };
    const float speed = 0.25f + 2.2f * getP(pSpeed);
    const Lane lanes[6] = {
        { "DRIVE", getP(pDist) }, { "CRUSH", getP(pBits) }, { "FLANGER", getP(pFlgMix) },
        { "UNDERWATER", getP(pUnder) }, { "PAN", getP(pPan) }, { "HELICOPTER", getP(pHeli) }
    };

    const float gap = 6.0f;
    const float lh = (a.getHeight() - gap * 5.0f) / 6.0f;
    const float ph = uiPhase;
    const float twoPi = 6.2831853f;

    for (int i = 0; i < 6; ++i)
    {
        auto lane = juce::Rectangle<float>(a.getX(), a.getY() + (float) i * (lh + gap), a.getWidth(), lh);
        const float v = lanes[i].v;
        const bool on = v > 0.01f;
        const float al = on ? 1.0f : 0.28f;

        g.setColour(juce::Colour(14, 9, 26));
        g.fillPath(chamfer(lane, 6.0f));
        g.setColour((on ? kViolet : kDim).withAlpha(on ? 0.45f : 0.2f));
        g.strokePath(chamfer(lane.reduced(0.5f), 6.0f), juce::PathStrokeType(1.0f));

        auto lab = lane.reduced(10.0f, 0.0f);
        auto nameR = lab.removeFromLeft(96.0f);
        auto pctR = lab.removeFromRight(40.0f);
        g.setFont(monoFont(10.0f, true));
        g.setColour((on ? kLight : kDim).withAlpha(on ? 1.0f : 0.7f));
        g.drawText(lanes[i].name, nameR.toNearestInt(), juce::Justification::centredLeft, false);
        g.setColour(kDim.withAlpha(on ? 1.0f : 0.5f));
        g.drawText(juce::String((int) std::lround(v * 100.0f)) + "%", pctR.toNearestInt(), juce::Justification::centredRight, false);

        auto w = lab.reduced(6.0f, 6.0f);
        const float cy = w.getCentreY(), hh = w.getHeight() * 0.5f;
        const int N = 120;
        auto X = [&](int k) { return w.getX() + w.getWidth() * (float) k / (float) N; };
        const float sinPh = ph * 1.3f;

        juce::Path main, ghost;
        if (i == 0)          // drive: the wave gets squared off
        {
            const float drive = 1.0f + 14.0f * v * v, comp = 1.0f / (1.0f + v * 1.5f), blend = std::min(1.0f, v * 5.0f);
            for (int k = 0; k <= N; ++k)
            {
                const float s = std::sin(twoPi * 2.0f * (float) k / (float) N - sinPh) * 0.9f;
                const float y = s + (std::tanh(s * drive) * comp * 1.1f - s) * blend;
                const float py = cy - juce::jlimit(-1.0f, 1.0f, y) * hh;
                if (k == 0) { main.startNewSubPath(X(k), py); ghost.startNewSubPath(X(k), cy - s * hh); }
                else { main.lineTo(X(k), py); ghost.lineTo(X(k), cy - s * hh); }
            }
        }
        else if (i == 1)     // crush: the wave turns into steps
        {
            const float levels = 2.0f + (1.0f - v) * 12.0f;
            const int hold = 1 + (int) (v * 7.0f);
            float held = 0.0f;
            for (int k = 0; k <= N; ++k)
            {
                const float s = std::sin(twoPi * 2.0f * (float) k / (float) N - sinPh) * 0.9f;
                if (k % hold == 0) held = std::round(s * levels) / levels;
                const float y = on ? held : s;
                const float py = cy - y * hh;
                if (k == 0) { main.startNewSubPath(X(k), py); ghost.startNewSubPath(X(k), cy - s * hh); }
                else { if (on) main.lineTo(X(k), py - 0.0f); else main.lineTo(X(k), py); ghost.lineTo(X(k), cy - s * hh); }
            }
        }
        else if (i == 2)     // flanger: two copies sliding past each other
        {
            const float d = (0.04f + 0.1f * (0.5f + 0.5f * std::sin(ph * 0.7f))) * v;
            for (int k = 0; k <= N; ++k)
            {
                const float u = twoPi * 2.5f * (float) k / (float) N - sinPh;
                const float s = std::sin(u) * 0.8f;
                const float y = 0.5f * (std::sin(u) + std::sin(u - twoPi * d * 2.5f * (float) N / 40.0f)) * 0.9f;
                if (k == 0) { main.startNewSubPath(X(k), cy - y * hh); ghost.startNewSubPath(X(k), cy - s * hh); }
                else { main.lineTo(X(k), cy - y * hh); ghost.lineTo(X(k), cy - s * hh); }
            }
        }
        else if (i == 3)     // underwater: soft slow wave and bubbles
        {
            for (int k = 0; k <= N; ++k)
            {
                const float s = std::sin(twoPi * 1.2f * (float) k / (float) N - sinPh * 0.6f);
                const float s2 = 0.5f * std::sin(twoPi * 3.0f * (float) k / (float) N - sinPh);
                const float y = (s * 0.6f + s2 * (1.0f - 0.85f * v) * 0.4f) * 0.85f;
                if (k == 0) { main.startNewSubPath(X(k), cy - y * hh); ghost.startNewSubPath(X(k), cy - (s + s2) * 0.55f * hh); }
                else { main.lineTo(X(k), cy - y * hh); ghost.lineTo(X(k), cy - (s + s2) * 0.55f * hh); }
            }
            if (on)
            {
                const int nb = 2 + (int) (v * 4.0f);
                for (int b = 0; b < nb; ++b)
                {
                    const float t = std::fmod(ph * 0.25f * (0.6f + 0.15f * (float) b) + 0.37f * (float) b, 1.0f);
                    const float bx = w.getX() + w.getWidth() * std::fmod(0.13f + 0.21f * (float) b + 0.05f * std::sin(ph + (float) b), 1.0f);
                    const float by = w.getBottom() - t * w.getHeight();
                    g.setColour(kPink.withAlpha(0.7f * (1.0f - t)));
                    g.drawEllipse(bx - 2.5f, by - 2.5f, 5.0f, 5.0f, 1.0f);
                }
            }
        }
        else if (i == 4)     // pan: a dot swinging left and right
        {
            const float tx0 = w.getX() + 6.0f, tx1 = w.getRight() - 6.0f;
            g.setColour(kDim.withAlpha(0.35f * al + 0.1f));
            g.drawLine(tx0, cy, tx1, cy, 1.0f);
            g.setFont(monoFont(9.0f, true));
            g.drawText("L", (int) tx0 - 2, (int) cy - 16, 12, 12, juce::Justification::centredLeft, false);
            g.drawText("R", (int) tx1 - 10, (int) cy - 16, 12, 12, juce::Justification::centredRight, false);
            const float pos = on ? std::sin(ph * speed * 0.9f) * v : 0.0f;
            const float px = 0.5f * (tx0 + tx1) + pos * 0.5f * (tx1 - tx0);
            for (int t = 5; t >= 0; --t)
            {
                const float pp = on ? std::sin((ph - (float) t * 0.07f) * speed * 0.9f) * v : 0.0f;
                const float qx = 0.5f * (tx0 + tx1) + pp * 0.5f * (tx1 - tx0);
                g.setColour(kPink.withAlpha((on ? 0.5f : 0.15f) * (1.0f - (float) t / 6.0f)));
                g.fillEllipse(qx - 4.0f, cy - 4.0f, 8.0f, 8.0f);
            }
            g.setColour((on ? kPink : kDim).withAlpha(on ? 1.0f : 0.4f));
            g.fillEllipse(px - 4.5f, cy - 4.5f, 9.0f, 9.0f);
        }
        else                 // helicopter: the voice is chopped into pulses
        {
            const float rate = 1.5f + 6.0f * getP(pSpeed);
            for (int k = 0; k <= N; ++k)
            {
                const float s = std::sin(twoPi * 4.0f * (float) k / (float) N - sinPh * 2.0f) * 0.85f;
                const float chop = 0.5f + 0.5f * std::sin(twoPi * rate * (float) k / (float) N - ph * speed * 2.5f);
                const float gate = 1.0f - v * (1.0f - std::pow(chop, 0.6f));
                const float y = s * (on ? gate : 1.0f);
                if (k == 0) { main.startNewSubPath(X(k), cy - y * hh); ghost.startNewSubPath(X(k), cy - s * hh); }
                else { main.lineTo(X(k), cy - y * hh); ghost.lineTo(X(k), cy - s * hh); }
            }
        }

        if (i != 4)
        {
            if (on)
            {
                g.setColour(kDim.withAlpha(0.35f));
                g.strokePath(ghost, juce::PathStrokeType(1.0f));
                glowLine(g, main, i % 2 ? kPink : kViolet, 1.6f);
            }
            else
            {
                g.setColour(kDim.withAlpha(0.3f));
                g.strokePath(main, juce::PathStrokeType(1.0f));
            }
        }
    }
}

void ScreenView::paintChop(juce::Graphics& g, juce::Rectangle<float> a)
{
    const float amt = getP(pHeli), speed = getP(pSpeed);
    const float rate = 6.0f * std::pow(8.0f, speed);
    drawGrid(g, a, 8, 4);
    juce::Path p;
    const int n = 400;
    for (int i = 0; i < n; ++i)
    {
        const float t = (float) i / (float) (n - 1);
        const float ph = t * rate * 0.5f;
        const float shape = 0.5f + 0.5f * std::tanh(3.0f * std::sin(6.2831853f * ph));
        const float gain = 1.0f - amt * 0.96f * (1.0f - shape);
        const float s = std::sin(6.2831853f * t * 24.0f) * gain;
        const float x = a.getX() + a.getWidth() * t;
        const float y = a.getCentreY() - s * a.getHeight() * 0.42f;
        if (i == 0) p.startNewSubPath(x, y); else p.lineTo(x, y);
    }
    glowLine(g, p, kPink, 2.0f);
}

void ScreenView::paintUnder(juce::Graphics& g, juce::Rectangle<float> a)
{
    const float u = getP(pUnder);
    const float cutoff = 20000.0f * std::pow(0.02f, u);
    drawGrid(g, a, 10, 6);
    juce::Path p;
    for (int i = 0; i <= 200; ++i)
    {
        const float t = (float) i / 200.0f;
        const float f = 20.0f * std::pow(1000.0f, t);
        const float r = f / cutoff;
        const float db = -10.0f * std::log10(1.0f + r * r * r * r) + 4.0f * u / (1.0f + 8.0f * (r - 1.0f) * (r - 1.0f));
        const float x = a.getX() + a.getWidth() * t;
        const float y = juce::jlimit(a.getY(), a.getBottom(), a.getY() + a.getHeight() * 0.25f - db / 40.0f * a.getHeight() * 0.7f);
        if (i == 0) p.startNewSubPath(x, y); else p.lineTo(x, y);
    }
    glowLine(g, p, kViolet, 2.2f);
}

void ScreenView::paintDelay(juce::Graphics& g, juce::Rectangle<float> a)
{
    // two speakers (left, right). Every time you sing a new word they light up when its echoes come back.
    const float t = getP(pDlyTime) / 1000.0f, fb = getP(pDlyFb);
    const bool ping = getP(pPing) > 0.5f;
    g.saveState();
    g.reduceClipRegion(a.toNearestInt());
    const float cy = a.getCentreY();
    const juce::Point<float> sp[2] = { { a.getX() + a.getWidth() * 0.2f, cy }, { a.getRight() - a.getWidth() * 0.2f, cy } };
    const float base = std::min(a.getWidth() * 0.16f, a.getHeight() * 0.3f);

    g.setColour(kViolet.withAlpha(ping ? 0.35f : 0.12f));
    g.drawLine(sp[0].x, cy, sp[1].x, cy, 1.0f);
    for (int s = 0; s < 2; ++s)
    {
        g.setColour(kViolet.withAlpha(0.35f));
        g.drawEllipse(sp[s].x - base * 0.5f, cy - base * 0.5f, base, base, 1.5f);
        g.setColour(kViolet.withAlpha(0.10f));
        g.fillEllipse(sp[s].x - base * 0.5f, cy - base * 0.5f, base, base);
    }

    for (const auto& h : hits)
    {
        const float age = uiTime - h.born;
        for (int k = 1; k <= 14; ++k)
        {
            const float lvl = h.strength * std::pow(fb, (float) k);
            if (lvl < 0.015f)
                break;
            const float da = age - (float) k * t;
            if (da < 0.0f || da > 0.8f)
                continue;
            const float life = 1.0f - da / 0.8f;
            for (int s = 0; s < 2; ++s)
            {
                if (ping && ((k % 2 == 1) != (s == 0)))
                    continue;
                const float r = base * 0.5f + da * base * 1.4f;
                const auto c = kViolet.interpolatedWith(kPink, juce::jmin(1.0f, (float) k / 8.0f));
                g.setColour(c.withAlpha(0.35f * lvl * life));
                g.fillEllipse(sp[s].x - r, cy - r, r * 2.0f, r * 2.0f);
                g.setColour(c.withAlpha(juce::jmin(1.0f, lvl * 1.4f) * life));
                g.drawEllipse(sp[s].x - r, cy - r, r * 2.0f, r * 2.0f, 1.0f + 2.0f * lvl);
            }
        }
    }
    g.restoreState();
}

void ScreenView::paintVerb(juce::Graphics& g, juce::Rectangle<float> a)
{
    // deep space: every word sends soft rings out into a field of stars, they fade as the reverb dies away
    const float decay = getP(pVerbDecay), size = getP(pVerbSize), space = getP(pVerbBloom);
    g.saveState();
    g.reduceClipRegion(a.toNearestInt());
    const float tail = 0.4f + decay * 0.45f;

    // stars
    for (int i = 0; i < 90; ++i)
    {
        const float r1 = std::fmod((float) i * 0.6180339f, 1.0f);
        const float r2 = std::fmod((float) i * 0.7548776f + 0.3f, 1.0f);
        const float r3 = std::fmod((float) i * 0.5698403f + 0.7f, 1.0f);
        const float x = a.getX() + r1 * a.getWidth();
        float y = a.getY() + r2 * a.getHeight() - std::fmod(uiTime * (2.0f + 10.0f * space) * (0.3f + r3), a.getHeight());
        if (y < a.getY()) y += a.getHeight();
        const float tw = 0.5f + 0.5f * std::sin(uiTime * (0.6f + r3 * 1.8f) + r1 * 20.0f);
        const float br = 0.30f + 0.40f * tw;                 // always the same look, only a quiet twinkle
        const float s = 0.8f + 1.6f * r3 * (0.5f + 0.5f * br);
        g.setColour(juce::Colour(200, 190, 255).withAlpha(br));
        g.fillEllipse(x - s, y - s, s * 2.0f, s * 2.0f);
        if (br > 0.55f)
        {
            g.setColour(kViolet.withAlpha(0.25f * br));
            g.fillEllipse(x - s * 3.0f, y - s * 3.0f, s * 6.0f, s * 6.0f);
        }
    }

    // rings
    const float cx = a.getCentreX(), cy = a.getCentreY();
    const float maxR = std::max(a.getWidth(), a.getHeight()) * 0.6f;
    for (const auto& h : hits)
    {
        const float age = uiTime - h.born;
        const float alpha = h.strength * std::exp(-age / tail);
        if (alpha < 0.01f)
            continue;
        const float r = 12.0f + age * maxR * 0.22f * (0.5f + size);
        if (r > maxR * 1.5f)
            continue;
        for (int k = 0; k < 2; ++k)
        {
            const float rr = r * (k == 0 ? 1.0f : 0.8f);
            g.setColour(kViolet.interpolatedWith(juce::Colour(90, 120, 255), juce::jmin(1.0f, age / 4.0f)).withAlpha(alpha * (k == 0 ? 0.9f : 0.4f)));
            g.drawEllipse(cx - rr, cy - rr, rr * 2.0f, rr * 2.0f, k == 0 ? 2.0f : 1.2f);
        }
    }
    g.setColour(kViolet.withAlpha(0.4f));
    g.fillEllipse(cx - 4.0f, cy - 4.0f, 8.0f, 8.0f);
    g.restoreState();
}

void ScreenView::paintGhost(juce::Graphics& g, juce::Rectangle<float> a)
{
    // reverse reverb: rings do not spread out, they are sucked IN and land on the centre (the word)
    const float amt = getP(pGhost);
    const float cx = a.getCentreX(), cy = a.getCentreY();
    const float maxR = std::min(a.getWidth(), a.getHeight()) * 0.46f;
    const float lit = 0.25f + 0.75f * amt;
    float flash = 0.0f;
    for (int i = 0; i < 6; ++i)
    {
        float ph = std::fmod(uiPhase * 0.09f + (float) i / 6.0f, 1.0f);   // 0 = far away, 1 = arrived
        const float rad = 8.0f + (1.0f - ph) * maxR * (0.35f + 0.65f * amt);
        const float alpha = ph * ph * 0.75f * lit;
        g.setColour(kViolet.interpolatedWith(kPink, ph).withAlpha(juce::jmax(0.02f, alpha)));
        g.drawEllipse(cx - rad, cy - rad, rad * 2.0f, rad * 2.0f, 1.0f + 2.0f * ph);
        if (ph > 0.93f) flash = std::max(flash, (ph - 0.93f) / 0.07f);
    }
    g.setColour(kPink.withAlpha(0.35f + 0.65f * flash * lit));
    const float r0 = 4.0f + 4.0f * flash * amt;
    g.fillEllipse(cx - r0, cy - r0, r0 * 2.0f, r0 * 2.0f);

}

void ScreenView::paintLimit(juce::Graphics& g, juce::Rectangle<float> a)
{
    g.setColour(kDim);
    g.setFont(monoFont(11.0f, true));
    g.drawText("OUTPUT", a.removeFromTop(16.0f).toNearestInt(), juce::Justification::centredLeft, false);
    drawBar(g, a.removeFromTop(20.0f), std::pow(uiOut[0], 0.5f), kViolet);
    a.removeFromTop(8.0f);
    drawBar(g, a.removeFromTop(20.0f), std::pow(uiOut[1], 0.5f), kViolet);
    a.removeFromTop(16.0f);
    g.drawText("GAIN REDUCTION", a.removeFromTop(16.0f).toNearestInt(), juce::Justification::centredLeft, false);
    drawBar(g, a.removeFromTop(20.0f), -uiLim / 12.0f, kPink);
    g.setColour(kLight);
    g.setFont(monoFont(40.0f, true));
    g.drawText(juce::String(uiLim, 1) + " dB", a.toNearestInt(), juce::Justification::centred, false);
}

// =============================================================================
// Power lamp on a tab
// =============================================================================
PowerLed::PowerLed(BaradProcessor& p, int paramIndex, juce::Component* tabToRepaint)
    : proc(p), index(paramIndex), tab(tabToRepaint)
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    refresh();
}

void PowerLed::refresh()
{
    auto* r = proc.apvts.getRawParameterValue(paramDefs()[index].id);
    const bool now = r == nullptr || r->load() > 0.5f;
    if (now != on || tab == nullptr || (bool) tab->getProperties().getWithDefault("off", false) == now)
    {
        on = now;
        if (tab != nullptr)
        {
            tab->getProperties().set("off", !on);
            tab->repaint();
        }
        repaint();
    }
}

void PowerLed::mouseDown(const juce::MouseEvent&)
{
    if (auto* prm = proc.apvts.getParameter(paramDefs()[index].id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost(on ? 0.0f : 1.0f);
        prm->endChangeGesture();
    }
    refresh();
}

void PowerLed::paint(juce::Graphics& g)
{
    // a small jewel lamp: dark metal ring, glass dome, tiny shine. Lit = cold white-lilac with a violet halo.
    const auto bd = getLocalBounds().toFloat();
    const float d = 8.0f;
    const juce::Point<float> c(bd.getCentreX(), bd.getY() + 8.0f);
    if (on)
    {
        g.setColour(kViolet.withAlpha(0.14f));
        g.fillEllipse(c.x - d - 3.0f, c.y - d - 3.0f, (d + 3.0f) * 2.0f, (d + 3.0f) * 2.0f);
        g.setColour(kViolet.withAlpha(0.28f));
        g.fillEllipse(c.x - d * 0.5f - 3.0f, c.y - d * 0.5f - 3.0f, d + 6.0f, d + 6.0f);
    }
    const float ring = d * 0.5f + 1.6f;
    g.setGradientFill(juce::ColourGradient(juce::Colour(168, 156, 198), c.x, c.y - ring, juce::Colour(30, 25, 44), c.x, c.y + ring, false));
    g.fillEllipse(c.x - ring, c.y - ring, ring * 2.0f, ring * 2.0f);
    g.setColour(juce::Colour(8, 6, 16));
    g.fillEllipse(c.x - d * 0.5f - 0.6f, c.y - d * 0.5f - 0.6f, d + 1.2f, d + 1.2f);
    const juce::Colour inner = on ? juce::Colour(252, 246, 255) : juce::Colour(62, 54, 84);
    const juce::Colour mid = on ? juce::Colour(186, 140, 255) : juce::Colour(30, 25, 46);
    const juce::Colour edge = on ? juce::Colour(96, 48, 200) : juce::Colour(11, 9, 19);
    juce::ColourGradient dome(inner, c.x - 1.2f, c.y - 1.4f, edge, c.x + d * 0.5f, c.y + d * 0.5f, true);
    dome.addColour(0.45, mid);
    g.setGradientFill(dome);
    g.fillEllipse(c.x - d * 0.5f, c.y - d * 0.5f, d, d);
    g.setColour(juce::Colours::white.withAlpha(on ? 0.9f : 0.28f));
    g.fillEllipse(c.x - 2.4f, c.y - 3.0f, 2.6f, 1.6f);
}

// =============================================================================
// Editor
// =============================================================================
BaradEditor::BaradEditor(BaradProcessor& p)
    : AudioProcessorEditor(&p), baradProc(p), screen(p)
{
    setLookAndFeel(&lnf);

    for (int i = 0; i < NumPages; ++i)
    {
        auto b = std::make_unique<juce::TextButton>(kTabNames[i]);
        b->setClickingTogglesState(true);
        b->setRadioGroupId(1);
        b->setToggleState(i == PgHome, juce::dontSendNotification);
        b->onClick = [this, i] { setPage(i); };
        addAndMakeVisible(*b);
        tabs.push_back(std::move(b));
    }

    {
        static const int onParam[NumPages] = { -1, pOnTune, pOnGate, pOnEq, pOnComp, pOnSat, pOnDess, pOnDouble,
                                               pOnChorus, pOnDelay, pOnVerb, pOnGhost, pOnLimit, pOnSfx, -1 };
        for (int i = 0; i < NumPages; ++i)
        {
            if (onParam[i] < 0)
            {
                leds.push_back(nullptr);
                continue;
            }
            tabs[(size_t) i]->getProperties().set("led", true);
            auto led = std::make_unique<PowerLed>(p, onParam[i], tabs[(size_t) i].get());
            addAndMakeVisible(*led);
            leds.push_back(std::move(led));
        }
    }

    knobs.resize((size_t) NumParams);
    for (int i = 0; i < NumParams; ++i)
    {
        if (paramDefs()[i].isBool || isInternal(i))
            continue;
        knobs[(size_t) i] = std::make_unique<KnobControl>(p, i);
        addChildComponent(*knobs[(size_t) i]);
    }

    pingBtn = std::make_unique<juce::ToggleButton>("PING-PONG");
    pingAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.apvts, paramDefs()[pPing].id, *pingBtn);
    addChildComponent(*pingBtn);

    listenBtn = std::make_unique<juce::ToggleButton>("LISTEN");
    listenAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.apvts, paramDefs()[pDessListen].id, *listenBtn);
    addChildComponent(*listenBtn);

    {
        static const char* keyNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        for (int i = 0; i < 12; ++i)
        {
            auto b = std::make_unique<juce::TextButton>(keyNames[i]);
            b->setClickingTogglesState(false);
            b->onClick = [this, i] { setParamValue(pTuneKey, (float) i); };
            addChildComponent(*b);
            keyBtns.push_back(std::move(b));
        }
        static const char* scaleNames[7] = { "CHROMATIC", "MAJOR", "MINOR", "HARM. MINOR", "MAJ. PENTA", "MIN. PENTA", "DORIAN" };
        for (int i = 0; i < 7; ++i)
        {
            auto b = std::make_unique<juce::TextButton>(scaleNames[i]);
            b->setClickingTogglesState(false);
            b->onClick = [this, i] { setParamValue(pTuneScale, (float) i); };
            addChildComponent(*b);
            scaleBtns.push_back(std::move(b));
        }
    }

    const auto& presets = presetList();
    for (int i = 0; i < (int) presets.size(); ++i)
    {
        auto b = std::make_unique<juce::TextButton>(presets[(size_t) i].name);
        b->onClick = [this, i] { applyPreset(i); };
        addChildComponent(*b);
        presetButtons.push_back(std::move(b));
    }

    for (auto& sp : sparks)
        sp = { 10.0f + hdrRng.nextFloat() * 920.0f, hdrRng.nextFloat() * 64.0f,
               0.15f + hdrRng.nextFloat() * 0.4f, 1.0f + hdrRng.nextFloat() * 2.2f, hdrRng.nextFloat() * 6.28f };

    addAndMakeVisible(screen);
    setPage(PgHome);
    setSize(940, 660);
    startTimerHz(30);
}

BaradEditor::~BaradEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void BaradEditor::setParamValue(int index, float value)
{
    if (auto* prm = baradProc.apvts.getParameter(paramDefs()[index].id))
        prm->setValueNotifyingHost(prm->convertTo0to1(value));
}

void BaradEditor::applyPreset(int index)
{
    const auto& presets = presetList();
    if (index < 0 || index >= (int) presets.size())
        return;

    for (int i = 0; i < NumParams; ++i)
        if (auto* prm = baradProc.apvts.getParameter(paramDefs()[i].id))
            prm->setValueNotifyingHost(prm->convertTo0to1(paramDefs()[i].def));

    for (const auto& v : presets[(size_t) index].values)
        if (auto* prm = baradProc.apvts.getParameter(v.id))
            prm->setValueNotifyingHost(prm->convertTo0to1(v.value));

    presetName = presets[(size_t) index].name;
    repaint();
}

void BaradEditor::setPage(int newPage)
{
    page = newPage;
    screen.setPage(page);
    layoutPage();
    repaint();
}

void BaradEditor::layoutPage()
{
    if (knobs.size() != (size_t) NumParams)
        return;
    for (auto& k : knobs) if (k) { k->setVisible(false); k->setCompact(false); }
    for (auto& b : presetButtons) b->setVisible(false);
    if (listenBtn) listenBtn->setVisible(false);
    if (pingBtn) pingBtn->setVisible(false);
    for (auto& b : keyBtns) b->setVisible(false);
    for (auto& b : scaleBtns) b->setVisible(false);

    const juce::Rectangle<int> panel(552, 108, 372, 392);
    const int top = panel.getY() + 66;      // under the module name and its one-line help

    // small knobs in the strip below the two big panels
    {
        const auto& sec = secondaryKnobs(page);
        const int n2 = (int) sec.size();
        const int startX = 10 + (920 - n2 * 230) / 2;
        for (int i = 0; i < n2; ++i)
        {
            auto* k = knobs[(size_t) sec[(size_t) i]].get();
            k->setCompact(true);
            k->setBounds(startX + i * 230 + 16, 512, 200, 60);
            k->setVisible(true);
        }
    }

    if (page == PgTune)
    {
        const auto& tk = pageKnobs(PgTune);
        for (int i = 0; i < 2; ++i)
        {
            auto* k = knobs[(size_t) tk[(size_t) i]].get();
            k->setBounds(panel.getX() + i * 186 + 6, top, 174, 118);
            k->setVisible(true);
        }
        for (int i = 0; i < 12; ++i)
        {
            keyBtns[(size_t) i]->setBounds(panel.getX() + 12 + (i % 6) * 58, top + 136 + (i / 6) * 30, 54, 26);
            keyBtns[(size_t) i]->setVisible(true);
        }
        for (int i = 0; i < 7; ++i)
        {
            scaleBtns[(size_t) i]->setBounds(panel.getX() + 12 + (i % 4) * 87, top + 216 + (i / 4) * 30, 83, 26);
            scaleBtns[(size_t) i]->setVisible(true);
        }
        return;
    }

    if (page == PgPresets)
    {
        const int cols = 3;
        const int w = panel.getWidth() / cols, h = 36;
        for (int i = 0; i < (int) presetButtons.size(); ++i)
        {
            presetButtons[(size_t) i]->setBounds(panel.getX() + (i % cols) * w + 4,
                                                 top + (i / cols) * h, w - 8, h - 6);
            presetButtons[(size_t) i]->setVisible(true);
        }
        return;
    }

    const auto& ids = pageKnobs(page);
    const int n = (int) ids.size();
    const int cols = n >= 7 ? 4 : (n == 4 ? 2 : (n >= 3 ? 3 : juce::jmax(1, n))), cw = panel.getWidth() / cols;
    const int rows = (n + cols - 1) / cols;
    const int ch = rows == 1 ? (n == 1 ? 270 : 220) : 150;
    for (int i = 0; i < n; ++i)
    {
        auto* k = knobs[(size_t) ids[(size_t) i]].get();
        k->setBounds(panel.getX() + (i % cols) * cw + 6, top + (i / cols) * ch, cw - 12, ch - 8);
        k->setVisible(true);
    }

    if (page == PgDelay && pingBtn)
    {
        pingBtn->setBounds(panel.getX() + 60, top + ch + 10, panel.getWidth() - 120, 36);
        pingBtn->setVisible(true);
    }

    if (page == PgDess && listenBtn)
    {
        listenBtn->setBounds(panel.getX() + 60, top + ch + 10, panel.getWidth() - 120, 36);
        listenBtn->setVisible(true);
    }
}

void BaradEditor::timerCallback()
{
    if (page == PgTune && keyBtns.size() == 12 && scaleBtns.size() == 7)
    {
        auto readP = [this](int idx)
        {
            auto* r = baradProc.apvts.getRawParameterValue(paramDefs()[idx].id);
            return r != nullptr ? (int) std::lround(r->load()) : 0;
        };
        const int key = readP(pTuneKey), scale = readP(pTuneScale);
        for (int i = 0; i < 12; ++i)
            keyBtns[(size_t) i]->setToggleState(i == key, juce::dontSendNotification);
        for (int i = 0; i < 7; ++i)
            scaleBtns[(size_t) i]->setToggleState(i == scale, juce::dontSendNotification);
    }

    for (auto& led : leds)
        if (led != nullptr)
            led->refresh();

    for (int c = 0; c < 2; ++c)
    {
        const float v = baradProc.outPeak[c].load();
        meterSm[c] = v > meterSm[c] ? v : meterSm[c] * 0.88f + v * 0.12f;
    }
    hdrPhase += 0.07f;
    for (auto& sp : sparks)
    {
        sp.y -= sp.v;
        sp.x += std::sin(hdrPhase + sp.ph) * 0.2f;
        if (sp.y < -4.0f)
        {
            sp.y = 64.0f;
            sp.x = 10.0f + hdrRng.nextFloat() * ((float) getWidth() - 20.0f);
        }
    }
    updateFx();
    repaint(0, 0, getWidth(), 64);
    repaint(trough().expanded(12.0f).toNearestInt());
}

void BaradEditor::buildCache()
{
    const float sc = 2.0f;
    cache = juce::Image(juce::Image::ARGB, (int) (getWidth() * sc), (int) (getHeight() * sc), true);
    juce::Graphics g(cache);
    g.addTransform(juce::AffineTransform::scale(sc));

    // deep space: a dark nebula picture, then a few quiet stars
    {
        juce::ColourGradient bg(juce::Colour(18, 22, 64), 470.0f, 230.0f, juce::Colour(3, 4, 12), 0.0f, 0.0f, true);
        bg.addColour(0.55, juce::Colour(8, 10, 28));
        g.setGradientFill(bg);
        g.fillAll();

        const auto neb = juce::ImageFileFormat::loadFrom(BaradAssets::kNebulaJpg, (size_t) BaradAssets::kNebulaJpgSize);
        if (neb.isValid())
        {
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            g.drawImage(neb, 0.0f, 0.0f, (float) getWidth(), (float) getHeight(),
                        0, 0, neb.getWidth(), neb.getHeight());
        }

        juce::Random rng(20241210);
        for (int i = 0; i < 190; ++i)
        {
            const float x = rng.nextFloat() * (float) getWidth();
            const float y = rng.nextFloat() * (float) getHeight();
            const float br = std::pow(0.15f + 0.75f * rng.nextFloat(), 1.6f);
            const float pick = rng.nextFloat();
            const float r = pick < 0.5f ? 0.5f : (pick < 0.75f ? 0.6f : (pick < 0.93f ? 0.8f : 1.0f));
            const juce::Colour c(200 + (juce::uint8) (55.0f * rng.nextFloat()), 190 + (juce::uint8) (40.0f * rng.nextFloat()), (juce::uint8) 255);
            g.setColour(c.withAlpha(br));
            g.fillEllipse(x - r, y - r, r * 2.0f, r * 2.0f);
            if (r >= 1.0f && br > 0.4f)
            {
                g.setColour(c.withAlpha(0.35f * br));
                g.drawLine(x - 4.0f, y, x + 4.0f, y, 0.7f);
                g.drawLine(x, y - 4.0f, x, y + 4.0f, 0.7f);
            }
        }
    }

    // right panel
    drawGlassPanel(g, juce::Rectangle<float>(552.0f, 108.0f, 372.0f, 392.0f));

    // strip for the small knobs
    {
        const juce::Rectangle<float> strip(10.0f, 508.0f, 920.0f, 68.0f);
        const auto sp = chamfer(strip, 9.0f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(30, 22, 52), 0.0f, strip.getY(),
                                               juce::Colour(9, 6, 18), 0.0f, strip.getBottom(), false));
        g.fillPath(sp);
        g.setColour(juce::Colours::white.withAlpha(0.12f));
        g.strokePath(sp, juce::PathStrokeType(1.0f));
        g.setColour(kViolet.withAlpha(0.35f));
        g.strokePath(chamfer(strip.reduced(2.0f), 8.0f), juce::PathStrokeType(1.0f));
    }

    // syrup bar frame
    drawGlassPanel(g, trough());

    // tab strip
    {
        const juce::Rectangle<float> ts(10.0f, 60.0f, (float) getWidth() - 20.0f, 46.0f);
        const auto tp = chamfer(ts, 8.0f);
        g.setColour(juce::Colour(14, 9, 28));
        g.fillPath(tp);
        g.setColour(kViolet.withAlpha(0.4f));
        g.strokePath(tp, juce::PathStrokeType(1.0f));
    }

    // the BARAD-DUR title (a finished picture, so it looks the same on every computer)
    {
        const auto title = juce::ImageFileFormat::loadFrom(BaradAssets::kTitlePng, (size_t) BaradAssets::kTitlePngSize);
        if (title.isValid())
        {
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            const float w = (float) title.getWidth() / 3.0f, h = (float) title.getHeight() / 3.0f;
            g.drawImage(title, 22.0f - 37.0f / 3.0f, 9.0f - 36.0f / 3.0f, w, h,
                        0, 0, title.getWidth(), title.getHeight());
        }
    }
}

void BaradEditor::updateFx()
{
    float sum = 0.0f;
    for (int i = 0; i < NumParams; ++i)
    {
        if (paramDefs()[i].isBool || isInternal(i))
            continue;
        auto* raw = baradProc.apvts.getRawParameterValue(paramDefs()[i].id);
        if (raw == nullptr)
            continue;
        const float span = juce::jmax(0.0001f, paramDefs()[i].mx - paramDefs()[i].mn);
        const float n = (raw->load() - paramDefs()[i].mn) / span;
        if (lastInit)
            sum += std::abs(n - lastNorm[(size_t) i]);
        lastNorm[(size_t) i] = n;
    }
    lastInit = true;

    act = juce::jmax(act * 0.94f, juce::jmin(1.0f, sum * 22.0f));
    const float target = juce::jlimit(0.0f, 1.0f, act * 1.4f);
    tilt += (target - tilt) * 0.2f;
    const float s = juce::jlimit(0.0f, 1.0f, (tilt - 0.25f) / 0.5f);

    if (s > 0.05f)
    {
        fill += s * 0.006f;
        cupLevel -= s * 0.010f;
    }
    else
        cupLevel += 0.004f;
    fill = juce::jlimit(0.0f, 1.0f, fill - 0.0012f);
    cupLevel = juce::jlimit(0.25f, 1.0f, cupLevel);

    const float lvTarget = std::sqrt(juce::jlimit(0.0f, 1.0f, juce::jmax(meterSm[0], meterSm[1])));
    outLv += (lvTarget - outLv) * 0.2f;
    rippleAmp = s > 0.05f ? 4.0f * s : rippleAmp * 0.92f;
    fxPhase += 0.07f;

    const auto inner = trough().reduced(6.0f);
    const float impactX = inner.getRight() - 120.0f - 24.0f;

    if (s > 0.3f)
        for (int k = 0; k < 2; ++k)
            drops.push_back({ impactX, poolY(impactX, inner, 0.0f), (fxRng.nextFloat() - 0.5f) * 3.6f,
                              -(1.6f + fxRng.nextFloat() * 1.8f), 1.0f, 1.2f + fxRng.nextFloat() * 1.6f, false });

    const float bubbleRate = 0.08f + outLv * 0.4f + s * 0.5f;
    if (drops.size() < 80 && fxRng.nextFloat() < bubbleRate)
    {
        const float bx = inner.getX() + 10.0f + fxRng.nextFloat() * (inner.getWidth() - 20.0f);
        const float py = poolY(bx, inner, 0.0f);
        const float by = py + 4.0f + fxRng.nextFloat() * juce::jmax(1.0f, inner.getBottom() - py - 6.0f);
        drops.push_back({ bx, by, 0.0f, -(0.3f + fxRng.nextFloat() * 0.6f), 1.0f, 1.2f + fxRng.nextFloat() * 1.8f, true });
    }

    for (auto& d : drops)
    {
        if (d.bubble)
        {
            d.y += d.vy;
            d.x += std::sin(fxPhase * 2.0f + d.size * 5.0f) * 0.25f;
            if (d.y <= poolY(d.x, inner, 0.0f))
                d.life = 0.0f;
        }
        else
        {
            d.x += d.vx;
            d.y += d.vy;
            d.vy += 0.22f;
            d.life -= 0.012f;
            if (d.vy > 0.0f && d.y >= poolY(d.x, inner, 0.0f))
                d.life = 0.0f;
        }
    }
    drops.erase(std::remove_if(drops.begin(), drops.end(), [](const Drop& d) { return d.life <= 0.0f; }), drops.end());
}

float BaradEditor::poolY(float x, juce::Rectangle<float> inner, float phaseShift) const
{
    const float base = inner.getBottom() - inner.getHeight() * (0.06f + 0.30f * fill + 0.10f * outLv);
    const float a1 = 1.5f + 4.5f * outLv + 2.0f * tilt;
    const float a2 = 1.0f + 2.5f * outLv;
    const float impactX = inner.getRight() - 120.0f - 24.0f;
    const float dx = std::abs(x - impactX);
    const float ph = fxPhase + phaseShift;
    return base + a1 * std::sin(x * 0.024f + ph * 1.4f) + a2 * std::sin(x * 0.041f - ph)
         + rippleAmp * std::sin(dx * 0.12f - fxPhase * 5.0f) * std::exp(-dx * 0.02f);
}

void BaradEditor::paintBar(juce::Graphics& g)
{
    const auto inner = trough().reduced(6.0f);
    const float s = juce::jlimit(0.0f, 1.0f, (tilt - 0.25f) / 0.5f);

    g.saveState();
    juce::Path clip;
    clip.addRoundedRectangle(inner, 8.0f);
    g.reduceClipRegion(clip);

    // two layers of syrup: a dark one behind, a bright one in front
    for (int layer = 0; layer < 2; ++layer)
    {
        const float shift = layer == 0 ? 2.2f : 0.0f;
        juce::Path wave, line;
        wave.startNewSubPath(inner.getX(), inner.getBottom());
        bool first = true;
        float topY = inner.getBottom();
        for (float x = inner.getX(); x <= inner.getRight() + 0.5f; x += 5.0f)
        {
            const float y = poolY(x, inner, shift) - (layer == 0 ? 3.0f : 0.0f);
            topY = juce::jmin(topY, y);
            wave.lineTo(x, y);
            if (first) { line.startNewSubPath(x, y); first = false; }
            else line.lineTo(x, y);
        }
        wave.lineTo(inner.getRight(), inner.getBottom());
        wave.closeSubPath();

        if (layer == 0)
            g.setGradientFill(juce::ColourGradient(juce::Colour(110, 30, 190).withAlpha(0.75f), 0.0f, topY,
                                                   juce::Colour(30, 6, 70), 0.0f, inner.getBottom(), false));
        else
            g.setGradientFill(juce::ColourGradient(juce::Colour(196, 96, 255).withAlpha(0.92f), 0.0f, topY,
                                                   juce::Colour(70, 14, 140), 0.0f, inner.getBottom(), false));
        g.fillPath(wave);
        if (layer == 1)
        {
            glowLine(g, line, juce::Colour(226, 190, 255), 1.2f);
            juce::Path under;
            bool f2 = true;
            for (float x = inner.getX(); x <= inner.getRight() + 0.5f; x += 5.0f)
            {
                const float y = poolY(x, inner, 0.0f) + 3.5f;
                if (f2) { under.startNewSubPath(x, y); f2 = false; } else under.lineTo(x, y);
            }
            g.setColour(juce::Colours::white.withAlpha(0.10f));
            g.strokePath(under, juce::PathStrokeType(1.0f));
        }
    }

    // soft light shafts drifting through the liquid
    for (int i = 0; i < 4; ++i)
    {
        const float sx = inner.getX() + std::fmod(fxPhase * (6.0f + 2.5f * (float) i) + (float) i * 270.0f, inner.getWidth() + 160.0f) - 80.0f;
        juce::Path shaft;
        shaft.startNewSubPath(sx, inner.getY());
        shaft.lineTo(sx + 30.0f, inner.getY());
        shaft.lineTo(sx - 14.0f, inner.getBottom());
        shaft.lineTo(sx - 44.0f, inner.getBottom());
        shaft.closeSubPath();
        g.setColour(juce::Colour(220, 190, 255).withAlpha(0.035f));
        g.fillPath(shaft);
    }

    // depth: the glass trough is darker at the top and at the very bottom
    g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(0.5f), 0.0f, inner.getY(),
                                           juce::Colours::transparentBlack, 0.0f, inner.getY() + 16.0f, false));
    g.fillRect(inner.withHeight(16.0f));
    g.setGradientFill(juce::ColourGradient(juce::Colours::transparentBlack, 0.0f, inner.getBottom() - 12.0f,
                                           juce::Colours::black.withAlpha(0.45f), 0.0f, inner.getBottom(), false));
    g.fillRect(inner.withTop(inner.getBottom() - 12.0f));

    // a light streak that slides across the glass
    {
        const float sx = inner.getX() + std::fmod(fxPhase * 14.0f, inner.getWidth() + 200.0f) - 100.0f;
        g.setGradientFill(juce::ColourGradient(juce::Colours::transparentWhite, sx - 60.0f, 0.0f,
                                               juce::Colours::white.withAlpha(0.10f), sx, 0.0f, false));
        g.fillRect(sx - 60.0f, inner.getY(), 60.0f, inner.getHeight());
        g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.10f), sx, 0.0f,
                                               juce::Colours::transparentWhite, sx + 30.0f, 0.0f, false));
        g.fillRect(sx, inner.getY(), 30.0f, inner.getHeight());
    }

    for (const auto& d : drops)
    {
        if (d.bubble)
        {
            g.setColour(juce::Colours::white.withAlpha(0.30f));
            g.drawEllipse(d.x - d.size, d.y - d.size, d.size * 2.0f, d.size * 2.0f, 1.0f);
        }
        else
        {
            g.setColour(kPink.withAlpha(0.30f * d.life));
            g.fillEllipse(d.x - d.size * 1.8f, d.y - d.size * 1.8f, d.size * 3.6f, d.size * 3.6f);
            g.setColour(juce::Colour(226, 140, 255).withAlpha(juce::jmin(1.0f, d.life * 1.5f)));
            g.fillEllipse(d.x - d.size, d.y - d.size, d.size * 2.0f, d.size * 2.0f);
        }
    }
    g.restoreState();

    // the cup: a heavy crystal tumbler that tilts and pours while you turn knobs
    const juce::Point<float> lip(inner.getRight() - 120.0f, inner.getY() + 13.0f);
    const float w = 30.0f, h = 38.0f;
    const auto rot = juce::AffineTransform::rotation(-tilt * 0.95f, lip.x, lip.y);
    auto at = [&](float dx, float dy) { return juce::Point<float>(lip.x + dx, lip.y + dy).transformedBy(rot); };

    auto makeBody = [&](float dx, float dy, float inset)
    {
        juce::Path p;
        const float t = inset;
        p.startNewSubPath(lip.x + dx + t, lip.y + dy);
        p.lineTo(lip.x + dx + w - t, lip.y + dy);
        p.lineTo(lip.x + dx + w * 0.88f - t, lip.y + dy + h - 5.0f);
        p.quadraticTo(lip.x + dx + w * 0.86f - t, lip.y + dy + h - t, lip.x + dx + w * 0.78f - t, lip.y + dy + h - t);
        p.lineTo(lip.x + dx + w * 0.22f + t, lip.y + dy + h - t);
        p.quadraticTo(lip.x + dx + w * 0.14f + t, lip.y + dy + h - t, lip.x + dx + w * 0.12f + t, lip.y + dy + h - 5.0f);
        p.closeSubPath();
        p.applyTransform(rot);
        return p;
    };

    const auto centre = at(w * 0.5f, h * 0.55f);
    g.setGradientFill(juce::ColourGradient(kViolet.withAlpha(0.22f + 0.22f * s), centre.x, centre.y,
                                           juce::Colours::transparentBlack, centre.x + 46.0f, centre.y, true));
    g.fillEllipse(centre.x - 46.0f, centre.y - 46.0f, 92.0f, 92.0f);

    // glass shadow on the liquid behind it
    g.setColour(juce::Colours::black.withAlpha(0.28f));
    g.fillPath(makeBody(5.0f, 3.0f, 0.0f));

    const auto outer = makeBody(0.0f, 0.0f, 0.0f);
    const auto innerBody = makeBody(0.0f, 0.0f, 1.8f);

    // the glass itself: nearly clear with a cold tint
    {
        const auto p0 = at(0.0f, 0.0f), p1 = at(w, h);
        g.setGradientFill(juce::ColourGradient(juce::Colour(235, 228, 255).withAlpha(0.22f), p0.x, p0.y,
                                               juce::Colour(150, 130, 220).withAlpha(0.10f), p1.x, p1.y, false));
        g.fillPath(outer);
    }
    // the drink inside
    {
        g.saveState();
        g.reduceClipRegion(innerBody);
        const float surf = lip.y + (h * 0.20f + h * 0.46f * (1.0f - cupLevel)) * (1.0f - tilt);
        juce::Path liq;
        liq.startNewSubPath(lip.x - 60.0f, lip.y + 200.0f);
        liq.lineTo(lip.x - 60.0f, surf);
        juce::Path meniscus;
        bool fm = true;
        for (float x = lip.x - 60.0f; x <= lip.x + 100.0f; x += 3.0f)
        {
            const float y = surf + std::sin(x * 0.3f + fxPhase * 3.0f) * (0.7f + 1.4f * tilt);
            liq.lineTo(x, y);
            if (fm) { meniscus.startNewSubPath(x, y); fm = false; } else meniscus.lineTo(x, y);
        }
        liq.lineTo(lip.x + 100.0f, lip.y + 200.0f);
        liq.closeSubPath();
        g.setGradientFill(juce::ColourGradient(juce::Colour(196, 120, 255), 0.0f, surf,
                                               juce::Colour(62, 14, 130), 0.0f, surf + 34.0f, false));
        g.fillPath(liq);
        g.setColour(juce::Colour(244, 222, 255).withAlpha(0.85f));
        g.strokePath(meniscus, juce::PathStrokeType(1.3f));
        g.restoreState();
    }
    // thick glass base
    {
        juce::Path base;
        base.startNewSubPath(at(w * 0.14f, h - 8.5f));
        base.lineTo(at(w * 0.86f, h - 8.5f));
        base.lineTo(at(w * 0.80f, h - 1.0f));
        base.lineTo(at(w * 0.20f, h - 1.0f));
        base.closeSubPath();
        g.setColour(juce::Colours::white.withAlpha(0.20f));
        g.fillPath(base);
        const auto b0 = at(w * 0.14f, h - 8.5f), b1 = at(w * 0.86f, h - 8.5f);
        g.setColour(juce::Colours::white.withAlpha(0.45f));
        g.drawLine(b0.x, b0.y, b1.x, b1.y, 1.0f);
    }
    // outline and reflections
    g.setColour(juce::Colours::white.withAlpha(0.62f));
    g.strokePath(outer, juce::PathStrokeType(1.2f));
    {
        const auto r0 = at(0.0f, 0.0f), r1 = at(w, 0.0f);
        g.setColour(juce::Colours::white);
        g.drawLine(r0.x, r0.y, r1.x, r1.y, 2.0f);
        const auto g0 = at(w * 0.20f, 5.0f), g1 = at(w * 0.27f, h - 12.0f);
        g.setColour(juce::Colours::white.withAlpha(0.50f));
        g.drawLine(g0.x, g0.y, g1.x, g1.y, 2.2f);
        const auto h0 = at(w * 0.80f, 7.0f), h1 = at(w * 0.77f, h - 14.0f);
        g.setColour(juce::Colours::white.withAlpha(0.20f));
        g.drawLine(h0.x, h0.y, h1.x, h1.y, 1.0f);
        const auto sp = at(w * 0.08f, 1.0f);
        g.setColour(juce::Colours::white.withAlpha(0.9f));
        g.fillEllipse(sp.x - 1.4f, sp.y - 1.4f, 2.8f, 2.8f);
    }

    if (s > 0.02f)
    {
        const float endY = poolY(lip.x - 24.0f, inner, 0.0f);
        juce::Path stream, centreLine, hl;
        std::vector<juce::Point<float>> L, R;
        const int n = 20;
        for (int i = 0; i <= n; ++i)
        {
            const float t = (float) i / (float) n;
            const float y = lip.y + t * juce::jmax(4.0f, endY - lip.y);
            const float x = lip.x - 3.0f - 20.0f * t * (2.0f - t);
            const float wd = (1.1f + 2.4f * s) * (1.0f - 0.35f * t) + 0.6f * std::sin(fxPhase * 9.0f - t * 14.0f);
            L.push_back({ x - wd, y });
            R.push_back({ x + wd, y });
            if (i == 0) centreLine.startNewSubPath(x, y); else centreLine.lineTo(x, y);
            const juce::Point<float> q(x - wd + 1.2f, y);
            if (i == 0) hl.startNewSubPath(q); else hl.lineTo(q);
        }
        stream.startNewSubPath(L.front());
        for (size_t i = 1; i < L.size(); ++i) stream.lineTo(L[i]);
        for (size_t i = R.size(); i-- > 0;) stream.lineTo(R[i]);
        stream.closeSubPath();

        g.setColour(kViolet.withAlpha(0.18f * s));
        g.strokePath(centreLine, juce::PathStrokeType(9.0f * s + 3.0f));
        g.setGradientFill(juce::ColourGradient(juce::Colour(226, 170, 255).withAlpha(0.95f * s), lip.x, lip.y,
                                               juce::Colour(140, 60, 235).withAlpha(0.95f * s), lip.x, endY, false));
        g.fillPath(stream);
        g.setColour(juce::Colours::white.withAlpha(0.6f * s));
        g.strokePath(hl, juce::PathStrokeType(1.0f));
    }
}

void BaradEditor::paint(juce::Graphics& g)
{
    if (cache.isNull() || cache.getWidth() != getWidth() * 2)
        buildCache();
    g.drawImage(cache, getLocalBounds().toFloat());

    g.setFont(monoFont(13.0f, true));
    g.setColour(kLight);
    g.drawText("PRESET:  " + presetName, 270, 16, 300, 30, juce::Justification::centred, false);

    // out meters
    for (int c = 0; c < 2; ++c)
    {
        auto r = juce::Rectangle<float>(640.0f, 18.0f + (float) c * 14.0f, 190.0f, 8.0f);
        drawBar(g, r, std::pow(juce::jlimit(0.0f, 1.0f, meterSm[c]), 0.5f), kViolet.interpolatedWith(kPink, meterSm[c]));
    }
    g.setFont(monoFont(10.0f, true));
    g.setColour(kDim);
    g.drawText("OUT", 598, 14, 34, 24, juce::Justification::centredRight, false);

    paintBar(g);

    // rising syrup bubbles in the header
    for (const auto& sp : sparks)
    {
        const float a = 0.12f + 0.30f * (0.5f + 0.5f * std::sin(hdrPhase * 2.0f + sp.ph));
        const float fade = juce::jlimit(0.0f, 1.0f, sp.y / 14.0f);
        g.setColour(kPink.withAlpha(a * fade));
        g.fillEllipse(sp.x - sp.s, sp.y - sp.s, sp.s * 2.0f, sp.s * 2.0f);
        g.setColour(juce::Colours::white.withAlpha(0.35f * a * fade));
        g.drawEllipse(sp.x - sp.s - 1.5f, sp.y - sp.s - 1.5f, sp.s * 2.0f + 3.0f, sp.s * 2.0f + 3.0f, 0.8f);
    }

    static const char* hints[NumPages] = {
        "One-knob controls: TONE and AIR. IN, PUNCH, MIX and OUT are below.",
        "AMOUNT: how close to the note. SPEED: right = hard robot, left = natural. KEY/SCALE: your song.",
        "Turn up until the noise between words disappears.",
        "Drag the dots or turn the knobs. The pink hill is your voice live: cut what booms.",
        "COMPRESS squeezes harder and makes the voice denser and louder. MAKEUP adds even more.",
        "Abbey Road style: sandy air on top, weight in the body, a closer and thicker voice. Smooth even at 100%.",
        "FREQUENCY = where it works (pink area). LISTEN plays only that band.",
        "Turn up for a second voice behind yours. TIMING and DETUNE are below.",
        "MIX = amount, DEPTH = how deep, RATE (below) = speed of the shimmer.",
        "Echoes. FEEDBACK = how many repeats. PING-PONG bounces them left and right. TIME and TONE are below.",
        "Deep space reverb. SPACE turns a normal room into a huge, shimmering cloud.",
        "REVERSE REVERB: a glow swells up BEFORE each word and lands on it. While it is on, the plugin reports a small delay to your DAW.",
        "Turn down to catch loud peaks. It only squeezes, it never adds loudness.",
        "One knob per effect. SPEED sets how fast Pan and Helicopter move.",
        "Pick a starting sound, then adjust to taste."
    };
    g.setFont(monoFont(11.5f));
    g.setColour(kDim);
    static const char* modNames[NumPages] = {
        "home", "tune", "gate", "eq", "comp", "saturate", "de-ess", "double", "chorus", "delay", "verb", "ghost", "limit", "sfx", "presets"
    };
    g.setFont(monoFont(19.0f, true));
    g.setColour(kLight);
    g.drawText(modNames[page], 572, 108 + 14, 340, 24, juce::Justification::centredLeft, false);
    g.setFont(monoFont(10.0f));
    g.setColour(kDim);
    g.drawFittedText(hints[page], 572, 108 + 38, 330, 26, juce::Justification::topLeft, 2);

    if (page == PgTune)
    {
        g.setFont(monoFont(10.0f, true));
        g.setColour(kDim);
        g.drawText("KEY", 568, 108 + 66 + 118, 340, 16, juce::Justification::centred, false);
        g.drawText("SCALE", 568, 108 + 66 + 198, 340, 16, juce::Justification::centred, false);
    }
}

void BaradEditor::resized()
{
    cache = juce::Image();
    if (tabs.size() != (size_t) NumPages || knobs.size() != (size_t) NumParams)
        return;
    const int tabW = (getWidth() - 24) / NumPages;
    for (int i = 0; i < NumPages; ++i)
    {
        tabs[(size_t) i]->setBounds(12 + i * tabW, 62, tabW, 42);
        if (i < (int) leds.size() && leds[(size_t) i] != nullptr)
            leds[(size_t) i]->setBounds(12 + i * tabW + (tabW - 28) / 2, 64, 28, 18);
    }
    screen.setBounds(16, 108, 520, 392);
    layoutPage();
}

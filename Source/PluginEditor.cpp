#include "PluginEditor.h"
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
        "GATE", "EQ", "COMP", "DE-ESS", "DOUBLE", "CHORUS", "DELAY", "VERB", "GHOST", "LIMIT", "SFX", "PRESETS"
    };

    const std::vector<int>& pageKnobs(int page)
    {
        static const std::vector<std::vector<int>> t = {
            { pGateThr },
            { pLowCut, pBody, pPres, pAir, pMudF, pPresF },
            { pCompress },
            { pDessAmt },
            { pDblAmt },
            { pChMix, pChRate },
            { pDlyMix },
            { pVerbMix },
            { pGhost },
            { pLimGain },
            { pDist, pBits, pFlgMix, pUnder, pPan, pSpeed, pHeli, pStut },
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

    void drawScreenFrame(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title)
    {
        g.setColour(juce::Colour(5, 3, 12));
        g.fillRoundedRectangle(r, 10.0f);
        g.setColour(kViolet.withAlpha(0.5f));
        g.drawRoundedRectangle(r.reduced(0.5f), 10.0f, 1.2f);
        g.setColour(kDim);
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        g.drawText(title, r.reduced(14.0f, 8.0f).removeFromTop(16.0f).toNearestInt(),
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
        const auto col = kViolet.interpolatedWith(kPink, t);
        if (lit)
        {
            g.setColour(col.withAlpha(0.28f));
            g.fillEllipse(px - 4.5f, py - 4.5f, 9.0f, 9.0f);
            g.setColour(col.brighter(0.3f));
            g.fillEllipse(px - 2.0f, py - 2.0f, 4.0f, 4.0f);
        }
        else
        {
            g.setColour(juce::Colour(52, 38, 84));
            g.fillEllipse(px - 1.5f, py - 1.5f, 3.0f, 3.0f);
        }
    }

    // metal disc
    const float dr = r - 12.0f;
    juce::ColourGradient grad(juce::Colour(60, 46, 96), c.x - dr * 0.4f, c.y - dr * 0.6f,
                              juce::Colour(14, 9, 28), c.x + dr * 0.5f, c.y + dr * 0.7f, false);
    g.setGradientFill(grad);
    g.fillEllipse(c.x - dr, c.y - dr, dr * 2.0f, dr * 2.0f);
    g.setColour(hot ? kViolet : kViolet.withAlpha(0.45f));
    g.drawEllipse(c.x - dr, c.y - dr, dr * 2.0f, dr * 2.0f, 1.4f);

    // pointer
    const float a = startAngle + sliderPos * (endAngle - startAngle);
    juce::Path p;
    p.addRoundedRectangle(-1.6f, -dr + 3.0f, 3.2f, dr * 0.45f, 1.4f);
    p.applyTransform(juce::AffineTransform::rotation(a).translated(c.x, c.y));
    g.setColour(kPink.withAlpha(0.35f));
    g.strokePath(p, juce::PathStrokeType(4.0f));
    g.setColour(kPink.brighter(0.5f));
    g.fillPath(p);
}

void NeonLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool hl, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced(2.0f);
    const bool on = b.getToggleState();
    g.setColour(on ? kViolet.withAlpha(0.28f) : juce::Colour(24, 16, 44));
    g.fillRoundedRectangle(r, r.getHeight() * 0.5f);
    g.setColour(on ? kPink : (hl ? kViolet : kViolet.withAlpha(0.45f)));
    g.drawRoundedRectangle(r, r.getHeight() * 0.5f, on ? 1.8f : 1.2f);
    if (on)
    {
        g.setColour(kPink.withAlpha(0.18f));
        g.drawRoundedRectangle(r.expanded(2.0f), r.getHeight() * 0.5f + 2.0f, 3.0f);
    }
    g.setColour(on ? kLight : kDim);
    g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    g.drawText(b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, false);
}

void NeonLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                           bool hl, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced(1.0f);
    const bool on = b.getToggleState();
    if (b.getRadioGroupId() != 0)
    {
        // tab: flat, with a neon underline when selected
        g.setColour(on ? kPanel2 : (hl ? kPanel : juce::Colours::transparentBlack));
        g.fillRoundedRectangle(r, 5.0f);
        if (on)
        {
            g.setColour(kPink.withAlpha(0.25f));
            g.fillRect(r.getX() + 4.0f, r.getBottom() - 4.0f, r.getWidth() - 8.0f, 4.0f);
            g.setColour(kPink);
            g.fillRect(r.getX() + 6.0f, r.getBottom() - 3.0f, r.getWidth() - 12.0f, 2.0f);
        }
    }
    else
    {
        g.setColour(down ? kViolet.withAlpha(0.35f) : (hl ? kPanel2.brighter(0.15f) : kPanel2));
        g.fillRoundedRectangle(r, 6.0f);
        g.setColour(on ? kPink : kViolet.withAlpha(hl ? 0.9f : 0.45f));
        g.drawRoundedRectangle(r, 6.0f, on ? 1.8f : 1.2f);
    }
}

void NeonLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool on = b.getToggleState();
    const bool tab = b.getRadioGroupId() != 0;
    g.setFont(juce::Font(juce::FontOptions(tab ? 11.0f : 12.5f, juce::Font::bold)));
    g.setColour(on ? kLight : kDim);
    g.drawText(b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, false);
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
    r.removeFromTop(18);
    r.removeFromBottom(18);
    slider.setBounds(r);
}

void KnobControl::paint(juce::Graphics& g)
{
    auto r = getLocalBounds();
    g.setFont(juce::Font(juce::FontOptions(getWidth() < 100 ? 10.0f : 11.5f, juce::Font::bold)));
    g.setColour(kLight);
    g.drawText(paramDefs()[index].name, r.removeFromTop(18), juce::Justification::centred, false);
    g.setFont(juce::Font(juce::FontOptions(11.5f)));
    g.setColour(kViolet.brighter(0.4f));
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
    uiComp = uiComp * 0.8f + proc.compGR.load() * 0.2f;
    uiDess = uiDess * 0.8f + proc.dessGR.load() * 0.2f;
    uiLim  = uiLim * 0.8f + proc.limGR.load() * 0.2f;
    repaint();
}

void ScreenView::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    static const char* titles[NumPages] = {
        "NOISE GATE", "EQUALIZER  -  drag the dots", "COMPRESSOR", "DE-ESSER", "DOUBLER  /  STEREO FIELD",
        "CHORUS  /  STEREO FIELD", "DELAY", "REVERB", "GHOST", "LIMITER", "SOUND FX  /  STEREO FIELD", "PRESETS"
    };
    drawScreenFrame(g, r, titles[page]);
    auto area = r.reduced(16.0f, 30.0f);
    area.removeFromBottom(2.0f);

    switch (page)
    {
        case PgGate:    paintGate(g, area); break;
        case PgEq:      paintEq(g, area); break;
        case PgComp:    paintComp(g, area); break;
        case PgDess:    paintDess(g, area); break;
        case PgDouble:
        case PgChorus:
        case PgSfx:     paintStereo(g, area); break;
        case PgDelay:   paintDelay(g, area); break;
        case PgVerb:    paintVerb(g, area); break;
        case PgGhost:   paintGhost(g, area); break;
        case PgLimit:   paintLimit(g, area); break;
        default:
            g.setColour(kDim);
            g.setFont(juce::Font(juce::FontOptions(14.0f)));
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
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        g.drawText(label, row.removeFromLeft(48.0f).toNearestInt(), juce::Justification::centredLeft, false);
        drawBar(g, row.reduced(0.0f, 4.0f), std::pow(juce::jlimit(0.0f, 1.0f, v), 0.5f), kViolet.interpolatedWith(kPink, v));
        m.removeFromTop(4.0f);
    };
    one("IN", uiIn);
    one("OUT L", uiOut[0]);
    one("OUT R", uiOut[1]);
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
    g.setFont(juce::Font(juce::FontOptions(40.0f, juce::Font::bold)));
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

    g.setFont(juce::Font(juce::FontOptions(10.0f)));
    g.setColour(kDim);
    const float marks[] = { 100.0f, 1000.0f, 10000.0f };
    const char* names[] = { "100", "1k", "10k" };
    for (int i = 0; i < 3; ++i)
        g.drawText(names[i], (int) eqX(marks[i]) - 14, (int) r.getBottom() - 14, 28, 12,
                   juce::Justification::centred, false);

    // live spectrum of the incoming voice (grey-violet, behind the curve)
    {
        const double sr = juce::jmax(8000.0, proc.getSampleRateForUi());
        const int bins = BaradProcessor::kFftSize / 2;
        juce::Path sp;
        const int px = (int) r.getWidth();
        sp.startNewSubPath(r.getX(), r.getBottom());
        for (int i = 0; i <= px; i += 2)
        {
            const float f0 = eqFreqFromX(r.getX() + (float) i);
            const float f1 = eqFreqFromX(r.getX() + (float) i + 2.0f);
            int b0 = juce::jlimit(1, bins - 1, (int) (f0 / (float) (sr * 0.5) * (float) bins));
            int b1 = juce::jlimit(b0, bins - 1, (int) (f1 / (float) (sr * 0.5) * (float) bins));
            float m = -120.0f;
            for (int b = b0; b <= b1; ++b)
                m = std::max(m, proc.spectrum[(size_t) b].load());
            const float level = juce::jlimit(0.0f, 1.0f, (m + 100.0f) / 70.0f);
            sp.lineTo(r.getX() + (float) i, r.getBottom() - level * r.getHeight() * 0.8f);
        }
        sp.lineTo(r.getRight(), r.getBottom());
        sp.closeSubPath();
        g.setColour(kPink.withAlpha(0.16f));
        g.fillPath(sp);
        g.setColour(kPink.withAlpha(0.45f));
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
    g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    g.drawText("GR", side.removeFromTop(14.0f).toNearestInt(), juce::Justification::centred, false);
    g.setColour(juce::Colour(30, 20, 54));
    g.fillRoundedRectangle(side, 3.0f);
    const float h = juce::jlimit(0.0f, 1.0f, -uiComp / 24.0f) * side.getHeight();
    g.setColour(kPink);
    g.fillRoundedRectangle(side.withHeight(h), 3.0f);
}

void ScreenView::paintDess(juce::Graphics& g, juce::Rectangle<float> a)
{
    g.setColour(kDim);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText("REDUCTION", a.removeFromTop(16.0f).toNearestInt(), juce::Justification::centredLeft, false);
    drawBar(g, a.removeFromTop(22.0f), -uiDess / 12.0f, kPink);
    g.setColour(kLight);
    g.setFont(juce::Font(juce::FontOptions(44.0f, juce::Font::bold)));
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
    g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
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
    const float t = getP(pDlyTime), fb = getP(pDlyFb), mix = getP(pDlyMix);
    drawGrid(g, a, 8, 4);
    const float baseY = a.getBottom() - 10.0f;
    const float maxT = 1000.0f * 6.0f;
    float level = 1.0f;
    for (int i = 0; i < 12; ++i)
    {
        const float time = (float) i * t;
        if (time > maxT) break;
        const float x = a.getX() + 10.0f + (a.getWidth() - 20.0f) * time / maxT;
        const float h = (i == 0 ? 1.0f : level * (0.3f + 0.7f * mix)) * (a.getHeight() - 20.0f);
        g.setColour((i == 0 ? kLight : kViolet.interpolatedWith(kPink, (float) i / 12.0f)).withAlpha(0.25f));
        g.fillRoundedRectangle(x - 6.0f, baseY - h, 12.0f, h, 3.0f);
        g.setColour(i == 0 ? kLight : kViolet.interpolatedWith(kPink, (float) i / 12.0f));
        g.fillRoundedRectangle(x - 3.0f, baseY - h, 6.0f, h, 2.0f);
        level = (i == 0) ? fb : level * fb;
    }
}

void ScreenView::paintVerb(juce::Graphics& g, juce::Rectangle<float> a)
{
    const float decay = getP(pVerbDecay), pre = getP(pVerbPre), metal = getP(pVerbMetal);
    drawGrid(g, a, 8, 4);
    const float maxT = 10.0f;
    juce::Path p;
    const float x0 = a.getX() + a.getWidth() * (pre / 1000.0f) / maxT * 8.0f;
    p.startNewSubPath(a.getX(), a.getBottom());
    p.lineTo(x0, a.getBottom());
    p.lineTo(x0, a.getY() + 6.0f);
    const int n = 120;
    for (int i = 1; i <= n; ++i)
    {
        const float t = decay * 1.4f * (float) i / (float) n;
        const float db = -60.0f * t / decay;
        const float lin = juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 60.0f);
        const float ripple = 1.0f + metal * 0.06f * std::sin(t * 90.0f);
        const float x = x0 + a.getWidth() * t / maxT;
        if (x > a.getRight()) break;
        p.lineTo(x, a.getBottom() - lin * ripple * (a.getHeight() - 12.0f));
    }
    glowLine(g, p, kViolet, 2.2f);
    g.setColour(kDim);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText("PRE " + juce::String((int) pre) + " ms   DECAY " + juce::String(decay, 2) + " s",
               a.toNearestInt().removeFromBottom(14), juce::Justification::centredRight, false);
}

void ScreenView::paintGhost(juce::Graphics& g, juce::Rectangle<float> a)
{
    const float amt = getP(pGhost), len = getP(pGhostLen);
    const float swell = proc.ghostSwell.load();
    const float cx = a.getCentreX(), cy = a.getCentreY();
    for (int i = 0; i < 7; ++i)
    {
        const float t = (float) i / 6.0f;
        const float rad = 20.0f + t * std::min(a.getWidth(), a.getHeight()) * 0.46f * (0.4f + 0.6f * amt + 0.0f * len);
        const float alpha = (0.55f - 0.07f * (float) i) * (0.25f + 0.75f * swell) * (0.3f + 0.7f * amt);
        g.setColour(kViolet.interpolatedWith(kPink, t).withAlpha(juce::jmax(0.03f, alpha)));
        g.drawEllipse(cx - rad, cy - rad, rad * 2.0f, rad * 2.0f, 2.0f);
    }
    g.setColour(kPink.withAlpha(0.3f + 0.7f * swell));
    g.fillEllipse(cx - 5.0f, cy - 5.0f, 10.0f, 10.0f);
}

void ScreenView::paintLimit(juce::Graphics& g, juce::Rectangle<float> a)
{
    g.setColour(kDim);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText("OUTPUT", a.removeFromTop(16.0f).toNearestInt(), juce::Justification::centredLeft, false);
    drawBar(g, a.removeFromTop(20.0f), std::pow(uiOut[0], 0.5f), kViolet);
    a.removeFromTop(8.0f);
    drawBar(g, a.removeFromTop(20.0f), std::pow(uiOut[1], 0.5f), kViolet);
    a.removeFromTop(16.0f);
    g.drawText("GAIN REDUCTION", a.removeFromTop(16.0f).toNearestInt(), juce::Justification::centredLeft, false);
    drawBar(g, a.removeFromTop(20.0f), -uiLim / 12.0f, kPink);
    g.setColour(kLight);
    g.setFont(juce::Font(juce::FontOptions(40.0f, juce::Font::bold)));
    g.drawText(juce::String(uiLim, 1) + " dB", a.toNearestInt(), juce::Justification::centred, false);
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
        b->setToggleState(i == PgEq, juce::dontSendNotification);
        b->onClick = [this, i] { setPage(i); };
        addAndMakeVisible(*b);
        tabs.push_back(std::move(b));
    }

    knobs.resize((size_t) NumParams);
    for (int i = 0; i < NumParams; ++i)
    {
        if (paramDefs()[i].isBool || isInternal(i))
            continue;
        knobs[(size_t) i] = std::make_unique<KnobControl>(p, i);
        addChildComponent(*knobs[(size_t) i]);
    }

    const auto& presets = presetList();
    for (int i = 0; i < (int) presets.size(); ++i)
    {
        auto b = std::make_unique<juce::TextButton>(presets[(size_t) i].name);
        b->onClick = [this, i] { applyPreset(i); };
        addChildComponent(*b);
        presetButtons.push_back(std::move(b));
    }

    addAndMakeVisible(screen);
    setPage(PgEq);
    setSize(940, 576);
    startTimerHz(30);
}

BaradEditor::~BaradEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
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
    for (auto& k : knobs) if (k) k->setVisible(false);
    for (auto& b : presetButtons) b->setVisible(false);

    const juce::Rectangle<int> panel(552, 108, 372, 452);

    if (page == PgPresets)
    {
        const int cols = 2;
        const int w = panel.getWidth() / cols, h = 56;
        for (int i = 0; i < (int) presetButtons.size(); ++i)
        {
            presetButtons[(size_t) i]->setBounds(panel.getX() + (i % cols) * w + 4,
                                                 panel.getY() + 10 + (i / cols) * h, w - 8, h - 8);
            presetButtons[(size_t) i]->setVisible(true);
        }
        return;
    }

    const auto& ids = pageKnobs(page);
    const int n = (int) ids.size();
    const int cols = n >= 7 ? 4 : (n >= 3 ? 3 : juce::jmax(1, n)), cw = panel.getWidth() / cols;
    const int rows = (n + cols - 1) / cols;
    const int ch = rows == 1 ? (n == 1 ? 270 : 220) : 150;
    const int top = panel.getY() + (rows == 1 ? 20 : 16);
    for (int i = 0; i < n; ++i)
    {
        auto* k = knobs[(size_t) ids[(size_t) i]].get();
        k->setBounds(panel.getX() + (i % cols) * cw + 6, top + (i / cols) * ch, cw - 12, ch - 8);
        k->setVisible(true);
    }

}

void BaradEditor::timerCallback()
{
    for (int c = 0; c < 2; ++c)
    {
        const float v = baradProc.outPeak[c].load();
        meterSm[c] = v > meterSm[c] ? v : meterSm[c] * 0.88f + v * 0.12f;
    }
    repaint(0, 0, getWidth(), 64);
}

void BaradEditor::buildCache()
{
    const float sc = 2.0f;
    cache = juce::Image(juce::Image::ARGB, (int) (getWidth() * sc), (int) (getHeight() * sc), true);
    juce::Graphics g(cache);
    g.addTransform(juce::AffineTransform::scale(sc));

    juce::ColourGradient bg(juce::Colour(18, 10, 36), 0.0f, 0.0f,
                            kBg, (float) getWidth(), (float) getHeight(), false);
    g.setGradientFill(bg);
    g.fillAll();

    // faint grid
    g.setColour(kViolet.withAlpha(0.04f));
    for (int x = 0; x < getWidth(); x += 24) g.drawVerticalLine(x, 0.0f, (float) getHeight());
    for (int y = 0; y < getHeight(); y += 24) g.drawHorizontalLine(y, 0.0f, (float) getWidth());

    // right panel
    auto panel = juce::Rectangle<float>(552.0f, 108.0f, 372.0f, 452.0f);
    g.setColour(kPanel);
    g.fillRoundedRectangle(panel, 12.0f);
    g.setColour(kViolet.withAlpha(0.4f));
    g.drawRoundedRectangle(panel.reduced(0.5f), 12.0f, 1.2f);

    // tab strip
    g.setColour(juce::Colour(14, 9, 28));
    g.fillRoundedRectangle(10.0f, 66.0f, (float) getWidth() - 20.0f, 34.0f, 8.0f);
    g.setColour(kViolet.withAlpha(0.3f));
    g.drawRoundedRectangle(10.5f, 66.5f, (float) getWidth() - 21.0f, 33.0f, 8.0f, 1.0f);
}

void BaradEditor::paint(juce::Graphics& g)
{
    if (cache.isNull() || cache.getWidth() != getWidth() * 2)
        buildCache();
    g.drawImage(cache, getLocalBounds().toFloat());

    // header
    g.setFont(juce::Font(juce::FontOptions(30.0f, juce::Font::bold)));
    glowText(g, "BARAD-DUR", juce::Rectangle<int>(20, 8, 260, 40), kViolet, juce::Justification::centredLeft);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.setColour(kPink);
    g.drawText("P R O C E S S O R", 22, 44, 200, 14, juce::Justification::centredLeft, false);

    g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
    g.setColour(kLight);
    g.drawText("PRESET:  " + presetName, 330, 16, 280, 30, juce::Justification::centred, false);

    // out meters
    for (int c = 0; c < 2; ++c)
    {
        auto r = juce::Rectangle<float>(700.0f, 18.0f + (float) c * 14.0f, 200.0f, 8.0f);
        drawBar(g, r, std::pow(juce::jlimit(0.0f, 1.0f, meterSm[c]), 0.5f), kViolet.interpolatedWith(kPink, meterSm[c]));
    }
    g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    g.setColour(kDim);
    g.drawText("OUT", 660, 14, 34, 24, juce::Justification::centredRight, false);

    static const char* hints[NumPages] = {
        "Turn up until the noise between words disappears.",
        "Drag the dots or turn the knobs. The pink hill is your voice live: cut what booms.",
        "Turn up for a thick, pumped, even voice.",
        "Turn up until harsh S sounds soften.",
        "Turn up for a second voice behind yours.",
        "MIX = amount, RATE = speed of the shimmer.",
        "Turn up for wide, rhythmic echoes.",
        "Turn up for a rich, expensive space around the voice.",
        "Turn up for a glowing tail that blooms after you stop singing.",
        "Turn up for louder and denser. It never clips.",
        "One knob per effect. SPEED sets how fast Pan, Helicopter and Stutter move.",
        "Pick a starting sound, then adjust to taste."
    };
    g.setFont(juce::Font(juce::FontOptions(11.5f)));
    g.setColour(kDim);
    g.drawFittedText(hints[page], 568, 500, 340, 48, juce::Justification::centred, 3);
}

void BaradEditor::resized()
{
    cache = juce::Image();
    if (tabs.size() != (size_t) NumPages || knobs.size() != (size_t) NumParams)
        return;
    const int tabW = (getWidth() - 24) / NumPages;
    for (int i = 0; i < NumPages; ++i)
        tabs[(size_t) i]->setBounds(12 + i * tabW, 68, tabW, 30);
    screen.setBounds(16, 108, 520, 452);
    layoutPage();
}

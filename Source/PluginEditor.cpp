#include "PluginEditor.h"
#include "Assets.h"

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
        "HOME", "TUNE", "PITCH", "GATE", "EQ", "COMP", "SATURATE", "DE-ESS", "DOUBLE", "CHORUS", "DELAY", "VERB", "GHOST", "LIMIT", "SFX"
    };

    const std::vector<int>& pageKnobs(int page)
    {
        static const std::vector<std::vector<int>> t = {
            { pTone, pAirMacro },
            { pTuneRetune, pTuneAmt },
            { pPitch, pPitFormant, pPitMix },
            { pGateThr },
            { pLowCut, pBody, pPres, pAir },
            { pCompress, pMakeup },
            { pSat },
            { pDessAmt, pDessFreq },
            { pDblAmt, pDblWidth },
            { pChMix, pChDepth },
            { pDlyMix, pDlyFb, pDlyLofi },
            { pVerbDecay, pVerbMix, pVerbBloom, pVerbSize },
            { pGhost },
            { pLimGain, pLimMakeup },
            { pDist, pBits, pFlgMix, pUnder, pPan, pSpeed, pHeli }
        };
        return t[(size_t) page];
    }

    // the small knobs in the strip under the two big panels
    const std::vector<int>& secondaryKnobs(int page)
    {
        static const std::vector<std::vector<int>> t = {
            { pIn, pPunch, pMix, pOut },                         // HOME
            {},                                                  // TUNE
            { pPitScoop, pPitDrift },                            // PITCH
            {},                                                  // GATE
            { pMudF, pPresF },                                   // EQ
            {},                                                  // COMP
            {},                                                  // SATURATE
            {},                                                  // DE-ESS
            { pDblDet, pDblTime },                               // DOUBLE
            { pChRate },                                         // CHORUS
            { pDlyTime, pDlyTone, pDlyLow },                     // DELAY
            { pVerbPre, pVerbMetal, pVerbLow },                  // VERB
            { pGhostLow },                                       // GHOST
            {},                                                  // LIMIT
            { pFlgRate, pFlgFb, pRate, pCrushMix }               // SFX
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

    // a domed rivet / bolt head
    void drawRivet(juce::Graphics& g, float cx, float cy, float r)
    {
        g.setColour(juce::Colours::black.withAlpha(0.6f));
        g.fillEllipse(cx - r + 0.5f, cy - r + 1.2f, r * 2.0f, r * 2.0f);
        juce::ColourGradient cg(juce::Colour(240, 233, 252), cx - r * 0.35f, cy - r * 0.45f,
                                juce::Colour(38, 32, 56), cx - r * 0.35f + r * 1.7f, cy - r * 0.45f, true);
        cg.addColour(0.30, juce::Colour(156, 148, 182));
        g.setGradientFill(cg);
        g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);
        g.setColour(juce::Colour(12, 8, 22));
        g.drawEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f, 0.8f);
    }

    // diagonal warning stripes (dark + violet), clipped to the rectangle
    void drawHazard(juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.saveState();
        g.reduceClipRegion(r.toNearestInt());
        g.setColour(juce::Colour(3, 2, 8));
        g.fillRect(r);
        g.setColour(juce::Colour(150, 70, 230).withAlpha(0.9f));
        for (float x = r.getX() - r.getHeight(); x < r.getRight(); x += 6.0f)
        {
            juce::Path p;
            p.startNewSubPath(x, r.getBottom());
            p.lineTo(x + 3.0f, r.getBottom());
            p.lineTo(x + 3.0f + r.getHeight(), r.getY());
            p.lineTo(x + r.getHeight(), r.getY());
            p.closeSubPath();
            g.fillPath(p);
        }
        g.restoreState();
    }

    // small cooling slots
    void drawVents(juce::Graphics& g, float x, float y, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const auto s = juce::Rectangle<float>(x + (float) i * 8.0f, y, 4.0f, 4.8f);
            g.setColour(juce::Colour(3, 2, 8));
            g.fillRoundedRectangle(s, 1.0f);
            g.setColour(juce::Colours::white.withAlpha(0.18f));
            g.drawLine(s.getX(), s.getBottom() + 0.5f, s.getRight(), s.getBottom() + 0.5f, 0.8f);
        }
    }

    // engraved lettering on metal (dark cut with a light edge below it)
    void drawEngraved(juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r,
                      juce::Justification j, float size = 8.0f)
    {
        g.setFont(monoFont(size, true));
        g.setColour(juce::Colours::white.withAlpha(0.30f));
        g.drawText(text, r.translated(0.0f, 0.8f).toNearestInt(), j, false);
        g.setColour(juce::Colour(8, 5, 16));
        g.drawText(text, r.toNearestInt(), j, false);
    }

    // The main look: a thick brushed-metal hull plate with a recessed dark glass window.
    //   T = thickness of the metal frame (13 for the big panels, 6 for the small strips)
    void drawHullPanel(juce::Graphics& g, juce::Rectangle<float> r, float T, const juce::String& plate = juce::String())
    {
        const bool big = T > 9.0f;
        const float c = big ? 12.0f : (T > 4.0f ? 8.0f : 6.0f);
        const auto outer = chamfer(r, c);

        juce::ColourGradient metal(juce::Colour(172, 164, 200), 0.0f, r.getY(), juce::Colour(26, 20, 40), 0.0f, r.getBottom(), false);
        metal.addColour(0.06, juce::Colour(124, 116, 152));
        metal.addColour(0.45, juce::Colour(70, 63, 92));
        metal.addColour(0.80, juce::Colour(44, 38, 62));
        g.setGradientFill(metal);
        g.fillPath(outer);

        // brushed grain
        g.saveState();
        g.reduceClipRegion(outer, juce::AffineTransform());
        juce::Random rnd(7 + (int) r.getWidth());
        for (float y = r.getY(); y < r.getBottom(); y += 2.0f)
        {
            const float a = 0.05f + 0.10f * rnd.nextFloat();
            g.setColour((rnd.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha(a));
            g.fillRect(r.getX(), y, r.getWidth(), 1.0f);
        }
        g.restoreState();

        g.setColour(juce::Colour(4, 2, 10));
        g.strokePath(outer, juce::PathStrokeType(2.0f));
        g.setColour(juce::Colour(220, 212, 245).withAlpha(0.6f));
        g.drawLine(r.getX() + c, r.getY() + 1.4f, r.getRight() - c, r.getY() + 1.4f, 1.0f);
        g.setColour(juce::Colour(200, 190, 235).withAlpha(0.35f));
        g.drawLine(r.getX() + 1.4f, r.getY() + c, r.getX() + 1.4f, r.getBottom() - c, 1.0f);
        g.setColour(juce::Colours::black.withAlpha(0.8f));
        g.drawLine(r.getX() + c, r.getBottom() - 1.4f, r.getRight() - c, r.getBottom() - 1.4f, 1.0f);
        if (T > 4.0f)
        {
            g.setColour(juce::Colour(10, 6, 20).withAlpha(0.9f));
            g.strokePath(chamfer(r.reduced(3.0f), c - 2.0f), juce::PathStrokeType(1.0f));
            g.setColour(juce::Colour(150, 130, 210).withAlpha(0.28f));
            g.strokePath(chamfer(r.reduced(4.0f), c - 3.0f), juce::PathStrokeType(1.0f));
        }

        // recessed dark glass
        const auto in = r.reduced(T);
        const auto inner = chamfer(in, big ? 8.0f : 5.0f);
        juce::ColourGradient glass(juce::Colour(24, 12, 48).withAlpha(0.88f), in.getX(), in.getY(),
                                   juce::Colour(5, 3, 11).withAlpha(0.9f), in.getX(), in.getBottom(), false);
        g.setGradientFill(glass);
        g.fillPath(inner);

        g.saveState();
        g.reduceClipRegion(inner, juce::AffineTransform());
        g.setColour(juce::Colours::white.withAlpha(0.02f));
        for (float y = in.getY(); y < in.getBottom(); y += 3.0f)
            g.fillRect(in.getX(), y, in.getWidth(), 1.0f);
        juce::ColourGradient gloss(juce::Colours::white.withAlpha(0.06f), in.getX(), in.getY(),
                                   juce::Colours::transparentWhite, in.getX(), in.getY() + in.getHeight() * 0.25f, false);
        g.setGradientFill(gloss);
        g.fillRect(in.withHeight(in.getHeight() * 0.25f));
        // the window is sunk into the metal: shadow along its top and left edge
        for (int i = 0; i < 5; ++i)
        {
            const float a = 0.45f * (1.0f - (float) i / 5.0f);
            g.setColour(juce::Colours::black.withAlpha(a));
            g.fillRect(in.getX(), in.getY() + (float) i, in.getWidth(), 1.0f);
            g.fillRect(in.getX() + (float) i, in.getY(), 1.0f, in.getHeight());
        }
        g.restoreState();

        g.setColour(kViolet.withAlpha(0.6f));
        g.strokePath(inner, juce::PathStrokeType(big ? 1.6f : 1.1f));

        if (big)
        {
            drawRivet(g, r.getX() + 7.0f, r.getY() + 7.0f, 3.4f);
            drawRivet(g, r.getRight() - 7.0f, r.getY() + 7.0f, 3.4f);
            drawRivet(g, r.getX() + 7.0f, r.getBottom() - 7.0f, 3.4f);
            drawRivet(g, r.getRight() - 7.0f, r.getBottom() - 7.0f, 3.4f);
            drawHazard(g, juce::Rectangle<float>(r.getX() + 18.0f, r.getBottom() - 8.2f, 44.0f, 4.4f));
            drawVents(g, r.getRight() - 70.0f, r.getBottom() - 8.0f, 5);
            if (plate.isNotEmpty())
                drawEngraved(g, plate, juce::Rectangle<float>(r.getX() + 22.0f, r.getY() + 1.0f, r.getWidth() * 0.6f, 11.0f),
                             juce::Justification::centredLeft, 8.0f);
        }
        else if (T > 4.0f)
        {
            drawRivet(g, r.getX() + 3.8f, r.getCentreY(), 1.9f);
            drawRivet(g, r.getRight() - 3.8f, r.getCentreY(), 1.9f);
        }
    }

    // the whole window gets a hull border
    void drawOuterHull(juce::Graphics& g, int w, int h)
    {
        const auto all = juce::Rectangle<float>(0.0f, 0.0f, (float) w, (float) h);
        juce::Path ring;
        ring.addRectangle(all);
        ring.addRectangle(all.reduced(6.0f));
        ring.setUsingNonZeroWinding(false);
        juce::ColourGradient metal(juce::Colour(150, 142, 178), 0.0f, 0.0f, juce::Colour(22, 16, 36), 0.0f, (float) h, false);
        metal.addColour(0.5, juce::Colour(58, 52, 80));
        g.setGradientFill(metal);
        g.fillPath(ring);
        juce::Random rnd(99);
        g.saveState();
        g.reduceClipRegion(ring, juce::AffineTransform());
        for (float y = 0.0f; y < (float) h; y += 2.0f)
        {
            g.setColour((rnd.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha(0.05f + 0.10f * rnd.nextFloat()));
            g.fillRect(0.0f, y, (float) w, 1.0f);
        }
        g.restoreState();
        g.setColour(juce::Colour(4, 2, 10));
        g.drawRect(all.reduced(0.5f), 1.0f);
        g.drawRect(all.reduced(5.5f), 1.0f);
        g.setColour(juce::Colour(220, 212, 245).withAlpha(0.45f));
        g.drawLine(1.5f, 1.5f, (float) w - 1.5f, 1.5f, 1.0f);
        drawRivet(g, 3.0f, 3.0f, 2.1f);
        drawRivet(g, (float) w - 3.0f, 3.0f, 2.1f);
        drawRivet(g, 3.0f, (float) h - 3.0f, 2.1f);
        drawRivet(g, (float) w - 3.0f, (float) h - 3.0f, 2.1f);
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

    // chrome bezel ring around the knob, with a dark well inside it
    const float ringW = juce::jlimit(2.5f, 7.0f, r * 0.085f);
    {
        juce::Path ring;
        ring.addEllipse(c.x - r + 0.5f, c.y - r + 0.5f, (r - 0.5f) * 2.0f, (r - 0.5f) * 2.0f);
        ring.addEllipse(c.x - r + ringW, c.y - r + ringW, (r - ringW) * 2.0f, (r - ringW) * 2.0f);
        ring.setUsingNonZeroWinding(false);
        juce::ColourGradient chrome(juce::Colour(176, 168, 204), c.x, c.y - r, juce::Colour(20, 15, 32), c.x, c.y + r, false);
        chrome.addColour(0.35, juce::Colour(92, 84, 118));
        chrome.addColour(0.6, juce::Colour(46, 40, 66));
        g.setGradientFill(chrome);
        g.fillPath(ring);
        g.setColour(juce::Colours::black.withAlpha(0.85f));
        g.drawEllipse(c.x - r + 0.5f, c.y - r + 0.5f, (r - 0.5f) * 2.0f, (r - 0.5f) * 2.0f, 1.0f);
        g.setColour(juce::Colour(8, 5, 16));
        g.fillEllipse(c.x - r + ringW, c.y - r + ringW, (r - ringW) * 2.0f, (r - ringW) * 2.0f);
        g.setColour(juce::Colours::black);
        g.drawEllipse(c.x - r + ringW, c.y - r + ringW, (r - ringW) * 2.0f, (r - ringW) * 2.0f, 1.0f);
    }

    // LED ring
    const int leds = 23;
    const float ringR = r - ringW - juce::jlimit(2.5f, 5.0f, r * 0.06f);
    for (int i = 0; i < leds; ++i)
    {
        const float t = (float) i / (float) (leds - 1);
        const float a = startAngle + t * (endAngle - startAngle);
        const float px = c.x + std::sin(a) * ringR;
        const float py = c.y - std::cos(a) * ringR;
        const bool lit = t <= sliderPos + 0.001f;
        const auto col = kViolet.brighter(0.6f).interpolatedWith(juce::Colours::white, 0.35f * t);
        const float k = r > 40.0f ? 1.0f : 0.75f;
        if (lit)
        {
            g.setColour(col.withAlpha(0.22f));
            g.fillEllipse(px - 3.6f * k, py - 3.6f * k, 7.2f * k, 7.2f * k);
            g.setColour(col);
            g.fillEllipse(px - 1.8f * k, py - 1.8f * k, 3.6f * k, 3.6f * k);
        }
        else
        {
            g.setColour(juce::Colours::white.withAlpha(0.38f));
            g.fillEllipse(px - 1.3f * k, py - 1.3f * k, 2.6f * k, 2.6f * k);
        }
    }

    // metal disc: shadow, knurled edge, brushed face
    const float dr = ringR - juce::jlimit(4.5f, 9.0f, r * 0.10f);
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
    g.setColour(juce::Colours::white.withAlpha(0.06f));
    for (int k = 1; k < 6; ++k)
        g.drawEllipse(c.x - fr * (float) k / 6.0f, c.y - fr * (float) k / 6.0f, fr * 2.0f * (float) k / 6.0f, fr * 2.0f * (float) k / 6.0f, 0.8f);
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
    juce::Colour top = on ? juce::Colour(128, 66, 230) : juce::Colour(76, 66, 104);
    juce::Colour bot = on ? juce::Colour(58, 24, 126) : juce::Colour(24, 18, 40);
    if (hl && !on) { top = top.brighter(0.2f); bot = bot.brighter(0.15f); }
    if (on)
    {
        g.setColour(kViolet.withAlpha(0.22f));
        g.strokePath(shape, juce::PathStrokeType(5.0f));
    }
    g.setGradientFill(juce::ColourGradient(top, 0.0f, r.getY(), bot, 0.0f, r.getBottom(), false));
    g.fillPath(shape);
    g.setColour(juce::Colours::white.withAlpha(on ? 0.30f : 0.18f));
    g.drawLine(r.getX() + 8.0f, r.getY() + 1.5f, r.getRight() - 8.0f, r.getY() + 1.5f, 1.0f);
    g.setColour(on ? kPink : (hl ? kViolet : juce::Colour(150, 136, 196).withAlpha(0.6f)));
    g.strokePath(shape, juce::PathStrokeType(on ? 1.8f : 1.2f));
    g.setColour(on ? juce::Colours::white : kLight.withAlpha(0.75f));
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
        // key / scale / preset buttons: small bevelled metal plates, violet and lit when chosen
        const auto shape = chamfer(r, 5.0f);
        juce::Colour top = on ? juce::Colour(128, 66, 230) : juce::Colour(76, 66, 104);
        juce::Colour bot = on ? juce::Colour(58, 24, 126) : juce::Colour(24, 18, 40);
        if (hl && !on) { top = top.brighter(0.2f); bot = bot.brighter(0.15f); }
        if (down) { top = top.darker(0.3f); bot = bot.darker(0.3f); }
        if (on)
        {
            g.setColour(kViolet.withAlpha(0.22f));
            g.strokePath(shape, juce::PathStrokeType(4.0f));
        }
        g.setGradientFill(juce::ColourGradient(top, 0.0f, r.getY(), bot, 0.0f, r.getBottom(), false));
        g.fillPath(shape);
        g.setColour(juce::Colours::white.withAlpha(on ? 0.30f : 0.18f));
        g.drawLine(r.getX() + 6.0f, r.getY() + 1.5f, r.getRight() - 6.0f, r.getY() + 1.5f, 1.0f);
        g.setColour(juce::Colours::black.withAlpha(0.7f));
        g.drawLine(r.getX() + 6.0f, r.getBottom() - 1.0f, r.getRight() - 6.0f, r.getBottom() - 1.0f, 1.0f);
        g.setColour(on ? kPink : (hl ? kViolet : juce::Colour(150, 136, 196).withAlpha(0.6f)));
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
        const float strength = juce::jlimit(0.25f, 1.0f, uiIn * 2.5f);
        hits.push_back({ uiTime, strength });
        if (page == PgVerb)
        {
            const float life0 = juce::jmin(3.0f, 0.8f + 0.5f * getP(pVerbDecay));
            const int cnt = 8 + (int) (16.0f * strength);
            for (int k = 0; k < cnt; ++k)
            {
                const float ang = uiRng.nextFloat() * 6.2831853f, sp = 50.0f + uiRng.nextFloat() * 120.0f * (0.6f + 0.5f * getP(pVerbSize));
                const float life = life0 * (0.45f + uiRng.nextFloat() * 0.8f);
                glints.push_back({ 0.0f, 0.0f, std::cos(ang) * sp, std::sin(ang) * sp, life, life, 0.7f + uiRng.nextFloat() * 1.3f });
            }
        }
    }
    for (auto& s : glints)
    {
        s.x += s.vx * (1.0f / 30.0f);
        s.y += s.vy * (1.0f / 30.0f);
        s.vx *= 0.965f;
        s.vy *= 0.965f;
        s.life -= 1.0f / 30.0f;
    }
    glints.erase(std::remove_if(glints.begin(), glints.end(), [](const Glint& s) { return s.life <= 0.0f; }), glints.end());
    if (glints.size() > 260) glints.erase(glints.begin(), glints.begin() + (long) (glints.size() - 260));
    hits.erase(std::remove_if(hits.begin(), hits.end(), [this](const Hit& h) { return uiTime - h.born > 14.0f; }), hits.end());
    if (hits.size() > 40) hits.erase(hits.begin());
    uiComp = uiComp * 0.8f + proc.compGR.load() * 0.2f;
    uiDess = uiDess * 0.8f + proc.dessGR.load() * 0.2f;
    uiLim  = uiLim * 0.8f + proc.limGR.load() * 0.2f;
    for (int b = 0; b < 3; ++b)
        satHist[b][satHistPos] = proc.satLift[b].load();
    satHistPos = (satHistPos + 1) % 160;
    repaint();
}

void ScreenView::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    static const char* titles[NumPages] = {
        "LIVE VOICE", "PITCH CORRECTION  -  grey = you, purple = tuned", "PITCH  /  FORMANT", "NOISE GATE", "EQUALIZER  -  drag the dots", "COMPRESSOR  -  grey = you, purple = after", "SATURATION  -  live band lift", "DE-ESSER", "DOUBLER  /  STEREO FIELD",
        "CHORUS  /  STEREO FIELD", "DELAY  -  L / R", "REVERB", "GHOST", "LIMITER", "SOUND FX"
    };
    if (frameImg.isNull() || frameImg.getWidth() != getWidth() * 2 || frameImg.getHeight() != getHeight() * 2)
    {
        frameImg = juce::Image(juce::Image::ARGB, getWidth() * 2, getHeight() * 2, true);
        juce::Graphics gi(frameImg);
        gi.addTransform(juce::AffineTransform::scale(2.0f));
        drawHullPanel(gi, r, 13.0f, "BARADDUR AUDIO  //  PROCESSOR");
    }
    g.drawImage(frameImg, r);
    g.setColour(kDim.brighter(0.2f));
    g.setFont(monoFont(11.0f, true));
    juce::String ttl(titles[page]);
    {
        const double sr = std::max(1.0, proc.getSampleRate());
        const bool live = proc.isLive();
        if (page == PgPitch)
        {
            const int ms = (int) std::lround(1000.0 * (double) proc.pitchLatency() / sr);
            ttl = live ? "PITCH  -  LIVE REC: DELAY " + juce::String(ms) + " ms, LOWER QUALITY"
                       : "PITCH  -  DELAY " + juce::String(ms) + " ms  -  RECORDING? USE LIVE REC (TOP)";
        }
        else if (page == PgGhost)
            ttl = live ? "GHOST IS OFF IN LIVE REC  -  SWITCH LIVE REC OFF TO HEAR IT"
                       : "GHOST  -  NEEDS DELAY  -  RECORDING? USE LIVE REC (TOP)";
    }
    g.drawText(ttl, r.reduced(24.0f, 0.0f).withTrimmedTop(17.0f).removeFromTop(16.0f).toNearestInt(),
               juce::Justification::centredLeft, false);
    auto area = r.reduced(22.0f, 36.0f);
    area.removeFromTop(2.0f);

    switch (page)
    {
        case PgHome:    paintHome(g, area); break;
        case PgTune:    paintTune(g, area); break;
        case PgGate:    paintGate(g, area); break;
        case PgPitch:   paintPitch(g, area); break;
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
    const float thrDb = getP(pGateThr);
    const bool active = thrDb > -79.5f;
    const float gRange = juce::Decibels::decibelsToGain(juce::jmin(-6.0f, getP(pGateRange)));
    const float gain = proc.gateGainNow.load();
    const bool open = proc.gateOpen.load() > 0.5f || !active;

    auto dbUnit = [](float lin) { return juce::jlimit(0.0f, 1.0f, (20.0f * std::log10(std::max(lin, 1.0e-5f)) + 60.0f) / 60.0f); };

    // ---------- top: the voice, 3 seconds of it. grey = what came in, violet = what got through, pink haze = what the gate cut ----------
    auto scope = a.removeFromTop(a.getHeight() * 0.56f);
    a.removeFromTop(8.0f);
    g.setColour(juce::Colour(10, 6, 20));
    g.fillPath(chamfer(scope, 6.0f));
    g.setColour(kViolet.withAlpha(0.35f));
    g.strokePath(chamfer(scope.reduced(0.5f), 6.0f), juce::PathStrokeType(1.0f));

    auto plot = scope.reduced(10.0f, 12.0f);
    const float cy = plot.getCentreY(), half = plot.getHeight() * 0.5f;
    drawGrid(g, plot, 8, 4);
    g.setColour(kViolet.withAlpha(0.22f));
    g.drawHorizontalLine((int) cy, plot.getX(), plot.getRight());

    const int n = BaradProcessor::kHist;
    const int pos = proc.histPos.load();
    const float bw = plot.getWidth() / (float) n;
    for (int i = 0; i < n; ++i)
    {
        const int idx = (pos + i) % n;
        const float inLin = proc.histInPk[(size_t) idx].load();
        const float gt = active ? proc.histGate[(size_t) idx].load() : 1.0f;
        const float hIn = dbUnit(inLin) * half;
        const float hOut = dbUnit(inLin * gt) * half;
        const float x = plot.getX() + (float) i * bw;
        if (hIn < 0.5f)
            continue;
        g.setColour(kDim.withAlpha(0.30f));
        g.fillRect(x, cy - hIn, bw - 0.6f, hIn * 2.0f);
        if (hIn > hOut + 0.8f)
        {
            g.setColour(kPink.withAlpha(0.22f));
            g.fillRect(x, cy - hIn, bw - 0.6f, hIn - hOut);
            g.fillRect(x, cy + hOut, bw - 0.6f, hIn - hOut);
        }
        g.setColour(kViolet.interpolatedWith(kPink, (float) i / (float) n * 0.8f).withAlpha(0.95f));
        g.fillRect(x, cy - hOut, bw - 0.6f, hOut * 2.0f);
    }

    if (active)
    {
        const float ty = dbUnit(juce::Decibels::decibelsToGain(thrDb)) * half;
        const float dash[2] = { 5.0f, 4.0f };
        g.setColour(kPink);
        g.drawDashedLine(juce::Line<float>(plot.getX(), cy - ty, plot.getRight(), cy - ty), dash, 2, 1.4f);
        g.drawDashedLine(juce::Line<float>(plot.getX(), cy + ty, plot.getRight(), cy + ty), dash, 2, 1.4f);
        g.setFont(monoFont(9.0f, true));
        g.drawText(juce::String(thrDb, 0) + " dB", plot.withHeight(12.0f).withY(cy - ty - 13.0f).toNearestInt(),
                   juce::Justification::centredRight, false);
    }
    g.setFont(monoFont(9.0f, true));
    g.setColour(kDim);
    g.drawText("-3 s", plot.withHeight(12.0f).toNearestInt(), juce::Justification::centredLeft, false);
    g.drawText("NOW", plot.withHeight(12.0f).withY(plot.getBottom() - 12.0f).toNearestInt(), juce::Justification::centredRight, false);

    // ---------- bottom: a blast door. It opens while the voice is above the threshold and slams shut when it is not ----------
    auto door = a;
    g.setColour(juce::Colour(8, 5, 16));
    g.fillPath(chamfer(door, 6.0f));
    g.setColour(kViolet.withAlpha(0.35f));
    g.strokePath(chamfer(door.reduced(0.5f), 6.0f), juce::PathStrokeType(1.0f));
    auto in = door.reduced(8.0f);
    const float dcx = in.getCentreX();
    const float openAmt = active ? juce::jlimit(0.0f, 1.0f, (gain - gRange) / (1.0f - gRange + 1.0e-4f)) : 1.0f;
    const float gapHalf = in.getWidth() * 0.5f * (0.03f + 0.97f * openAmt);

    // the light behind the door
    g.setGradientFill(juce::ColourGradient(kPink.withAlpha(0.10f + 0.40f * openAmt), dcx, in.getCentreY(),
                                           juce::Colours::transparentBlack, dcx + in.getWidth() * 0.5f, in.getCentreY(), true));
    g.fillRect(in);

    // the voice, visible only through the opening
    g.saveState();
    g.reduceClipRegion(juce::Rectangle<float>(dcx - gapHalf, in.getY(), gapHalf * 2.0f, in.getHeight()).toNearestInt());
    {
        juce::Path wave;
        const int sn = BaradProcessor::kScope;
        const int sp = proc.scopePos.load();
        const int pts = 160;
        for (int i = 0; i < pts; ++i)
        {
            const int idx = (sp + i * (sn / pts)) % sn;
            const float s = 0.5f * (proc.scopeL[(size_t) idx].load() + proc.scopeR[(size_t) idx].load());
            const float x = in.getX() + in.getWidth() * (float) i / (float) (pts - 1);
            const float y = in.getCentreY() - juce::jlimit(-1.0f, 1.0f, s * 3.0f) * in.getHeight() * 0.45f;
            if (i == 0) wave.startNewSubPath(x, y); else wave.lineTo(x, y);
        }
        glowLine(g, wave, kPink, 1.4f);
    }
    g.restoreState();

    // the two steel plates
    auto plateL = juce::Rectangle<float>(in.getX(), in.getY(), juce::jmax(0.0f, dcx - gapHalf - in.getX()), in.getHeight());
    auto plateR = juce::Rectangle<float>(dcx + gapHalf, in.getY(), juce::jmax(0.0f, in.getRight() - dcx - gapHalf), in.getHeight());
    for (int side = 0; side < 2; ++side)
    {
        auto p = side == 0 ? plateL : plateR;
        if (p.getWidth() < 2.0f)
            continue;
        g.setGradientFill(juce::ColourGradient(juce::Colour(92, 80, 128), p.getX(), p.getY(),
                                               juce::Colour(30, 24, 52), p.getX(), p.getBottom(), false));
        g.fillRect(p);
        g.setColour(juce::Colours::white.withAlpha(0.10f));
        g.drawHorizontalLine((int) p.getY() + 1, p.getX(), p.getRight());
        // hazard stripe on the edge that closes
        const auto stripe = side == 0 ? p.removeFromRight(juce::jmin(12.0f, p.getWidth()))
                                      : p.removeFromLeft(juce::jmin(12.0f, p.getWidth()));
        drawHazard(g, stripe);
        if (p.getWidth() > 56.0f)
        {
            drawVents(g, p.getX() + 18.0f, p.getCentreY() - 2.0f, juce::jmin(5, (int) ((p.getWidth() - 30.0f) / 8.0f)));
            drawRivet(g, p.getX() + 8.0f, p.getY() + 9.0f, 3.0f);
            drawRivet(g, p.getX() + 8.0f, p.getBottom() - 9.0f, 3.0f);
        }
    }

    g.setFont(monoFont(11.0f, true));
    g.setColour((open ? kPink : kDim).brighter(0.3f));
    g.drawText(!active ? "BYPASS" : (open ? "OPEN" : "CLOSED"), door.withHeight(18.0f).translated(0.0f, 4.0f).toNearestInt(),
               juce::Justification::centred, false);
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

    auto side = a.removeFromRight(58.0f);
    a.removeFromRight(8.0f);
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

    // gain reduction meter with a real dB scale: 24 segments, one per dB
    {
        g.setColour(kDim);
        g.setFont(monoFont(10.0f, true));
        g.drawText("GR dB", side.removeFromTop(14.0f).toNearestInt(), juce::Justification::centred, false);
        auto readout = side.removeFromBottom(20.0f);
        auto bar = side.withTrimmedLeft(26.0f).reduced(0.0f, 4.0f);
        g.setColour(juce::Colour(14, 9, 26));
        g.fillRect(bar.expanded(2.0f));
        const float gr = juce::jlimit(0.0f, 24.0f, -uiComp);
        const float segH = bar.getHeight() / 24.0f;
        for (int i = 0; i < 24; ++i)
        {
            const bool lit = (float) i + 0.5f < gr;
            const float t = (float) i / 23.0f;
            const auto col = kViolet.interpolatedWith(kPink, t);
            g.setColour(lit ? col : juce::Colour(34, 22, 60));
            g.fillRect(bar.getX(), bar.getY() + (float) i * segH + 0.6f, bar.getWidth(), segH - 1.2f);
        }
        g.setFont(monoFont(9.0f));
        for (int d = 0; d <= 24; d += 6)
        {
            const float y = bar.getY() + (float) d * segH;
            g.setColour(kLight.withAlpha(0.7f));
            g.drawHorizontalLine((int) y, bar.getX() - 5.0f, bar.getX() - 1.0f);
            g.setColour(kDim);
            g.drawText(d == 0 ? "0" : "-" + juce::String(d), juce::Rectangle<float>(side.getX(), y - 6.0f, 22.0f, 12.0f).toNearestInt(),
                       juce::Justification::centredRight, false);
        }
        g.setFont(monoFont(11.5f, true));
        g.setColour(kLight);
        g.drawText(juce::String(uiComp, 1), readout.toNearestInt(), juce::Justification::centred, false);
    }
}

void ScreenView::paintSat(juce::Graphics& g, juce::Rectangle<float> a)
{
    // top: the live voice spectrum with the three lifted zones (body, presence, air) lit up by how much each is lifted
    auto plot = a.removeFromTop(a.getHeight() * 0.58f);
    a.removeFromTop(10.0f);
    g.setColour(juce::Colour(14, 9, 26));
    g.fillRect(plot);
    drawGrid(g, plot, 10, 4);
    g.setColour(kViolet.withAlpha(0.25f));
    g.drawRect(plot, 1.0f);

    auto fx = [&](float f) { return plot.getX() + plot.getWidth() * std::log(f / 20.0f) / std::log(1000.0f); };
    struct Zone { float f0, f1; const char* name; juce::Colour col; };
    const Zone zones[3] = { { 40.0f, 170.0f, "BODY", kViolet }, { 2600.0f, 8000.0f, "PRESENCE", kPink }, { 8000.0f, 20000.0f, "AIR", juce::Colour(150, 200, 255) } };
    for (int z = 0; z < 3; ++z)
    {
        const float lift = juce::jlimit(0.0f, 1.0f, proc.satLift[z].load() / 9.0f);
        auto zr = juce::Rectangle<float>(fx(zones[z].f0), plot.getY() + 1.0f, fx(zones[z].f1) - fx(zones[z].f0), plot.getHeight() - 2.0f);
        juce::ColourGradient zg(zones[z].col.withAlpha(0.10f + 0.40f * lift), zr.getX(), zr.getBottom(),
                                zones[z].col.withAlpha(0.02f), zr.getX(), zr.getY(), false);
        g.setGradientFill(zg);
        g.fillRect(zr);
        g.setColour(zones[z].col.withAlpha(0.35f + 0.5f * lift));
        g.drawVerticalLine((int) zr.getX(), zr.getY(), zr.getBottom());
        g.setFont(monoFont(9.0f, true));
        g.drawText(zones[z].name, zr.toNearestInt().withHeight(14).translated(0, 3), juce::Justification::centred, false);
        g.setFont(monoFont(11.0f, true));
        g.setColour(kLight.withAlpha(0.55f + 0.45f * lift));
        g.drawText("+" + juce::String(proc.satLift[z].load(), 1) + " dB", zr.toNearestInt().withTop((int) plot.getBottom() - 20).withHeight(16),
                   juce::Justification::centred, false);
    }
    {
        const auto sp = makeSpectrumPath(proc, plot, 0.9f);
        g.setColour(kViolet.withAlpha(0.22f));
        g.fillPath(sp);
        g.setColour(kLight.withAlpha(0.85f));
        g.strokePath(sp, juce::PathStrokeType(1.4f));
    }
    g.setColour(kDim);
    g.setFont(monoFont(9.0f));
    for (float f : { 100.0f, 1000.0f, 10000.0f })
        g.drawText(f >= 1000.0f ? juce::String((int) (f / 1000.0f)) + "k" : juce::String((int) f),
                   juce::Rectangle<float>(fx(f) - 16.0f, plot.getBottom() - 38.0f, 32.0f, 12.0f).toNearestInt(), juce::Justification::centred, false);

    // bottom: how much each band was lifted over the last few seconds
    g.setColour(juce::Colour(14, 9, 26));
    g.fillRect(a);
    g.setColour(kViolet.withAlpha(0.25f));
    g.drawRect(a, 1.0f);
    g.setColour(kDim);
    g.setFont(monoFont(9.0f, true));
    g.drawText("LIFT OVER TIME  (0 - 9 dB)", a.toNearestInt().withHeight(14).translated(6, 2), juce::Justification::centredLeft, false);
    auto lane = a.withTrimmedTop(16.0f).reduced(2.0f);
    const juce::Colour cols[3] = { kViolet, kPink, juce::Colour(150, 200, 255) };
    for (int b = 0; b < 3; ++b)
    {
        juce::Path p;
        p.startNewSubPath(lane.getX(), lane.getBottom());
        for (int i = 0; i < 160; ++i)
        {
            const float v = juce::jlimit(0.0f, 1.0f, satHist[b][(satHistPos + i) % 160] / 9.0f);
            p.lineTo(lane.getX() + lane.getWidth() * (float) i / 159.0f, lane.getBottom() - v * lane.getHeight());
        }
        p.lineTo(lane.getRight(), lane.getBottom());
        p.closeSubPath();
        g.setColour(cols[b].withAlpha(0.28f));
        g.fillPath(p);
        g.setColour(cols[b].withAlpha(0.9f));
        g.strokePath(p, juce::PathStrokeType(1.2f));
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
    const bool isDouble = page == PgDouble;
    const float twoPi = 6.2831853f;

    // ---- what the output really does (from the last 85 ms of audio) ----
    {
        const int n = BaradProcessor::kScope;
        double sLL = 0.0, sRR = 0.0, sLR = 0.0, sMM = 0.0, sSS = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const float l = proc.scopeL[(size_t) i].load(), r = proc.scopeR[(size_t) i].load();
            sLL += l * l; sRR += r * r; sLR += l * r;
            const float m = 0.5f * (l + r), s = 0.5f * (l - r);
            sMM += m * m; sSS += s * s;
        }
        const float corr = (sLL + sRR) > 1.0e-7 ? (float) (sLR / std::sqrt(sLL * sRR + 1.0e-12)) : stCorr;
        const float wid = (sMM + sSS) > 1.0e-7 ? (float) std::sqrt(sSS / (sMM + 1.0e-9)) : stWidth;
        stCorr += (juce::jlimit(-1.0f, 1.0f, corr) - stCorr) * 0.12f;
        stWidth += (juce::jlimit(0.0f, 2.0f, wid) - stWidth) * 0.12f;
    }

    auto meters = a.removeFromBottom(58.0f);
    auto arc = a;
    g.setColour(juce::Colour(10, 6, 20));
    g.fillPath(chamfer(arc, 6.0f));
    g.setColour(kViolet.withAlpha(0.35f));
    g.strokePath(chamfer(arc.reduced(0.5f), 6.0f), juce::PathStrokeType(1.0f));

    const float cx = arc.getCentreX();
    const float baseY = arc.getBottom() - 16.0f;
    const float R = juce::jmin(arc.getWidth() * 0.5f - 14.0f, arc.getHeight() - 34.0f);
    auto at = [&](float ang, float rad) { return juce::Point<float>(cx + rad * std::sin(ang), baseY - rad * std::cos(ang)); };

    g.saveState();
    g.reduceClipRegion(arc.reduced(1.0f).toNearestInt());

    // the stage: rings and spokes
    for (int k = 1; k <= 3; ++k)
    {
        juce::Path ring;
        ring.addCentredArc(cx, baseY, R * (float) k / 3.0f, R * (float) k / 3.0f, 0.0f, -1.5707963f, 1.5707963f, true);
        g.setColour(kViolet.withAlpha(k == 3 ? 0.55f : 0.22f));
        g.strokePath(ring, juce::PathStrokeType(k == 3 ? 1.6f : 1.0f));
    }
    for (int d = -60; d <= 60; d += 30)
    {
        const float ang = (float) d * 0.0174533f;
        g.setColour(kViolet.withAlpha(d == 0 ? 0.35f : 0.14f));
        g.drawLine(cx, baseY, at(ang, R).x, at(ang, R).y, 1.0f);
    }
    g.setColour(kViolet.withAlpha(0.5f));
    g.drawLine(cx - R, baseY, cx + R, baseY, 1.2f);
    g.setFont(monoFont(10.0f, true));
    g.setColour(kDim);
    g.drawText("L", (int) (cx - R) - 2, (int) baseY - 14, 18, 12, juce::Justification::centredLeft, false);
    g.drawText("R", (int) (cx + R) - 16, (int) baseY - 14, 18, 12, juce::Justification::centredRight, false);
    g.drawText("C", (int) cx - 9, (int) (baseY - R) - 2, 18, 12, juce::Justification::centred, false);

    // the real signal: a fan of dots. A straight vertical line = mono, a wide cloud = wide stereo
    {
        const int n = BaradProcessor::kScope;
        const int sp = proc.scopePos.load();
        for (int i = 0; i < n; ++i)
        {
            const int idx = (sp + i) % n;
            const float l = proc.scopeL[(size_t) idx].load(), r = proc.scopeR[(size_t) idx].load();
            const float mid = std::abs(l + r) * 0.5f, side = (l - r) * 0.5f;
            const float px = cx + juce::jlimit(-1.0f, 1.0f, side * 3.2f) * R;
            const float py = baseY - juce::jlimit(0.0f, 1.0f, mid * 3.2f) * R;
            const float age = (float) i / (float) n;
            g.setColour(kViolet.interpolatedWith(kPink, age).withAlpha(0.08f + 0.5f * age * age));
            g.fillEllipse(px - 1.3f, py - 1.3f, 2.6f, 2.6f);
        }
    }

    // the voices as glowing orbs on the stage
    auto orb = [&](juce::Point<float> p, float size, juce::Colour c, float alpha)
    {
        g.setGradientFill(juce::ColourGradient(c.withAlpha(0.55f * alpha), p.x, p.y, juce::Colours::transparentBlack, p.x + size * 2.6f, p.y, true));
        g.fillEllipse(p.x - size * 2.6f, p.y - size * 2.6f, size * 5.2f, size * 5.2f);
        g.setColour(c.brighter(0.4f).withAlpha(alpha));
        g.fillEllipse(p.x - size, p.y - size, size * 2.0f, size * 2.0f);
        g.setColour(juce::Colours::white.withAlpha(0.7f * alpha));
        g.fillEllipse(p.x - size * 0.35f, p.y - size * 0.55f, size * 0.7f, size * 0.5f);
    };
    const float t = uiTime;
    if (isDouble)
    {
        const float amt = getP(pDblAmt), w = getP(pDblWidth), det = getP(pDblDet), tm = getP(pDblTime);
        const float size = 5.0f + 9.0f * amt;
        orb(at(0.0f, R * 0.42f), 6.0f, kLight, 1.0f);                      // the original voice, in the middle
        for (int v = 0; v < 2; ++v)
        {
            const float sgn = v == 0 ? -1.0f : 1.0f;
            for (int k = 5; k >= 0; --k)
            {
                const float tt = t - (float) k * 0.05f;
                const float wob = det * 0.16f * std::sin(twoPi * (v == 0 ? 0.31f : 0.43f) * tt * 3.0f);
                const float ang = sgn * (0.12f + w * 1.25f) + wob;
                const float rad = R * (0.62f + 0.16f * det * std::sin(twoPi * (v == 0 ? 0.37f : 0.51f) * tt * 3.0f));
                const auto p = at(ang, rad);
                if (k == 0)
                {
                    g.setColour(kViolet.withAlpha(0.35f));
                    g.drawLine(at(0.0f, R * 0.42f).x, at(0.0f, R * 0.42f).y, p.x, p.y, 1.0f);
                    orb(p, size, v == 0 ? kViolet : kPink, 0.35f + 0.65f * amt);
                }
                else
                {
                    g.setColour((v == 0 ? kViolet : kPink).withAlpha(0.05f * (6.0f - (float) k) * (0.3f + amt)));
                    g.fillEllipse(p.x - size * 0.6f, p.y - size * 0.6f, size * 1.2f, size * 1.2f);
                }
            }
        }
        g.setFont(monoFont(9.0f, true));
        g.setColour(kDim);
        g.drawText("+" + juce::String(tm, 0) + " ms", juce::Rectangle<int>((int) (cx - 40.0f), (int) (baseY - R * 0.42f - 28.0f), 80, 12), juce::Justification::centred, false);
    }
    else
    {
        const float mix = getP(pChMix), depth = getP(pChDepth), rate = getP(pChRate);
        const float size = 5.0f + 9.0f * mix;
        orb(at(0.0f, R * 0.42f), 6.0f, kLight, 1.0f);
        for (int v = 0; v < 2; ++v)
        {
            const float sgn = v == 0 ? -1.0f : 1.0f;
            for (int k = 7; k >= 0; --k)
            {
                const float tt = t - (float) k * 0.045f;
                const float s = std::sin(twoPi * rate * 0.5f * tt) * sgn;       // left and right swing against each other
                const float ang = sgn * 0.5f + s * (0.15f + 0.9f * depth);
                const auto p = at(ang, R * (0.64f + 0.1f * std::cos(twoPi * rate * 0.5f * tt) * depth));
                if (k == 0)
                    orb(p, size, v == 0 ? kViolet : kPink, 0.35f + 0.65f * mix);
                else
                {
                    g.setColour((v == 0 ? kViolet : kPink).withAlpha(0.045f * (8.0f - (float) k) * (0.3f + mix)));
                    g.fillEllipse(p.x - size * 0.55f, p.y - size * 0.55f, size * 1.1f, size * 1.1f);
                }
            }
        }
        g.setFont(monoFont(9.0f, true));
        g.setColour(kDim);
        g.drawText(juce::String(rate, 2) + " Hz", juce::Rectangle<int>((int) (cx - 40.0f), (int) (baseY - R * 0.42f - 28.0f), 80, 12), juce::Justification::centred, false);
    }
    g.restoreState();

    // ---- two meters: how wide the sound is, and how well left and right agree ----
    meters.removeFromTop(6.0f);
    auto row = [&](juce::Rectangle<float> r, const char* name, float v01, bool centred, const juce::String& text)
    {
        g.setFont(monoFont(9.0f, true));
        g.setColour(kDim.brighter(0.3f));
        g.drawText(name, r.removeFromLeft(86.0f).toNearestInt(), juce::Justification::centredLeft, false);
        g.setColour(kLight);
        g.drawText(text, r.removeFromRight(56.0f).toNearestInt(), juce::Justification::centredRight, false);
        auto bar = r.reduced(0.0f, 4.0f);
        g.setColour(juce::Colour(14, 9, 26));
        g.fillRect(bar.expanded(1.5f));
        g.setColour(kViolet.withAlpha(0.35f));
        g.drawRect(bar.expanded(1.5f), 1.0f);
        const int segs = 36;
        const float sw = bar.getWidth() / (float) segs;
        for (int i = 0; i < segs; ++i)
        {
            const float p0 = (float) i / (float) segs, p1 = (float) (i + 1) / (float) segs;
            bool lit;
            if (centred) lit = v01 >= 0.5f ? (p1 > 0.5f && p0 < v01) : (p0 < 0.5f && p1 > v01);
            else lit = p0 < v01;
            juce::Colour c = (centred && p1 <= 0.5f) ? kPink : kViolet.interpolatedWith(kPink, p0 * 0.7f);
            g.setColour(lit ? c : juce::Colour(34, 22, 60));
            g.fillRect(bar.getX() + (float) i * sw + 0.5f, bar.getY() + 1.0f, sw - 1.2f, bar.getHeight() - 2.0f);
        }
        if (centred)
        {
            g.setColour(kLight.withAlpha(0.7f));
            g.drawVerticalLine((int) bar.getCentreX(), bar.getY() - 2.0f, bar.getBottom() + 2.0f);
        }
    };
    row(meters.removeFromTop(24.0f), "WIDTH", juce::jlimit(0.0f, 1.0f, stWidth * 0.5f), false, juce::String((int) std::lround(stWidth * 100.0f)) + " %");
    row(meters.removeFromTop(24.0f), "CORRELATION", 0.5f + 0.5f * stCorr, true, juce::String(stCorr, 2));
}

void ScreenView::paintPitch(juce::Graphics& g, juce::Rectangle<float> a)
{
    // live values: the pitch offset already includes SCOOP and DRIFT
    const float st = proc.pitStNow.load();
    const float fm = proc.pitFormNow.load();
    const float ratioP = std::pow(2.0f, st / 12.0f), ratioF = std::pow(2.0f, fm / 12.0f);
    const bool active = std::abs(st) > 0.02f || std::abs(fm) > 0.02f;

    // ---------- top: harmonics (the comb) and the throat (the bell) ----------
    auto top = a.removeFromTop(a.getHeight() * 0.62f);
    a.removeFromTop(8.0f);
    g.setColour(juce::Colour(10, 6, 20));
    g.fillPath(chamfer(top, 6.0f));
    g.setColour(kViolet.withAlpha(0.35f));
    g.strokePath(chamfer(top.reduced(0.5f), 6.0f), juce::PathStrokeType(1.0f));
    auto plot = top.reduced(12.0f, 14.0f);
    drawGrid(g, plot, 10, 4);

    const float maxHz = 5000.0f;
    auto X = [&](float hz) { return plot.getX() + plot.getWidth() * juce::jlimit(0.0f, 1.0f, hz / maxHz); };
    // the throat: two humps (the vowel). grey = as it was, pink = where it is now
    auto bell = [](float hz, float s)
    {
        const float a1 = std::exp(-std::pow((hz - 800.0f * s) / (260.0f * s), 2.0f));
        const float a2 = 0.55f * std::exp(-std::pow((hz - 2300.0f * s) / (420.0f * s), 2.0f));
        const float a3 = 0.3f * std::exp(-std::pow((hz - 3600.0f * s) / (500.0f * s), 2.0f));
        return juce::jlimit(0.0f, 1.0f, a1 + a2 + a3 + 0.05f);
    };
    juce::Path bg, bn;
    const int steps = 120;
    for (int i = 0; i <= steps; ++i)
    {
        const float hz = maxHz * (float) i / (float) steps;
        const float x = X(hz);
        const float yg = plot.getBottom() - bell(hz, 1.0f) * plot.getHeight() * 0.9f;
        const float yn = plot.getBottom() - bell(hz, ratioF) * plot.getHeight() * 0.9f;
        if (i == 0) { bg.startNewSubPath(x, yg); bn.startNewSubPath(x, yn); }
        else { bg.lineTo(x, yg); bn.lineTo(x, yn); }
    }
    {
        juce::Path fill(bn);
        fill.lineTo(plot.getRight(), plot.getBottom());
        fill.lineTo(plot.getX(), plot.getBottom());
        fill.closeSubPath();
        g.setColour(kPink.withAlpha(0.10f));
        g.fillPath(fill);
    }
    g.setColour(kDim.withAlpha(0.55f));
    g.strokePath(bg, juce::PathStrokeType(1.0f));
    glowLine(g, bn, kPink, 1.6f);

    // the harmonics: grey ticks = the voice as it came in, violet bars = after the shift (they sit under the pink throat)
    const float f0 = 190.0f;
    for (int h = 1; h * f0 < maxHz; ++h)
    {
        const float hz0 = (float) h * f0;
        const float x0 = X(hz0);
        const float h0 = bell(hz0, 1.0f) * plot.getHeight() * 0.9f;
        g.setColour(kDim.withAlpha(0.38f));
        g.fillRect(x0 - 1.0f, plot.getBottom() - h0, 2.0f, h0);
        const float hz1 = hz0 * ratioP;
        if (hz1 < maxHz)
        {
            const float x1 = X(hz1);
            const float h1 = bell(hz1, ratioF) * plot.getHeight() * 0.9f;
            const float al = active ? 1.0f : 0.5f;
            g.setColour(kViolet.withAlpha(0.20f * al));
            g.fillRect(x1 - 3.0f, plot.getBottom() - h1, 6.0f, h1);
            g.setColour(kViolet.brighter(0.4f).withAlpha(0.95f * al));
            g.fillRect(x1 - 1.2f, plot.getBottom() - h1, 2.4f, h1);
            g.setColour(juce::Colours::white.withAlpha(0.7f * al));
            g.fillEllipse(x1 - 2.2f, plot.getBottom() - h1 - 2.2f, 4.4f, 4.4f);
        }
    }
    g.setFont(monoFont(9.0f, true));
    g.setColour(kDim);
    g.drawText("0", juce::Rectangle<int>((int) plot.getX(), (int) plot.getBottom() + 1, 20, 11), juce::Justification::left, false);
    g.drawText("5 kHz", juce::Rectangle<int>((int) plot.getRight() - 44, (int) plot.getBottom() + 1, 44, 11), juce::Justification::right, false);
    g.setColour(kPink.brighter(0.2f));
    g.drawText(juce::String(st >= 0.0f ? "+" : "") + juce::String(st, 1) + " st", juce::Rectangle<int>((int) plot.getX() + 4, (int) plot.getY() - 10, 70, 12), juce::Justification::left, false);
    g.drawText("THROAT " + juce::String(fm >= 0.0f ? "+" : "") + juce::String(fm, 1) + " st", juce::Rectangle<int>((int) plot.getRight() - 120, (int) plot.getY() - 10, 120, 12), juce::Justification::right, false);

    // ---------- bottom: pitch trail, 3 seconds ----------
    g.setColour(juce::Colour(10, 6, 20));
    g.fillPath(chamfer(a, 6.0f));
    g.setColour(kViolet.withAlpha(0.35f));
    g.strokePath(chamfer(a.reduced(0.5f), 6.0f), juce::PathStrokeType(1.0f));
    auto tr = a.reduced(12.0f, 10.0f);
    drawGrid(g, tr, 8, 4);
    const float cy = tr.getCentreY();
    g.setColour(kViolet.withAlpha(0.35f));
    g.drawHorizontalLine((int) cy, tr.getX(), tr.getRight());
    const int n = BaradProcessor::kHist;
    const int pos = proc.histPos.load();
    juce::Path trail;
    juce::Point<float> last;
    for (int i = 0; i < n; ++i)
    {
        const int idx = (pos + i) % n;
        const float v = juce::jlimit(-12.0f, 12.0f, proc.histPit[(size_t) idx].load());
        const float x = tr.getX() + tr.getWidth() * (float) i / (float) (n - 1);
        const float y = cy - v / 12.0f * tr.getHeight() * 0.5f;
        if (i == 0) trail.startNewSubPath(x, y); else trail.lineTo(x, y);
        last = { x, y };
        if (std::abs(v) > 0.05f)
        {
            g.setColour((v > 0.0f ? kViolet : kPink).withAlpha(0.16f));
            g.fillRect(x, std::min(y, cy), tr.getWidth() / (float) n + 0.5f, std::abs(y - cy));
        }
    }
    glowLine(g, trail, kViolet, 1.8f);
    g.setColour(juce::Colours::white);
    g.fillEllipse(last.x - 3.0f, last.y - 3.0f, 6.0f, 6.0f);
}

void ScreenView::paintSfx(juce::Graphics& g, juce::Rectangle<float> a)
{
    struct Lane { const char* name; float v; };
    const float speed = 0.25f + 2.2f * getP(pSpeed);
    const Lane lanes[6] = {
        { "DRIVE", getP(pDist) }, { "CRUSH", juce::jmax(getP(pBits), getP(pRate)) }, { "FLANGER", getP(pFlgMix) },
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
            const float drive = 1.0f + 60.0f * v * v, comp = 1.0f / (1.0f + v * 1.5f), blend = std::min(1.0f, v * 5.0f);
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
            const int hold = 1 + (int) (juce::jlimit(0.0f, 1.0f, getP(pRate) + 0.5f * getP(pBits)) * 7.0f);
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
    const float timeMs = getP(pDlyTime), fb = getP(pDlyFb), lofi = getP(pDlyLofi);
    const float lowHz = getP(pDlyLow), highHz = 1500.0f * std::pow(10.67f, getP(pDlyTone));
    const bool ping = getP(pPing) > 0.5f;

    auto lanes = a.removeFromTop(a.getHeight() * 0.42f);
    a.removeFromTop(6.0f);
    auto stairs = a.removeFromTop(a.getHeight() * 0.46f);
    a.removeFromTop(6.0f);
    auto filt = a;

    auto box = [&](juce::Rectangle<float> r)
    {
        g.setColour(juce::Colour(10, 6, 20));
        g.fillPath(chamfer(r, 6.0f));
        g.setColour(kViolet.withAlpha(0.35f));
        g.strokePath(chamfer(r.reduced(0.5f), 6.0f), juce::PathStrokeType(1.0f));
    };

    // LO-FI makes the pictures coarse as well: fewer steps, wider blocks
    const int blockCols = 1 + (int) (lofi * 5.0f);
    const float levels = 32.0f - 26.0f * lofi;
    auto crushV = [&](float v) { return lofi > 0.02f ? std::round(v * levels) / levels : v; };

    // ---------- 1. the two ears: what really comes out on the left and on the right (3 seconds) ----------
    box(lanes);
    {
        auto in = lanes.reduced(8.0f, 6.0f);
        in.removeFromLeft(14.0f);
        const int n = BaradProcessor::kHist;
        const int pos = proc.histPos.load();
        const float laneH = (in.getHeight() - 4.0f) * 0.5f;
        for (int ch = 0; ch < 2; ++ch)
        {
            auto lane = juce::Rectangle<float>(in.getX(), in.getY() + (float) ch * (laneH + 4.0f), in.getWidth(), laneH);
            g.setColour(juce::Colour(18, 11, 34));
            g.fillRect(lane);
            g.setFont(monoFont(10.0f, true));
            g.setColour(ch == 0 ? kViolet : kPink);
            g.drawText(ch == 0 ? "L" : "R", juce::Rectangle<int>((int) in.getX() - 14, (int) lane.getY(), 12, (int) laneH), juce::Justification::centred, false);
            const float bw = lane.getWidth() / (float) n;
            for (int i = 0; i < n; ++i)
            {
                const int c0 = (i / blockCols) * blockCols;
                const int idx = (pos + c0) % n;
                const float v = ch == 0 ? proc.histOutL[(size_t) idx].load() : proc.histOutR[(size_t) idx].load();
                const float h = crushV(std::pow(juce::jlimit(0.0f, 1.0f, v * 1.4f), 0.55f)) * laneH;
                if (h < 0.6f)
                    continue;
                const float age = (float) i / (float) n;
                const auto c = (ch == 0 ? kViolet : kPink).withAlpha(0.35f + 0.65f * age);
                g.setColour(c);
                g.fillRect(lane.getX() + (float) i * bw, lane.getBottom() - h, bw - 0.5f, h);
            }
            if (lofi > 0.05f)                                   // grain
            {
                g.setColour(kLight.withAlpha(0.10f + 0.2f * lofi));
                for (int k = 0; k < (int) (30.0f * lofi); ++k)
                    g.fillRect(lane.getX() + uiRng.nextFloat() * lane.getWidth(), lane.getY() + uiRng.nextFloat() * laneH, 1.5f, 1.5f);
            }
        }
        if (ping)
        {
            g.setFont(monoFont(9.0f, true));
            g.setColour(kLight.withAlpha(0.7f));
            g.drawText("PING-PONG", lanes.reduced(10.0f, 5.0f).toNearestInt(), juce::Justification::topRight, false);
        }
    }

    // ---------- 2. the echoes one after another: the first eight repeats, how loud each one is, and in which ear ----------
    box(stairs);
    {
        auto in = stairs.reduced(10.0f, 8.0f);
        auto labelR = in.removeFromBottom(12.0f);
        const int count = 8;
        const float cw = in.getWidth() / (float) count;
        for (int k = 0; k < count; ++k)
        {
            // ping-pong: left, right, left, right, each pair at one level. normal: both ears together, one level per repeat
            const float lvl = ping ? std::pow(fb, (float) (k / 2)) : std::pow(fb, (float) k);
            const float lv = crushV(lvl);
            const float bh = in.getHeight() * lv;
            const float x0 = in.getX() + (float) k * cw;
            const juce::Colour cc = kViolet.interpolatedWith(kPink, (float) k / 7.0f);
            if (ping)
            {
                const bool left = (k % 2 == 0);
                auto bar = juce::Rectangle<float>(x0 + cw * 0.18f, in.getBottom() - bh, cw * 0.64f, bh);
                g.setColour(cc.withAlpha(0.30f));
                g.fillRect(bar.expanded(1.5f));
                g.setColour(cc);
                g.fillRect(bar);
                g.setColour(juce::Colours::white.withAlpha(0.8f));
                g.setFont(monoFont(8.0f, true));
                g.drawText(left ? "L" : "R", juce::Rectangle<int>((int) x0, (int) (in.getBottom() - bh) - 11, (int) cw, 10), juce::Justification::centred, false);
            }
            else
            {
                for (int s = 0; s < 2; ++s)
                {
                    auto bar = juce::Rectangle<float>(x0 + cw * (0.10f + 0.43f * (float) s), in.getBottom() - bh, cw * 0.37f, bh);
                    g.setColour((s == 0 ? kViolet : kPink).interpolatedWith(cc, 0.4f));
                    g.fillRect(bar);
                }
            }
        }
        g.setFont(monoFont(9.0f, true));
        g.setColour(kDim);
        g.drawText(juce::String((int) timeMs) + " ms  per repeat", labelR.toNearestInt(), juce::Justification::centredLeft, false);
        g.drawText(juce::String((int) std::lround(fb * 100.0f)) + " %", labelR.toNearestInt(), juce::Justification::centredRight, false);
    }

    // ---------- 3. what the repeats are made of: LOW CUT and TONE shape every repeat ----------
    box(filt);
    {
        auto in = filt.reduced(10.0f, 8.0f);
        auto foot = in.removeFromBottom(12.0f);
        auto plot = in;
        auto fx = [&](float f) { return plot.getX() + plot.getWidth() * std::log(f / 20.0f) / std::log(1000.0f); };
        auto yOf = [&](float db) { return plot.getBottom() - plot.getHeight() * juce::jlimit(0.0f, 1.0f, (db + 42.0f) / 45.0f); };
        g.setColour(kViolet.withAlpha(0.12f));
        for (float f : { 100.0f, 1000.0f, 10000.0f })
            g.drawVerticalLine((int) fx(f), plot.getY(), plot.getBottom());
        const int cols = lofi > 0.02f ? 60 - (int) (lofi * 44.0f) : 160;
        juce::Path area;
        area.startNewSubPath(plot.getX(), plot.getBottom());
        for (int i = 0; i <= cols; ++i)
        {
            const float tt = (float) (i - (lofi > 0.02f ? 0 : 0)) / (float) cols;
            const float f = 20.0f * std::pow(1000.0f, tt);
            const float hp = 1.0f / (1.0f + std::pow(lowHz / f, 8.0f));
            const float lp = 1.0f / (1.0f + std::pow(f / highHz, 4.0f));
            const float db = 10.0f * std::log10(hp * lp + 1.0e-6f);
            const float x = plot.getX() + plot.getWidth() * tt;
            float y = yOf(db);
            if (lofi > 0.02f)
                y = plot.getBottom() - std::round((plot.getBottom() - y) / (plot.getHeight() * (0.04f + 0.06f * lofi))) * plot.getHeight() * (0.04f + 0.06f * lofi);
            if (lofi > 0.02f && i > 0)
                area.lineTo(x, area.getCurrentPosition().y);
            area.lineTo(x, y);
        }
        area.lineTo(plot.getRight(), plot.getBottom());
        area.closeSubPath();
        g.setGradientFill(juce::ColourGradient(kViolet.withAlpha(0.65f), 0.0f, plot.getY(), kViolet.withAlpha(0.08f), 0.0f, plot.getBottom(), false));
        g.fillPath(area);
        g.setColour(kPink.withAlpha(0.9f));
        g.strokePath(area, juce::PathStrokeType(1.4f));
        // the two cut points
        for (int k = 0; k < 2; ++k)
        {
            const float f = k == 0 ? lowHz : highHz;
            g.setColour(kLight.withAlpha(0.85f));
            g.fillRect(fx(juce::jlimit(20.0f, 20000.0f, f)) - 0.75f, plot.getY(), 1.5f, plot.getHeight());
        }
        g.setFont(monoFont(9.0f, true));
        g.setColour(kDim);
        g.drawText("LOW CUT  " + juce::String((int) lowHz) + " Hz", foot.toNearestInt(), juce::Justification::centredLeft, false);
        g.drawText("TONE  " + juce::String(highHz / 1000.0f, 1) + " kHz", foot.toNearestInt(), juce::Justification::centredRight, false);
        if (lofi > 0.02f)
        {
            g.setColour(kPink);
            g.drawText("LO-FI  " + juce::String((int) std::lround(lofi * 100.0f)) + " %", foot.toNearestInt(), juce::Justification::centred, false);
        }
    }
}

void ScreenView::paintVerb(juce::Graphics& g, juce::Rectangle<float> a)
{
    const float decay = getP(pVerbDecay), size = getP(pVerbSize), space = getP(pVerbBloom);
    const float preS = getP(pVerbPre) * 0.001f, tone = getP(pVerbMetal), lowHz = getP(pVerbLow), mix = getP(pVerbMix);
    const float tail = 0.4f + decay * 0.45f;

    auto field = a.removeFromTop(a.getHeight() * 0.66f);
    a.removeFromTop(6.0f);
    auto lower = a;
    g.setColour(juce::Colour(6, 4, 14));
    g.fillPath(chamfer(field, 6.0f));
    g.saveState();
    g.reduceClipRegion(field.toNearestInt());

    const float cx = field.getCentreX(), cy = field.getCentreY();
    const float maxR = std::max(field.getWidth(), field.getHeight()) * 0.62f;
    const juce::Colour warm = kViolet, cold(120, 175, 255);
    const juce::Colour hue = warm.interpolatedWith(cold, tone);

    // SPACE: slow soft clouds drifting through the field (more space = more of them)
    for (int i = 0; i < 4; ++i)
    {
        const float k = (float) i;
        const float px = cx + std::sin(uiTime * (0.11f + 0.03f * k) + k * 2.0f) * field.getWidth() * 0.32f;
        const float py = cy + std::cos(uiTime * (0.09f + 0.02f * k) + k * 1.3f) * field.getHeight() * 0.28f;
        const float rr = 60.0f + 40.0f * space + 14.0f * k;
        g.setGradientFill(juce::ColourGradient(hue.withAlpha(0.05f + 0.22f * space), px, py, juce::Colours::transparentBlack, px + rr, py, true));
        g.fillEllipse(px - rr, py - rr, rr * 2.0f, rr * 2.0f);
    }

    // the wave fronts (one for every word that you sing). They start after the PRE-DELAY and grow with SIZE.
    struct Ring { float r, alpha; };
    std::vector<Ring> rings;
    for (const auto& h : hits)
    {
        const float age = uiTime - h.born - preS;
        if (age < 0.0f)
            continue;
        const float alpha = h.strength * std::exp(-age / tail);
        if (alpha < 0.012f)
            continue;
        const float r = 10.0f + age * maxR * 0.24f * (0.5f + size);
        if (r > maxR * 1.6f)
            continue;
        rings.push_back({ r, alpha });
        for (int k = 0; k < 2; ++k)
        {
            const float rr = r * (k == 0 ? 1.0f : 0.8f);
            g.setColour(hue.interpolatedWith(juce::Colour(90, 120, 255), juce::jmin(1.0f, age / 4.0f)).withAlpha(alpha * (k == 0 ? 0.9f : 0.35f)));
            g.drawEllipse(cx - rr, cy - rr, rr * 2.0f, rr * 2.0f, k == 0 ? 2.2f : 1.2f);
        }
        // early reflections: three quick small rings right after the wave starts
        for (int e = 0; e < 3; ++e)
        {
            const float ea = age - (0.018f + 0.022f * (float) e);
            if (ea > 0.0f && ea < 0.35f)
            {
                const float er = 6.0f + ea * 220.0f * (0.5f + size);
                g.setColour(kLight.withAlpha(0.45f * h.strength * (1.0f - ea / 0.35f)));
                g.drawEllipse(cx - er, cy - er, er * 2.0f, er * 2.0f, 1.0f);
            }
        }
    }

    // the stars: always there, and every wave front that passes makes them flare up
    for (int i = 0; i < 150; ++i)
    {
        const float r1 = std::fmod((float) i * 0.6180339f, 1.0f);
        const float r2 = std::fmod((float) i * 0.7548776f + 0.3f, 1.0f);
        const float r3 = std::fmod((float) i * 0.5698403f + 0.7f, 1.0f);
        const float x = field.getX() + r1 * field.getWidth();
        float y = field.getY() + r2 * field.getHeight() - std::fmod(uiTime * (1.5f + 8.0f * space) * (0.3f + r3), field.getHeight());
        if (y < field.getY()) y += field.getHeight();
        const float dist = std::hypot(x - cx, y - cy);
        float boost = 0.0f;
        for (const auto& rg : rings)
            boost += rg.alpha * std::exp(-std::pow((dist - rg.r) / 16.0f, 2.0f));
        boost = juce::jmin(1.0f, boost);
        const float tw = 0.5f + 0.5f * std::sin(uiTime * (0.6f + r3 * 1.8f) + r1 * 20.0f);
        const float br = juce::jmin(1.0f, 0.30f + 0.28f * tw + 0.9f * boost);
        const float s = 0.8f + 1.4f * r3 + 2.2f * boost;
        g.setColour(juce::Colour(200, 190, 255).interpolatedWith(cold, 0.4f * tone).withAlpha(br));
        g.fillEllipse(x - s, y - s, s * 2.0f, s * 2.0f);
        if (boost > 0.12f || br > 0.62f)
        {
            g.setColour(hue.withAlpha(0.30f * br));
            g.fillEllipse(x - s * 3.2f, y - s * 3.2f, s * 6.4f, s * 6.4f);
            if (boost > 0.35f)
            {
                g.setColour(juce::Colours::white.withAlpha(0.6f * boost));
                g.drawLine(x - s * 4.0f, y, x + s * 4.0f, y, 0.8f);
                g.drawLine(x, y - s * 4.0f, x, y + s * 4.0f, 0.8f);
            }
        }
    }

    // sparks flying out of every hit
    for (const auto& s : glints)
    {
        const float k = juce::jlimit(0.0f, 1.0f, s.life / s.maxLife);
        g.setColour(juce::Colours::white.withAlpha(0.8f * k));
        g.fillEllipse(cx + s.x - s.size, cy + s.y - s.size, s.size * 2.0f, s.size * 2.0f);
        g.setColour(hue.withAlpha(0.5f * k));
        g.drawLine(cx + s.x, cy + s.y, cx + s.x - s.vx * 0.05f, cy + s.y - s.vy * 0.05f, 1.2f);
    }
    g.setColour(hue.withAlpha(0.5f));
    g.fillEllipse(cx - 4.0f, cy - 4.0f, 8.0f, 8.0f);
    g.restoreState();
    g.setColour(kViolet.withAlpha(0.35f));
    g.strokePath(chamfer(field.reduced(0.5f), 6.0f), juce::PathStrokeType(1.0f));

    // ---------- lower left: how the tail dies away (DECAY) and when it starts (PRE-DELAY) ----------
    auto lowL = lower.removeFromLeft(lower.getWidth() * 0.5f - 3.0f);
    lower.removeFromLeft(6.0f);
    auto lowR = lower;
    for (auto r : { lowL, lowR })
    {
        g.setColour(juce::Colour(10, 6, 20));
        g.fillPath(chamfer(r, 5.0f));
        g.setColour(kViolet.withAlpha(0.35f));
        g.strokePath(chamfer(r.reduced(0.5f), 5.0f), juce::PathStrokeType(1.0f));
    }
    {
        auto in = lowL.reduced(8.0f, 6.0f);
        auto foot = in.removeFromBottom(11.0f);
        const float span = juce::jmax(0.8f, decay * 1.05f + preS);
        auto X = [&](float t) { return in.getX() + in.getWidth() * t / span; };
        juce::Path p;
        p.startNewSubPath(in.getX(), in.getBottom());
        p.lineTo(X(preS), in.getBottom());
        for (int i = 0; i <= 80; ++i)
        {
            const float t = preS + (span - preS) * (float) i / 80.0f;
            const float amp = std::exp(-6.9f * (t - preS) / juce::jmax(0.2f, decay));
            p.lineTo(X(t), in.getBottom() - in.getHeight() * amp * 0.92f);
        }
        p.lineTo(in.getRight(), in.getBottom());
        p.closeSubPath();
        g.setGradientFill(juce::ColourGradient(hue.withAlpha(0.7f), 0.0f, in.getY(), hue.withAlpha(0.06f), 0.0f, in.getBottom(), false));
        g.fillPath(p);
        g.setColour(kPink.withAlpha(0.9f));
        g.strokePath(p, juce::PathStrokeType(1.3f));
        for (int e = 0; e < 4; ++e)                                    // the first echoes of the room
        {
            const float tx = X(preS + 0.012f + 0.017f * (float) e);
            g.setColour(kLight.withAlpha(0.7f - 0.12f * (float) e));
            g.fillRect(tx - 0.8f, in.getBottom() - in.getHeight() * (0.55f - 0.1f * (float) e), 1.6f, in.getHeight() * (0.55f - 0.1f * (float) e));
        }
        // a dot that runs along the curve while a word is ringing out
        for (const auto& h : hits)
        {
            const float age = uiTime - h.born;
            if (age > 0.0f && age < span)
            {
                const float amp = age < preS ? 0.0f : std::exp(-6.9f * (age - preS) / juce::jmax(0.2f, decay));
                g.setColour(juce::Colours::white.withAlpha(0.9f * (1.0f - age / span)));
                g.fillEllipse(X(age) - 2.5f, in.getBottom() - in.getHeight() * amp * 0.92f - 2.5f, 5.0f, 5.0f);
            }
        }
        g.setFont(monoFont(9.0f, true));
        g.setColour(kDim);
        g.drawText("PRE " + juce::String((int) std::lround(preS * 1000.0f)) + " ms", foot.toNearestInt(), juce::Justification::centredLeft, false);
        g.drawText(juce::String(decay, 1) + " s", foot.toNearestInt(), juce::Justification::centredRight, false);
    }

    // ---------- lower right: the colour of the tail (LOW CUT removes the bass, TONE opens the top) ----------
    {
        auto in = lowR.reduced(8.0f, 6.0f);
        auto foot = in.removeFromBottom(11.0f);
        float pulse = 0.0f;
        for (const auto& h : hits)
        {
            const float age = uiTime - h.born;
            pulse = juce::jmax(pulse, h.strength * std::exp(-juce::jmax(0.0f, age - preS) / tail));
        }
        const int bars = 28;
        const float bwid = in.getWidth() / (float) bars;
        for (int i = 0; i < bars; ++i)
        {
            const float t = (float) i / (float) (bars - 1);
            const float f = 40.0f * std::pow(400.0f, t);
            const float hp = 1.0f / (1.0f + std::pow(lowHz / f, 4.0f));
            const float top = 0.25f + 0.75f * tone;
            const float tilt = f > 3000.0f ? std::pow(top, std::log(f / 3000.0f) / std::log(5.0f)) : 1.0f;
            const float shimmer = 0.80f + 0.20f * std::sin(uiTime * (2.0f + 0.4f * (float) i) + (float) i);
            const float h = juce::jlimit(0.03f, 1.0f, 0.95f * hp * tilt * (0.40f + 0.60f * pulse) * shimmer + 0.04f);
            const float bh = in.getHeight() * h;
            g.setColour(hue.interpolatedWith(kPink, t * 0.6f).withAlpha(0.35f + 0.5f * hp));
            g.fillRect(in.getX() + (float) i * bwid + 0.8f, in.getBottom() - bh, bwid - 1.6f, bh);
        }
        g.setFont(monoFont(9.0f, true));
        g.setColour(kDim);
        g.drawText("LOW CUT " + juce::String((int) lowHz) + " Hz", foot.toNearestInt(), juce::Justification::centredLeft, false);
        g.drawText("TONE " + juce::String((int) std::lround(tone * 100.0f)) + " %", foot.toNearestInt(), juce::Justification::centredRight, false);
    }
    juce::ignoreUnused(mix);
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
    const float thrKnob = getP(pLimGain);
    const float ceilDb = getP(pLimCeil);
    const float thrDb = proc.limThrDb.load();     // where the limiter starts to act, measured on the voice before the limiter

    auto info = a.removeFromBottom(44.0f);
    a.removeFromBottom(6.0f);
    auto plotBox = a;

    g.setColour(juce::Colour(10, 6, 20));
    g.fillPath(chamfer(plotBox, 6.0f));
    g.setColour(kViolet.withAlpha(0.35f));
    g.strokePath(chamfer(plotBox.reduced(0.5f), 6.0f), juce::PathStrokeType(1.0f));

    auto plot = plotBox.reduced(12.0f, 14.0f);
    plot.removeFromRight(24.0f);
    const float lo = -48.0f;
    auto yOf = [&](float db) { return plot.getBottom() - plot.getHeight() * juce::jlimit(0.0f, 1.0f, (db - lo) / (0.0f - lo)); };
    drawGrid(g, plot, 8, 4);
    g.setFont(monoFont(8.0f));
    g.setColour(kDim);
    for (int d = 0; d >= -48; d -= 12)
        g.drawText(juce::String(d), juce::Rectangle<int>((int) plot.getRight() + 3, (int) yOf((float) d) - 5, 22, 10), juce::Justification::centredLeft, false);

    const int n = BaradProcessor::kHist;
    const int pos = proc.histPos.load();
    const float bw = plot.getWidth() / (float) n;
    const float thrY = yOf(thrDb);
    for (int i = 0; i < n; ++i)
    {
        const int idx = (pos + i) % n;
        const float inLin = proc.histLimIn[(size_t) idx].load();
        const float inDb = 20.0f * std::log10(std::max(inLin, 1.0e-5f));
        const float gr = 20.0f * std::log10(std::max(proc.histLimGR[(size_t) idx].load(), 1.0e-4f));     // <= 0
        const float x = plot.getX() + (float) i * bw;
        const float y = yOf(inDb);
        if (y < plot.getBottom() - 0.5f)
        {
            // everything under the threshold stays as it is (violet); the part above is what the limiter works on (pink)
            g.setColour(kViolet.withAlpha(0.55f));
            g.fillRect(x, juce::jmax(y, thrY), bw - 0.6f, plot.getBottom() - juce::jmax(y, thrY));
            if (y < thrY)
            {
                g.setColour(kPink.withAlpha(0.95f));
                g.fillRect(x, y, bw - 0.6f, thrY - y);
            }
        }
        if (gr < -0.2f)
        {
            const float h = juce::jlimit(0.0f, 1.0f, -gr / 12.0f) * plot.getHeight() * 0.5f;
            g.setColour(juce::Colour(255, 205, 240).withAlpha(0.55f));
            g.fillRect(x, plot.getY(), bw - 0.6f, h);
        }
    }

    const float dash[2] = { 5.0f, 4.0f };
    g.setColour(kPink);
    g.drawDashedLine(juce::Line<float>(plot.getX(), thrY, plot.getRight(), thrY), dash, 2, 1.5f);
    g.setFont(monoFont(9.0f, true));
    g.drawText("THRESHOLD", plot.withHeight(12.0f).withY(thrY - 13.0f).toNearestInt(), juce::Justification::centredLeft, false);
    g.setColour(kLight.withAlpha(0.8f));
    g.drawHorizontalLine((int) yOf(ceilDb), plot.getX(), plot.getRight());
    g.drawText("CEILING", plot.withHeight(12.0f).withY(yOf(ceilDb) + 2.0f).toNearestInt(), juce::Justification::centredLeft, false);

    // readouts
    auto cell = [&](juce::Rectangle<float> r, const juce::String& name, const juce::String& value, bool hot)
    {
        g.setColour(juce::Colour(10, 6, 20));
        g.fillPath(chamfer(r, 5.0f));
        g.setColour(kViolet.withAlpha(0.35f));
        g.strokePath(chamfer(r.reduced(0.5f), 5.0f), juce::PathStrokeType(1.0f));
        g.setFont(monoFont(8.0f, true));
        g.setColour(kDim);
        g.drawText(name, r.reduced(8.0f, 3.0f).withHeight(11.0f).toNearestInt(), juce::Justification::centredLeft, false);
        g.setFont(monoFont(16.0f, true));
        g.setColour(hot ? kPink : kLight);
        g.drawText(value, r.reduced(8.0f, 0.0f).withTrimmedTop(12.0f).toNearestInt(), juce::Justification::centredLeft, false);
    };
    const float w3 = (info.getWidth() - 12.0f) / 3.0f;
    cell(info.removeFromLeft(w3), "THRESHOLD", juce::String(thrKnob, 1) + " dB", false);
    info.removeFromLeft(6.0f);
    cell(info.removeFromLeft(w3), "CEILING", juce::String(ceilDb, 1) + " dB", false);
    info.removeFromLeft(6.0f);
    cell(info, "REDUCTION", juce::String(uiLim, 1) + " dB", uiLim < -0.3f);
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
// =============================================================================
// Meter module (rack meters under the knobs)
// =============================================================================
void MeterModule::setPage(int pg)
{
    page = pg;
    repaint();
}

int MeterModule::rowCount() const
{
    switch (page)
    {
        case PgHome: case PgGate: case PgDess: case PgDouble: case PgChorus: case PgDelay: case PgGhost: return 2;
        case PgComp: case PgSat: case PgLimit: return 3;
        default: return 0;
    }
}

int MeterModule::wantedHeight() const { return rowCount() > 0 ? 28 + rowCount() * 34 : 0; }

void MeterModule::tick()
{
    if (rowCount() == 0)
        return;
    auto up = [](float& s, float v) { s = v > s ? v : s * 0.86f + v * 0.14f; };
    up(inS, proc.inPeak.load());
    up(outS[0], proc.outPeak[0].load());
    up(outS[1], proc.outPeak[1].load());

    float gr = 0.0f;
    if (page == PgComp) gr = -proc.compGR.load();
    else if (page == PgDess) gr = -proc.dessGR.load();
    else if (page == PgLimit) gr = -proc.limGR.load();
    grS = gr > grS ? gr : grS * 0.9f + gr * 0.1f;
    for (int b = 0; b < 3; ++b)
        lift[b] = lift[b] * 0.8f + proc.satLift[b].load() * 0.2f;

    // peak hold markers: slot 0 = main row, slot 1 = second, slot 2 = third
    const float cur[3] = { page == PgComp || page == PgDess || page == PgLimit ? grS : std::max(outS[0], outS[1]), inS, std::max(outS[0], outS[1]) };
    for (int i = 0; i < 3; ++i)
    {
        if (cur[i] > hold[i]) { hold[i] = cur[i]; holdT[i] = 45; }
        else if (--holdT[i] < 0) hold[i] = std::max(0.0f, hold[i] * 0.93f);
    }

    if (page == PgGate)
    {
        float thrDb = -45.0f;
        if (auto* r = proc.apvts.getRawParameterValue(paramDefs()[pGateThr].id))
            thrDb = r->load();
        gateOpen = 20.0f * std::log10(std::max(inS, 1.0e-5f)) > thrDb;
    }
    repaint();
}

void MeterModule::buildRows(std::vector<Row>& rows) const
{
    auto dbText = [](float lin) { return juce::String(20.0f * std::log10(std::max(lin, 1.0e-5f)), 1) + " dB"; };
    auto levelRow = [&](const juce::String& n, float lin, float holdLin)
    {
        Row r; r.name = n; r.v = lvl(lin); r.hold = lvl(holdLin);
        r.text = lin < 1.0e-4f ? juce::String("-inf") : dbText(lin);
        return r;
    };
    const float outMax = std::max(outS[0], outS[1]);

    switch (page)
    {
        case PgComp:
        {
            Row r; r.name = "REDUCTION"; r.scale = 1; r.pink = true;
            r.v = juce::jlimit(0.0f, 1.0f, grS / 24.0f); r.hold = juce::jlimit(0.0f, 1.0f, hold[0] / 24.0f);
            r.text = "-" + juce::String(grS, 1) + " dB";
            rows.push_back(r);
            rows.push_back(levelRow("IN", inS, hold[1]));
            rows.push_back(levelRow("OUT", outMax, hold[2]));
            break;
        }
        case PgDess:
        case PgLimit:
        {
            Row r; r.name = "REDUCTION"; r.scale = 2; r.pink = true;
            r.v = juce::jlimit(0.0f, 1.0f, grS / 12.0f); r.hold = juce::jlimit(0.0f, 1.0f, hold[0] / 12.0f);
            r.text = "-" + juce::String(grS, 1) + " dB";
            rows.push_back(r);
            rows.push_back(levelRow(page == PgLimit ? "OUT" : "IN", page == PgLimit ? outMax : inS, page == PgLimit ? hold[2] : hold[1]));
            if (page == PgLimit)
                rows.push_back(levelRow("IN", inS, hold[1]));
            break;
        }
        case PgSat:
        {
            const char* names[3] = { "BODY", "PRESENCE", "AIR" };
            for (int b = 0; b < 3; ++b)
            {
                Row r; r.name = names[b]; r.scale = 3; r.v = juce::jlimit(0.0f, 1.0f, lift[b] / 9.0f);
                r.text = "+" + juce::String(lift[b], 1) + " dB";
                rows.push_back(r);
            }
            break;
        }
        case PgGate:
        {
            Row r = levelRow("INPUT", inS, hold[1]);
            if (auto* v = proc.apvts.getRawParameterValue(paramDefs()[pGateThr].id))
                r.marker = juce::jlimit(0.0f, 1.0f, (v->load() + 60.0f) / 60.0f);
            rows.push_back(r);
            rows.push_back(levelRow("OUT", outMax, hold[2]));
            break;
        }
        case PgDouble: case PgChorus: case PgDelay:
            rows.push_back(levelRow("OUT L", outS[0], hold[2]));
            rows.push_back(levelRow("OUT R", outS[1], hold[2]));
            break;
        default:
            rows.push_back(levelRow("IN", inS, hold[1]));
            rows.push_back(levelRow("OUT", outMax, hold[2]));
            break;
    }
}

void MeterModule::paint(juce::Graphics& g)
{
    if (rowCount() == 0)
        return;
    auto r = getLocalBounds().toFloat();
    drawHullPanel(g, r, 5.0f);

    static const char* titles[NumPages] = { "LEVELS", "", "", "INPUT  /  GATE", "", "COMPRESSOR METER", "BAND LIFT", "DE-ESSER METER",
                                            "OUTPUT", "OUTPUT", "OUTPUT", "", "LEVELS", "LIMITER METER", "" };
    auto in = r.reduced(10.0f, 6.0f);
    g.setFont(monoFont(9.0f, true));
    g.setColour(kDim);
    g.drawText(titles[page], in.removeFromTop(14.0f).toNearestInt(), juce::Justification::centredLeft, false);
    if (page == PgGate)
    {
        g.setColour(gateOpen ? kPink : kDim);
        g.drawText(gateOpen ? "GATE  OPEN" : "GATE  CLOSED", in.withHeight(14.0f).toNearestInt(), juce::Justification::centredRight, false);
    }

    std::vector<Row> rows;
    buildRows(rows);
    const float rowH = 34.0f;
    for (const auto& row : rows)
    {
        auto line = in.removeFromTop(rowH);
        g.setFont(monoFont(9.0f, true));
        g.setColour(kDim.brighter(0.3f));
        g.drawText(row.name, line.removeFromLeft(62.0f).withHeight(15.0f).toNearestInt(), juce::Justification::centredLeft, false);
        auto val = line.removeFromRight(66.0f).withHeight(15.0f);
        g.setFont(monoFont(11.0f, true));
        g.setColour(kLight);
        g.drawText(row.text, val.toNearestInt(), juce::Justification::centredRight, false);

        auto bar = line.withHeight(14.0f).reduced(0.0f, 0.0f);
        bar.removeFromRight(8.0f);
        g.setColour(juce::Colour(14, 9, 26));
        g.fillRect(bar.expanded(1.5f));
        g.setColour(kViolet.withAlpha(0.35f));
        g.drawRect(bar.expanded(1.5f), 1.0f);
        const int n = 40;
        const float segW = bar.getWidth() / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) i / (float) n;
            const bool lit = t < row.v;
            juce::Colour c;
            if (row.pink)         c = kViolet.interpolatedWith(kPink, t);
            else if (t < 0.70f)   c = kViolet;
            else if (t < 0.90f)   c = kPink;
            else                  c = juce::Colour(255, 205, 240);
            g.setColour(lit ? c : juce::Colour(34, 22, 60));
            g.fillRect(bar.getX() + (float) i * segW + 0.5f, bar.getY() + 2.0f, segW - 1.2f, bar.getHeight() - 4.0f);
        }
        if (row.hold > 0.01f)
        {
            g.setColour(juce::Colours::white.withAlpha(0.85f));
            g.fillRect(bar.getX() + juce::jmin(row.hold, 0.999f) * bar.getWidth() - 1.0f, bar.getY() + 1.0f, 2.0f, bar.getHeight() - 2.0f);
        }
        if (row.marker >= 0.0f)
        {
            const float mx = bar.getX() + row.marker * bar.getWidth();
            g.setColour(kPink);
            g.drawLine(mx, bar.getY() - 2.0f, mx, bar.getBottom() + 2.0f, 1.5f);
        }

        // dB scale under the bar
        std::vector<std::pair<float, juce::String>> ticks;
        if (row.scale == 0)      for (int d : { -60, -48, -36, -24, -12, -6, 0 }) ticks.push_back({ (float) (d + 60) / 60.0f, juce::String(d) });
        else if (row.scale == 1) for (int d : { 0, 3, 6, 9, 12, 18, 24 }) ticks.push_back({ (float) d / 24.0f, d == 0 ? juce::String("0") : "-" + juce::String(d) });
        else if (row.scale == 2) for (int d : { 0, 3, 6, 9, 12 }) ticks.push_back({ (float) d / 12.0f, d == 0 ? juce::String("0") : "-" + juce::String(d) });
        else                     for (int d : { 0, 3, 6, 9 }) ticks.push_back({ (float) d / 9.0f, "+" + juce::String(d) });
        g.setFont(monoFont(7.5f));
        for (const auto& tk : ticks)
        {
            const float tx = bar.getX() + tk.first * bar.getWidth();
            g.setColour(kLight.withAlpha(0.55f));
            g.drawLine(tx, bar.getBottom() + 2.0f, tx, bar.getBottom() + 5.0f, 1.0f);
            g.setColour(kDim);
            g.drawText(tk.second, juce::Rectangle<float>(tx - 14.0f, bar.getBottom() + 6.0f, 28.0f, 10.0f).toNearestInt(),
                       juce::Justification::centred, false);
        }
    }
}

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
        static const int onParam[NumPages] = { -1, pOnTune, pOnPitch, pOnGate, pOnEq, pOnComp, pOnSat, pOnDess, pOnDouble,
                                               pOnChorus, pOnDelay, pOnVerb, pOnGhost, pOnLimit, pOnSfx };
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

    liveBtn = std::make_unique<juce::ToggleButton>("LIVE REC");
    liveAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.apvts, paramDefs()[pLive].id, *liveBtn);
    addAndMakeVisible(*liveBtn);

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

    for (auto& sp : sparks)
        sp = { 10.0f + hdrRng.nextFloat() * 920.0f, hdrRng.nextFloat() * 64.0f,
               0.15f + hdrRng.nextFloat() * 0.4f, 1.0f + hdrRng.nextFloat() * 2.2f, hdrRng.nextFloat() * 6.28f };

    addAndMakeVisible(screen);
    addChildComponent(meters);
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
    if (listenBtn) listenBtn->setVisible(false);
    if (pingBtn) pingBtn->setVisible(false);
    for (auto& b : keyBtns) b->setVisible(false);
    for (auto& b : scaleBtns) b->setVisible(false);
    meters.setPage(page);
    meters.setVisible(false);

    const juce::Rectangle<int> panel(552, 108, 372, 392);
    const juce::Rectangle<int> content(panel.getX() + 16, panel.getY() + 52, panel.getWidth() - 32, panel.getHeight() - 52 - 16);   // 340 x 324
    const int top = content.getY();

    // small knobs in the strip below the two big panels
    {
        const auto& sec = secondaryKnobs(page);
        const int n2 = (int) sec.size();
        const int startX = 10 + (920 - n2 * 230) / 2;
        for (int i = 0; i < n2; ++i)
        {
            auto* k = knobs[(size_t) sec[(size_t) i]].get();
            k->setCompact(true);
            k->setBounds(startX + i * 230 + 16, 513, 200, 58);
            k->setVisible(true);
        }
    }

    if (page == PgTune)
    {
        const auto& tk = pageKnobs(PgTune);
        for (int i = 0; i < 2; ++i)
        {
            auto* k = knobs[(size_t) tk[(size_t) i]].get();
            k->setBounds(content.getX() + i * 170 + 3, top, 164, 140);
            k->setVisible(true);
        }
        for (int i = 0; i < 12; ++i)
        {
            keyBtns[(size_t) i]->setBounds(content.getX() + 1 + (i % 6) * 57, top + 158 + (i / 6) * 32, 55, 28);
            keyBtns[(size_t) i]->setVisible(true);
        }
        for (int i = 0; i < 7; ++i)
        {
            scaleBtns[(size_t) i]->setBounds(content.getX() + 1 + (i % 4) * 85, top + 244 + (i / 4) * 32, 83, 28);
            scaleBtns[(size_t) i]->setVisible(true);
        }
        return;
    }

    const auto& ids = pageKnobs(page);
    const int n = (int) ids.size();
    const int cols = n >= 7 ? 4 : (n == 4 ? 2 : (n >= 3 ? 3 : juce::jmax(1, n))), cw = content.getWidth() / cols;
    const int rows = (n + cols - 1) / cols;
    const bool hasBtn = (page == PgDelay && pingBtn) || (page == PgDess && listenBtn);
    const int modH = meters.wantedHeight();
    const int knobArea = content.getHeight() - (modH > 0 ? modH + 8 : 0) - (hasBtn ? 44 : 0);
    const int ch = knobArea / rows;
    for (int i = 0; i < n; ++i)
    {
        auto* k = knobs[(size_t) ids[(size_t) i]].get();
        k->setBounds(content.getX() + (i % cols) * cw + 4, top + (i / cols) * ch, cw - 8, ch - 4);
        k->setVisible(true);
    }

    int y = top + knobArea;
    if (hasBtn)
    {
        auto* btn = page == PgDelay ? pingBtn.get() : listenBtn.get();
        btn->setBounds(content.getX() + 50, y + 4, content.getWidth() - 100, 36);
        btn->setVisible(true);
        y += 44;
    }
    if (modH > 0)
    {
        meters.setBounds(content.getX(), y + 8, content.getWidth(), modH);
        meters.setVisible(true);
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
    if (meters.isVisible())
        meters.tick();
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
    drawHullPanel(g, juce::Rectangle<float>(552.0f, 108.0f, 372.0f, 392.0f), 13.0f, "MK-I  //  VOCAL CHAIN");

    // syrup bar frame
    drawHullPanel(g, trough(), 6.0f);

    // tab strip
    drawHullPanel(g, juce::Rectangle<float>(10.0f, 60.0f, (float) getWidth() - 20.0f, 46.0f), 3.0f);

    // small brand plate at the right end of the header
    {
        const juce::Rectangle<float> pl(836.0f, 12.0f, 88.0f, 40.0f);
        drawHullPanel(g, pl, 4.0f);
        g.setFont(monoFont(10.0f, true));
        g.setColour(kLight);
        g.drawText("BARADDUR", pl.withTrimmedTop(6.0f).removeFromTop(14.0f).toNearestInt(), juce::Justification::centred, false);
        g.setFont(monoFont(8.0f, true));
        g.setColour(kDim);
        g.drawText("AUDIO  //  MK-I", pl.withTrimmedTop(20.0f).removeFromTop(12.0f).toNearestInt(), juce::Justification::centred, false);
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

    drawOuterHull(g, getWidth(), getHeight());

    // the strip for the small knobs is drawn only on the pages that have small knobs
    stripImg = juce::Image(juce::Image::ARGB, (int) (920 * sc), (int) (68 * sc), true);
    {
        juce::Graphics gs(stripImg);
        gs.addTransform(juce::AffineTransform::scale(sc));
        drawHullPanel(gs, juce::Rectangle<float>(0.0f, 0.0f, 920.0f, 68.0f), 6.0f);
    }
}

void BaradEditor::updateFx()
{
    float sum = 0.0f, dev = 0.0f;
    for (int i = 0; i < NumParams; ++i)
    {
        if (paramDefs()[i].isBool || isInternal(i))
            continue;
        auto* raw = baradProc.apvts.getRawParameterValue(paramDefs()[i].id);
        if (raw == nullptr)
            continue;
        const float span = juce::jmax(0.0001f, paramDefs()[i].mx - paramDefs()[i].mn);
        const float n = (raw->load() - paramDefs()[i].mn) / span;
        if (i != pIn && i != pOut && i != pMix && i != pTuneKey && i != pTuneScale)
            dev += std::abs(n - (paramDefs()[i].def - paramDefs()[i].mn) / span);   // how far the whole sound is from "untouched"
        if (lastInit)
            sum += std::abs(n - lastNorm[(size_t) i]);
        lastNorm[(size_t) i] = n;
    }
    lastInit = true;

    act = juce::jmax(act * 0.94f, juce::jmin(1.0f, sum * 22.0f));
    const float target = juce::jlimit(0.0f, 1.0f, act * 1.4f);
    tilt += (target - tilt) * 0.2f;
    const float s = juce::jlimit(0.0f, 1.0f, (tilt - 0.04f) / 0.30f);   // the cup starts pouring at the first touch

    // The level in the trough follows how much the sound is changed: untouched = empty, many knobs moved = a good
    // pool, but never to the brim. It only rises while the cup is pouring, and sinks slowly when the sound is calmed.
    fillTarget = 0.8f * (1.0f - std::exp(-dev / 5.0f));
    if (s > 0.02f)
    {
        if (fill < fillTarget)
            fill = std::min(fillTarget, fill + 0.004f + 0.012f * s);
        cupLevel -= s * 0.010f;
    }
    else
        cupLevel += 0.004f;
    if (fill > fillTarget)
        fill = std::max(fillTarget, fill - 0.0015f);
    fill = juce::jlimit(0.0f, 1.0f, fill);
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

    const float bubbleRate = (0.08f + outLv * 0.4f + s * 0.5f) * juce::jlimit(0.0f, 1.0f, fill * 8.0f);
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
    const float lvl = 0.55f * fill * (1.0f + 0.25f * outLv);
    const float base = inner.getBottom() - inner.getHeight() * lvl;
    const float calm = juce::jlimit(0.0f, 1.0f, fill * 6.0f);      // a thin film does not slosh
    const float a1 = (1.5f + 4.5f * outLv + 2.0f * tilt) * calm;
    const float a2 = (1.0f + 2.5f * outLv) * calm;
    const float impactX = inner.getRight() - 120.0f - 24.0f;
    const float dx = std::abs(x - impactX);
    const float ph = fxPhase + phaseShift;
    return base + a1 * std::sin(x * 0.024f + ph * 1.4f) + a2 * std::sin(x * 0.041f - ph)
         + rippleAmp * calm * std::sin(dx * 0.12f - fxPhase * 5.0f) * std::exp(-dx * 0.02f);
}

void BaradEditor::paintBar(juce::Graphics& g)
{
    const auto inner = trough().reduced(6.0f);
    const float s = juce::jlimit(0.0f, 1.0f, (tilt - 0.04f) / 0.30f);

    g.saveState();
    juce::Path clip;
    clip.addRoundedRectangle(inner, 8.0f);
    g.reduceClipRegion(clip);

    // two layers of syrup: a dark one behind, a bright one in front (nothing at all while the trough is empty)
    for (int layer = 0; layer < (fill > 0.004f ? 2 : 0); ++layer)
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
    if (!secondaryKnobs(page).empty() && stripImg.isValid())
        g.drawImage(stripImg, juce::Rectangle<float>(10.0f, 508.0f, 920.0f, 68.0f));

    // out meters
    for (int c = 0; c < 2; ++c)
    {
        auto r = juce::Rectangle<float>(640.0f, 18.0f + (float) c * 14.0f, 190.0f, 8.0f);
        drawBar(g, r, std::pow(juce::jlimit(0.0f, 1.0f, meterSm[c]), 0.5f), kViolet.interpolatedWith(kPink, meterSm[c]));
    }
    g.setFont(monoFont(10.0f, true));
    g.setColour(kDim);
    g.drawText("OUT", 598, 14, 34, 24, juce::Justification::centredRight, false);

    // LIVE REC caption: which mode, and how much delay the plugin adds right now
    {
        const double sr = std::max(1.0, baradProc.getSampleRate());
        const int ms = (int) std::lround(1000.0 * (double) baradProc.getLatencySamples() / sr);
        const bool live = baradProc.isLive();
        g.setFont(monoFont(8.0f, true));
        g.setColour(live ? kPink.brighter(0.2f) : kDim);
        g.drawText(live ? "REC: LOW DELAY" : "MIX: BEST SOUND", juce::Rectangle<int>(830, 37, 104, 11), juce::Justification::centred, false);
        g.setColour(kDim);
        g.drawText("DELAY " + juce::String(ms) + " ms", juce::Rectangle<int>(830, 47, 104, 11), juce::Justification::centred, false);
    }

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

    static const char* modNames[NumPages] = {
        "HOME", "TUNE", "PITCH", "GATE", "EQ", "COMPRESSOR", "SATURATE", "DE-ESSER", "DOUBLE", "CHORUS", "DELAY", "VERB", "GHOST", "LIMITER", "SFX"
    };
    g.setFont(monoFont(19.0f, true));
    g.setColour(kLight);
    g.drawText(modNames[page], 570, 108 + 18, 300, 24, juce::Justification::centredLeft, false);
    // a thin rule under the name, with three small chevrons at the right end
    g.setColour(kViolet.withAlpha(0.55f));
    g.drawHorizontalLine(108 + 46, 568.0f, 908.0f);
    g.setColour(kPink.withAlpha(0.9f));
    g.fillRect(568.0f, 108.0f + 45.0f, 46.0f, 3.0f);
    for (int i = 0; i < 3; ++i)
    {
        juce::Path ch;
        const float cx = 880.0f + (float) i * 10.0f, cy = 108.0f + 30.0f;
        ch.startNewSubPath(cx, cy - 6.0f); ch.lineTo(cx + 6.0f, cy); ch.lineTo(cx, cy + 6.0f);
        g.setColour(kViolet.withAlpha(0.35f + 0.25f * (float) i));
        g.strokePath(ch, juce::PathStrokeType(2.0f));
    }

    if (page == PgTune)
    {
        g.setFont(monoFont(10.0f, true));
        g.setColour(kDim);
        g.drawText("KEY", 568, 160 + 140, 340, 16, juce::Justification::centred, false);
        g.drawText("SCALE", 568, 160 + 226, 340, 16, juce::Justification::centred, false);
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
    if (liveBtn) liveBtn->setBounds(836, 8, 94, 28);
    layoutPage();
}

#include "EffectEditor.h"
#include "EtherealLookAndFeel.h"
#include "EffectPresets.h"
#include "DSP/Effects.h"

namespace ethereal
{

//==============================================================================
//  Knob
//==============================================================================
Knob::Knob (const ParamSpec& s, ParamController& c, int i) : spec (s), ctrl (c), index (i)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    slider.setNormalisableRange (spec.getRange().getRange().getLength() > 0 ? juce::NormalisableRange<double> (
                                     spec.minValue, spec.maxValue,
                                     [r = spec.getRange()] (double, double, double norm) { return (double) r.convertFrom0to1 ((float) norm); },
                                     [r = spec.getRange()] (double, double, double v)    { return (double) r.convertTo0to1 ((float) v); })
                                 : juce::NormalisableRange<double> (0.0, 1.0));
    slider.setDoubleClickReturnValue (true, spec.defaultValue);
    slider.setVelocityBasedMode (false);
    slider.setMouseDragSensitivity (220);
    slider.getProperties().set ("bipolar", spec.minValue < 0.0f && spec.maxValue > 0.0f);
    slider.setValue (ctrl.get (index), juce::dontSendNotification);
    slider.onDragStart = [this] { ctrl.beginGesture (index); };
    slider.onDragEnd   = [this] { ctrl.endGesture (index); };
    slider.onValueChange = [this]
    {
        ctrl.set (index, (float) slider.getValue());
        updateValueText();
    };
    slider.setPopupDisplayEnabled (false, false, nullptr);
    slider.setTooltip (spec.name + " (double-click to reset, Ctrl+drag for fine)");
    addAndMakeVisible (slider);
    updateValueText();
}

void Knob::updateValueText()
{
    valueText = spec.formatValue ((float) slider.getValue());
    repaint();
}

void Knob::refresh()
{
    if (slider.isMouseButtonDown()) return;
    const float v = ctrl.get (index);
    if (std::abs ((float) slider.getValue() - v) > 1.0e-5f)
    {
        slider.setValue (v, juce::dontSendNotification);
        updateValueText();
    }
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (16);
    r.removeFromBottom (16);
    slider.setBounds (r.withSizeKeepingCentre (juce::jmin (r.getWidth(), r.getHeight()), juce::jmin (r.getWidth(), r.getHeight())));
}

void Knob::paint (juce::Graphics& g)
{
    auto r = getLocalBounds();
    g.setColour (colours::textDim);
    g.setFont (uiFont (11.5f, true));
    g.drawFittedText (spec.name.toUpperCase(), r.removeFromTop (16), juce::Justification::centred, 1);
    g.setColour (slider.isMouseOverOrDragging() ? colours::accent : colours::text);
    g.setFont (uiFont (12.5f));
    g.drawFittedText (valueText, r.removeFromBottom (16), juce::Justification::centred, 1);
}

//==============================================================================
ChoiceControl::ChoiceControl (const ParamSpec& s, ParamController& c, int i) : spec (s), ctrl (c), index (i)
{
    for (int k = 0; k < spec.choices.size(); ++k)
        box.addItem (spec.choices[k], k + 1);
    box.setSelectedId (juce::roundToInt (ctrl.get (index)) + 1, juce::dontSendNotification);
    box.onChange = [this]
    {
        ctrl.beginGesture (index);
        ctrl.set (index, (float) (box.getSelectedId() - 1));
        ctrl.endGesture (index);
    };
    addAndMakeVisible (box);
}

void ChoiceControl::refresh()
{
    const int id = juce::roundToInt (ctrl.get (index)) + 1;
    if (box.getSelectedId() != id && ! box.isPopupActive())
        box.setSelectedId (id, juce::dontSendNotification);
}

void ChoiceControl::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (18);
    box.setBounds (r.withSizeKeepingCentre (r.getWidth() - 4, 26));
}

void ChoiceControl::paint (juce::Graphics& g)
{
    g.setColour (colours::textDim);
    g.setFont (uiFont (11.5f, true));
    g.drawFittedText (spec.name.toUpperCase(), getLocalBounds().removeFromTop (16), juce::Justification::centred, 1);
}

//==============================================================================
ToggleControl::ToggleControl (const ParamSpec& s, ParamController& c, int i) : spec (s), ctrl (c), index (i)
{
    button.setClickingTogglesState (true);
    button.setButtonText (ctrl.get (index) > 0.5f ? "ON" : "OFF");
    button.setToggleState (ctrl.get (index) > 0.5f, juce::dontSendNotification);
    button.onClick = [this]
    {
        ctrl.beginGesture (index);
        ctrl.set (index, button.getToggleState() ? 1.0f : 0.0f);
        ctrl.endGesture (index);
        button.setButtonText (button.getToggleState() ? "ON" : "OFF");
    };
    addAndMakeVisible (button);
}

void ToggleControl::refresh()
{
    const bool on = ctrl.get (index) > 0.5f;
    if (button.getToggleState() != on)
    {
        button.setToggleState (on, juce::dontSendNotification);
        button.setButtonText (on ? "ON" : "OFF");
    }
}

void ToggleControl::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (18);
    button.setBounds (r.withSizeKeepingCentre (juce::jmin (64, r.getWidth() - 4), 26));
}

void ToggleControl::paint (juce::Graphics& g)
{
    g.setColour (colours::textDim);
    g.setFont (uiFont (11.5f, true));
    g.drawFittedText (spec.name.toUpperCase(), getLocalBounds().removeFromTop (16), juce::Justification::centred, 1);
}

//==============================================================================
//  Displays
//==============================================================================
namespace
{
    void drawDisplayBackground (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (colours::bg0);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (colours::outline);
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
    }

    //--------------------------------------------------------------------------
    class EqDisplay : public EffectDisplay
    {
    public:
        using EffectDisplay::EffectDisplay;

        struct Node { int freq, gain, q; const char* label; };
        const Node nodes[5] = {
            { EqEffect::HPF,      -1,                -1,            "HP" },
            { EqEffect::LowFreq,  EqEffect::LowGain, -1,            "L" },
            { EqEffect::P1Freq,   EqEffect::P1Gain,  EqEffect::P1Q, "1" },
            { EqEffect::P2Freq,   EqEffect::P2Gain,  EqEffect::P2Q, "2" },
            { EqEffect::HighFreq, EqEffect::HighGain,-1,            "H" },
        };

        static constexpr float minF = 20.0f, maxF = 20000.0f, rangeDb = 20.0f;

        juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced (1.0f); }
        float fToX (float f) const { auto p = plot(); return p.getX() + p.getWidth() * std::log (f / minF) / std::log (maxF / minF); }
        float xToF (float x) const { auto p = plot(); return minF * std::pow (maxF / minF, juce::jlimit (0.0f, 1.0f, (x - p.getX()) / p.getWidth())); }
        float dbToY (float db) const { auto p = plot(); return p.getCentreY() - db / rangeDb * (p.getHeight() * 0.5f - 6.0f); }
        float yToDb (float y) const { auto p = plot(); return -(y - p.getCentreY()) / (p.getHeight() * 0.5f - 6.0f) * rangeDb; }

        juce::Point<float> nodePos (const Node& n) const
        {
            return { fToX (ctrl.get (n.freq)), n.gain >= 0 ? dbToY (ctrl.get (n.gain)) : dbToY (0.0f) };
        }

        void paint (juce::Graphics& g) override
        {
            auto r = plot();
            drawDisplayBackground (g, r);

            g.setFont (uiFont (10.0f));
            for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
            {
                const float x = fToX (f);
                g.setColour (colours::outline.withAlpha (0.7f));
                g.drawVerticalLine ((int) x, r.getY() + 2.0f, r.getBottom() - 2.0f);
                g.setColour (colours::textFaint);
                g.drawText (f >= 1000.0f ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f),
                            juce::Rectangle<float> (x + 3.0f, r.getBottom() - 14.0f, 30.0f, 12.0f), juce::Justification::left);
            }
            for (float db : { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f })
            {
                const float y = dbToY (db);
                g.setColour (db == 0.0f ? colours::outlineHi : colours::outline.withAlpha (0.6f));
                g.drawHorizontalLine ((int) y, r.getX() + 2.0f, r.getRight() - 2.0f);
                g.setColour (colours::textFaint);
                g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), juce::Rectangle<float> (r.getX() + 4.0f, y - 12.0f, 30.0f, 12.0f), juce::Justification::left);
            }

            juce::Path curve, fill;
            const int steps = juce::jmax (64, (int) r.getWidth());
            for (int i = 0; i <= steps; ++i)
            {
                const float x = r.getX() + r.getWidth() * (float) i / (float) steps;
                const float db = juce::jlimit (-rangeDb - 6.0f, rangeDb + 6.0f, (float) juce::Decibels::gainToDecibels (fx.getMagnitudeForFrequency (xToF (x)), -60.0));
                const float y = juce::jlimit (r.getY(), r.getBottom(), dbToY (db));
                if (i == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
            }
            fill = curve;
            fill.lineTo (r.getRight(), dbToY (0.0f));
            fill.lineTo (r.getX(), dbToY (0.0f));
            fill.closeSubPath();
            g.setGradientFill (juce::ColourGradient (colours::accent.withAlpha (0.18f), 0.0f, r.getY(),
                                                     colours::accent.withAlpha (0.02f), 0.0f, r.getCentreY(), false));
            g.fillPath (fill);
            strokeWithGlow (g, curve, colours::accent, 2.0f, 1.0f);

            for (int i = 0; i < 5; ++i)
            {
                const auto pos = nodePos (nodes[i]);
                const bool active = (i == dragging || i == hovered);
                const bool off = (i == 0 && ctrl.get (EqEffect::HPF) <= 12.0f);
                const float rad = active ? 9.0f : 7.5f;
                g.setColour (colours::bg0);
                g.fillEllipse (pos.x - rad, pos.y - rad, rad * 2, rad * 2);
                g.setColour (off ? colours::textFaint : (active ? colours::accent : colours::text));
                g.drawEllipse (pos.x - rad, pos.y - rad, rad * 2, rad * 2, active ? 2.0f : 1.4f);
                g.setFont (uiFont (9.5f, true));
                g.drawText (nodes[i].label, juce::Rectangle<float> (pos.x - rad, pos.y - rad, rad * 2, rad * 2), juce::Justification::centred);
            }

            if (dragging >= 0 || hovered >= 0)
            {
                const auto& n = nodes[dragging >= 0 ? dragging : hovered];
                juce::String info = fx.getSpecs()[(size_t) n.freq].formatValue (ctrl.get (n.freq));
                if (n.gain >= 0) info << "   " << fx.getSpecs()[(size_t) n.gain].formatValue (ctrl.get (n.gain));
                if (n.q >= 0)    info << "   Q " << juce::String (ctrl.get (n.q), 2);
                g.setColour (colours::accent);
                g.setFont (uiFont (12.0f, true));
                g.drawText (info, r.reduced (10.0f, 6.0f), juce::Justification::topRight);
            }
        }

        int hitNode (juce::Point<float> p) const
        {
            int best = -1; float bestD = 14.0f;
            for (int i = 0; i < 5; ++i)
            {
                const float d = nodePos (nodes[i]).getDistanceFrom (p);
                if (d < bestD) { bestD = d; best = i; }
            }
            return best;
        }

        void mouseMove (const juce::MouseEvent& e) override
        {
            const int h = hitNode (e.position);
            if (h != hovered) { hovered = h; repaint(); }
            setMouseCursor (h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        }
        void mouseExit (const juce::MouseEvent&) override { hovered = -1; repaint(); }

        void mouseDown (const juce::MouseEvent& e) override
        {
            dragging = hitNode (e.position);
            if (dragging >= 0)
            {
                ctrl.beginGesture (nodes[dragging].freq);
                if (nodes[dragging].gain >= 0) ctrl.beginGesture (nodes[dragging].gain);
            }
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (dragging < 0) return;
            const auto& n = nodes[dragging];
            ctrl.set (n.freq, xToF (e.position.x));
            if (n.gain >= 0) ctrl.set (n.gain, juce::jlimit (-18.0f, 18.0f, yToDb (e.position.y)));
            repaint();
        }
        void mouseUp (const juce::MouseEvent&) override
        {
            if (dragging >= 0)
            {
                ctrl.endGesture (nodes[dragging].freq);
                if (nodes[dragging].gain >= 0) ctrl.endGesture (nodes[dragging].gain);
            }
            dragging = -1;
            repaint();
        }
        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            const int h = hitNode (e.position);
            if (h >= 0)
            {
                const auto& n = nodes[h];
                if (n.gain >= 0) { ctrl.beginGesture (n.gain); ctrl.set (n.gain, 0.0f); ctrl.endGesture (n.gain); }
                else { ctrl.beginGesture (n.freq); ctrl.set (n.freq, 10.0f); ctrl.endGesture (n.freq); }
            }
        }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
        {
            const int h = hitNode (e.position);
            if (h >= 0 && nodes[h].q >= 0)
            {
                const int qi = nodes[h].q;
                ctrl.beginGesture (qi);
                ctrl.set (qi, juce::jlimit (0.2f, 8.0f, ctrl.get (qi) * (w.deltaY > 0 ? 1.12f : 1.0f / 1.12f)));
                ctrl.endGesture (qi);
                repaint();
            }
        }

    private:
        int dragging = -1, hovered = -1;
    };

    //--------------------------------------------------------------------------
    class GainReductionDisplay : public EffectDisplay
    {
    public:
        using EffectDisplay::EffectDisplay;
        void tick() override
        {
            const float gr = fx.getGainReductionDb();
            smoothed = gr > smoothed ? gr : smoothed + 0.25f * (gr - smoothed);
            if (gr > peak) { peak = gr; peakHold = 45; }
            else if (--peakHold < 0) peak = juce::jmax (0.0f, peak - 0.3f);
            repaint();
        }
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat().reduced (1.0f);
            drawDisplayBackground (g, r);
            auto inner = r.reduced (12.0f, 10.0f);
            auto label = inner.removeFromTop (16.0f);
            g.setFont (uiFont (11.0f, true));
            g.setColour (colours::textDim);
            g.drawText ("GAIN REDUCTION", label, juce::Justification::left);
            g.setColour (smoothed > 0.1f ? colours::accent : colours::textDim);
            g.setFont (uiFont (13.0f, true));
            g.drawText (smoothed > 0.05f ? "-" + juce::String (smoothed, 1) + " dB" : "0.0 dB", label, juce::Justification::right);

            auto bar = inner.removeFromTop (14.0f).withTrimmedTop (2.0f);
            g.setColour (colours::bg3);
            g.fillRoundedRectangle (bar, 3.0f);
            constexpr float maxDb = 24.0f;
            const float w = bar.getWidth() * juce::jlimit (0.0f, 1.0f, smoothed / maxDb);
            auto fill = bar.withLeft (bar.getRight() - w);
            g.setColour (colours::accent.withAlpha (0.2f));
            g.fillRoundedRectangle (fill.expanded (0, 2.0f), 3.0f);
            g.setColour (colours::accent);
            g.fillRoundedRectangle (fill, 3.0f);
            const float px = bar.getRight() - bar.getWidth() * juce::jlimit (0.0f, 1.0f, peak / maxDb);
            g.setColour (colours::text);
            g.fillRect (px - 1.0f, bar.getY() - 2.0f, 2.0f, bar.getHeight() + 4.0f);

            g.setFont (uiFont (9.5f));
            g.setColour (colours::textFaint);
            for (float db : { 0.0f, 3.0f, 6.0f, 12.0f, 18.0f, 24.0f })
            {
                const float x = bar.getRight() - bar.getWidth() * db / maxDb;
                g.drawText (juce::String ((int) db), juce::Rectangle<float> (x - 12.0f, bar.getBottom() + 2.0f, 24.0f, 12.0f), juce::Justification::centred);
            }
        }
    private:
        float smoothed = 0.0f, peak = 0.0f;
        int peakHold = 0;
    };

    //--------------------------------------------------------------------------
    class PitchDisplay : public EffectDisplay
    {
    public:
        using EffectDisplay::EffectDisplay;
        void tick() override
        {
            detected = fx.getDetectedPitch();
            target = fx.getTargetPitch();
            if (detected > 0.0f && target > 0.0f)
                cents += 0.35f * (1200.0f * std::log2 (detected / target) - cents);
            repaint();
        }
        void paint (juce::Graphics& g) override
        {
            static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            auto r = getLocalBounds().toFloat().reduced (1.0f);
            drawDisplayBackground (g, r);
            auto inner = r.reduced (14.0f, 8.0f);
            const bool voiced = detected > 0.0f && target > 0.0f;

            auto noteArea = inner.removeFromLeft (90.0f);
            g.setColour (voiced ? colours::accent : colours::textFaint);
            g.setFont (uiFont (36.0f, true));
            juce::String note = "--";
            if (voiced)
            {
                const int midi = juce::roundToInt (69.0f + 12.0f * std::log2 (target / 440.0f));
                note = juce::String (names[(midi % 12 + 12) % 12]) + juce::String (midi / 12 - 1);
            }
            g.drawText (note, noteArea, juce::Justification::centredLeft);

            auto meter = inner.withSizeKeepingCentre (inner.getWidth(), 18.0f);
            g.setColour (colours::bg3);
            g.fillRoundedRectangle (meter, 4.0f);
            g.setColour (colours::outlineHi);
            g.fillRect (meter.getCentreX() - 1.0f, meter.getY() - 4.0f, 2.0f, meter.getHeight() + 8.0f);
            g.setFont (uiFont (10.0f));
            g.setColour (colours::textFaint);
            g.drawText ("-50 ct", meter.translated (0, 16.0f), juce::Justification::left);
            g.drawText ("+50 ct", meter.translated (0, 16.0f), juce::Justification::right);
            g.drawText (voiced ? juce::String (detected, 1) + " Hz  ->  " + juce::String (target, 1) + " Hz" : "Listening for a voice...",
                        meter.translated (0, -18.0f), juce::Justification::centred);
            if (voiced)
            {
                const float x = meter.getCentreX() + juce::jlimit (-1.0f, 1.0f, cents / 50.0f) * meter.getWidth() * 0.5f;
                auto dot = juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ x, meter.getCentreY() });
                g.setColour (colours::accent.withAlpha (0.25f));
                g.fillEllipse (dot.expanded (4.0f));
                g.setColour (colours::accent);
                g.fillEllipse (dot);
            }
        }
    private:
        float detected = 0.0f, target = 0.0f, cents = 0.0f;
    };
}

//==============================================================================
//  EffectEditor
//==============================================================================
EffectEditor::EffectEditor (EffectBase& f, ParamController& c, bool header) : fx (f), ctrl (c), showHeader (header)
{
    switch (fx.getDisplayKind())
    {
        case EffectBase::DisplayKind::EqCurve:       display = std::make_unique<EqDisplay> (fx, ctrl); break;
        case EffectBase::DisplayKind::GainReduction: display = std::make_unique<GainReductionDisplay> (fx, ctrl); break;
        case EffectBase::DisplayKind::Pitch:         display = std::make_unique<PitchDisplay> (fx, ctrl); break;
        case EffectBase::DisplayKind::None:          break;
    }
    if (display) addAndMakeVisible (*display);

    for (int i = 0; i < fx.getNumParams(); ++i)
    {
        const auto& spec = fx.getSpecs()[(size_t) i];
        juce::Component* comp = nullptr;
        if (! spec.choices.isEmpty())  comp = new ChoiceControl (spec, ctrl, i);
        else if (spec.isToggle)        comp = new ToggleControl (spec, ctrl, i);
        else                           comp = new Knob (spec, ctrl, i);
        controls.add (comp);
        addAndMakeVisible (comp);
    }

    if (showHeader)
    {
        addAndMakeVisible (presetBox);
        addAndMakeVisible (savePresetButton);
        presetBox.setTextWhenNothingSelected ("Presets");
        presetBox.onChange = [this] { presetChosen(); };
        savePresetButton.setTooltip ("Save the current settings as a user preset");
        savePresetButton.onClick = [this] { savePresetDialog(); };
        rebuildPresetMenu();
    }
    startTimerHz (30);
}

EffectEditor::~EffectEditor() { stopTimer(); }

int EffectEditor::controlColumns (int width) const
{
    return juce::jmax (2, (width - 8) / 84);
}

int EffectEditor::getIdealHeight (int width) const
{
    int h = showHeader ? 40 : 4;
    if (display) h += (fx.getDisplayKind() == EffectBase::DisplayKind::EqCurve ? 170 : 76) + 10;
    const int cols = controlColumns (width);
    const int rows = (controls.size() + cols - 1) / cols;
    h += rows * 96 + 8;
    return h;
}

void EffectEditor::paint (juce::Graphics& g)
{
    if (showHeader)
    {
        auto header = getLocalBounds().removeFromTop (36);
        g.setColour (colours::text);
        g.setFont (uiFont (16.0f, true));
        g.drawText (fx.getName(), header.reduced (4, 0), juce::Justification::centredLeft);
    }
}

void EffectEditor::resized()
{
    auto r = getLocalBounds();
    if (showHeader)
    {
        auto header = r.removeFromTop (36);
        savePresetButton.setBounds (header.removeFromRight (56).reduced (0, 5));
        header.removeFromRight (6);
        presetBox.setBounds (header.removeFromRight (juce::jmin (190, header.getWidth() / 2)).reduced (0, 5));
        r.removeFromTop (4);
    }
    if (display)
    {
        const int h = fx.getDisplayKind() == EffectBase::DisplayKind::EqCurve ? 170 : 76;
        display->setBounds (r.removeFromTop (h));
        r.removeFromTop (10);
    }

    const int cols = controlColumns (r.getWidth());
    const int cellW = r.getWidth() / cols;
    for (int i = 0; i < controls.size(); ++i)
    {
        const int row = i / cols, col = i % cols;
        controls[i]->setBounds (r.getX() + col * cellW, r.getY() + row * 96, cellW, 92);
    }
}

void EffectEditor::timerCallback()
{
    for (auto* c : controls)
    {
        if (auto* k = dynamic_cast<Knob*> (c))               k->refresh();
        else if (auto* ch = dynamic_cast<ChoiceControl*> (c)) ch->refresh();
        else if (auto* t = dynamic_cast<ToggleControl*> (c)) t->refresh();
    }
    if (display) display->tick();
}

void EffectEditor::rebuildPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto factory = fx.getFactoryPresets();
    presetBox.addSectionHeading ("Factory");
    presetBox.addItem ("Default", 1);
    for (int i = 0; i < (int) factory.size(); ++i)
        presetBox.addItem (factory[(size_t) i].name, 100 + i);

    userPresetFiles = EffectPresets::listUserPresets (fx.getId());
    if (! userPresetFiles.isEmpty())
    {
        presetBox.addSeparator();
        presetBox.addSectionHeading ("User");
        for (int i = 0; i < userPresetFiles.size(); ++i)
            presetBox.addItem (userPresetFiles[i].getFileNameWithoutExtension(), 1000 + i);
    }
    presetBox.addSeparator();
    presetBox.addItem ("Open user preset folder...", 9001);
    presetBox.setText (currentPresetName, juce::dontSendNotification);
}

void EffectEditor::applyAll()
{
    for (int i = 0; i < fx.getNumParams(); ++i)
    {
        ctrl.beginGesture (i);
        ctrl.set (i, fx.getParam (i));
        ctrl.endGesture (i);
    }
    if (onPresetLoaded) onPresetLoaded();
}

void EffectEditor::presetChosen()
{
    const int id = presetBox.getSelectedId();
    if (id == 0) return;

    if (id == 1)
    {
        fx.resetToDefaults();
        currentPresetName = "Default";
        applyAll();
    }
    else if (id >= 100 && id < 1000)
    {
        auto factory = fx.getFactoryPresets();
        const int idx = id - 100;
        if (idx < (int) factory.size())
        {
            fx.applyPreset (factory[(size_t) idx]);
            currentPresetName = factory[(size_t) idx].name;
            applyAll();
        }
    }
    else if (id >= 1000 && id < 9000)
    {
        const auto file = userPresetFiles[id - 1000];
        if (EffectPresets::load (file, fx))
        {
            currentPresetName = file.getFileNameWithoutExtension();
            applyAll();
        }
    }
    else if (id == 9001)
    {
        auto folder = EffectPresets::getFolderFor (fx.getId());
        folder.createDirectory();
        folder.startAsProcess();
    }
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<EffectEditor> (this)]
    {
        if (safe != nullptr) safe->presetBox.setText (safe->currentPresetName, juce::dontSendNotification);
    });
}

void EffectEditor::savePresetDialog()
{
    saveWindow = std::make_unique<juce::AlertWindow> ("Save Preset", "Name your " + fx.getName() + " preset:", juce::MessageBoxIconType::NoIcon, this);
    saveWindow->addTextEditor ("name", currentPresetName == "Default" ? "My Preset" : currentPresetName);
    saveWindow->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    saveWindow->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    saveWindow->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<EffectEditor> (this)] (int result)
    {
        if (safe == nullptr || safe->saveWindow == nullptr) return;
        const auto name = safe->saveWindow->getTextEditorContents ("name");
        if (result == 1 && name.trim().isNotEmpty())
        {
            if (EffectPresets::save (safe->fx, name))
            {
                safe->currentPresetName = EffectPresets::sanitiseName (name);
                safe->rebuildPresetMenu();
            }
        }
        safe->saveWindow.reset();
    }), false);
}

} // namespace ethereal

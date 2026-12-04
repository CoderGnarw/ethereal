#include "MasterPanel.h"

namespace ethereal
{

//==============================================================================
SpectrumAnalyzer::SpectrumAnalyzer (AudioEngine& e) : engine (e)
{
    setInterceptsMouseClicks (false, false);
}

void SpectrumAnalyzer::tick()
{
    const int n = engine.readAnalyser (readBuf.data(), (int) readBuf.size());
    for (int i = 0; i < n; ++i)
    {
        ring[(size_t) ringPos] = readBuf[(size_t) i];
        ringPos = (ringPos + 1) % fftSize;
    }
    active = n > 0;

    for (int i = 0; i < fftSize; ++i)
        fftData[(size_t) i] = ring[(size_t) ((ringPos + i) % fftSize)];
    std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
    window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
    fft.performFrequencyOnlyForwardTransform (fftData.data(), true);

    const float norm = 4.0f / (float) fftSize;   // hann compensation
    for (int b = 0; b < fftSize / 2; ++b)
    {
        const float db = juce::Decibels::gainToDecibels (fftData[(size_t) b] * norm, -100.0f);
        auto& l = levels[(size_t) b];
        l = db > l ? l + (db - l) * 0.6f : l + (db - l) * 0.12f;
        auto& p = peaks[(size_t) b];
        p = juce::jmax (l, p - 0.35f);
    }
    repaint();
}

void SpectrumAnalyzer::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (colours::bg1);
    g.fillRoundedRectangle (r, 8.0f);

    auto plot = r.reduced (8.0f, 8.0f).withTrimmedBottom (12.0f);
    const double sr = engine.getSampleRate();
    const float minDb = -90.0f, maxDb = 0.0f;
    auto freqToX = [&] (double f) { return plot.getX() + plot.getWidth() * (float) (std::log (f / 20.0) / std::log (20000.0 / 20.0)); };
    auto dbToY = [&] (float db) { return plot.getY() + plot.getHeight() * (1.0f - (juce::jlimit (minDb, maxDb, db) - minDb) / (maxDb - minDb)); };

    // grid
    g.setFont (uiFont (9.5f));
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        const float x = freqToX (f);
        g.setColour (colours::outline.withAlpha (0.6f));
        g.fillRect (x, plot.getY(), 1.0f, plot.getHeight());
        g.setColour (colours::textFaint);
        g.drawText (f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + "k" : juce::String ((int) f),
                    juce::Rectangle<float> (x - 15.0f, plot.getBottom() + 1.0f, 30.0f, 11.0f), juce::Justification::centred);
    }
    for (float db = -80.0f; db < 0.0f; db += 20.0f)
    {
        g.setColour (colours::outline.withAlpha (0.4f));
        g.fillRect (plot.getX(), dbToY (db), plot.getWidth(), 1.0f);
    }

    // spectrum path (with slight smoothing across bins at the top end)
    juce::Path fill, line, peakLine;
    bool first = true;
    const int bins = fftSize / 2;
    for (float x = plot.getX(); x <= plot.getRight(); x += 2.0f)
    {
        const double f0 = 20.0 * std::pow (1000.0, (x - plot.getX()) / plot.getWidth());
        const double f1 = 20.0 * std::pow (1000.0, (x + 2.0f - plot.getX()) / plot.getWidth());
        int b0 = juce::jlimit (1, bins - 1, (int) (f0 / sr * fftSize));
        int b1 = juce::jlimit (b0, bins - 1, (int) (f1 / sr * fftSize));
        float lv = -100.0f, pk = -100.0f;
        for (int b = b0; b <= b1; ++b) { lv = juce::jmax (lv, levels[(size_t) b]); pk = juce::jmax (pk, peaks[(size_t) b]); }
        // pink-ish tilt so speech looks balanced (+3 dB / octave from 1 kHz)
        const float tilt = lv > -95.0f ? 3.0f * (float) std::log2 (juce::jmax (20.0, f0) / 1000.0) : 0.0f;
        const float y = dbToY (lv + tilt), py = dbToY (pk + tilt);
        if (first) { line.startNewSubPath (x, y); peakLine.startNewSubPath (x, py); fill.startNewSubPath (x, plot.getBottom()); first = false; }
        else { line.lineTo (x, y); peakLine.lineTo (x, py); }
        fill.lineTo (x, y);
    }
    fill.lineTo (plot.getRight(), plot.getBottom());
    fill.closeSubPath();

    g.setGradientFill (juce::ColourGradient (colours::accent.withAlpha (0.35f), 0, plot.getY(), colours::accent.withAlpha (0.02f), 0, plot.getBottom(), false));
    g.fillPath (fill);
    g.setColour (colours::text.withAlpha (0.25f));
    g.strokePath (peakLine, juce::PathStrokeType (1.0f));
    strokeWithGlow (g, line, colours::accent, 1.4f);

    g.setColour (colours::textFaint);
    g.setFont (uiFont (10.0f, true));
    g.drawText ("SPECTRUM", r.reduced (10.0f, 6.0f), juce::Justification::topLeft);
}

//==============================================================================
MasterPanel::MasterPanel (Project& p, AudioEngine& e) : project (p), engine (e), analyzer (e)
{
    addAndMakeVisible (analyzer);

    masterVolume.setSliderStyle (juce::Slider::LinearVertical);
    masterVolume.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    masterVolume.setRange (-60.0, 6.0, 0.1);
    masterVolume.setSkewFactorFromMidPoint (-12.0);
    masterVolume.setDoubleClickReturnValue (true, 0.0);
    masterVolume.setValue (project.masterVolumeDb, juce::dontSendNotification);
    masterVolume.onValueChange = [this]
    {
        project.masterVolumeDb = masterVolume.getValue() <= -59.9 ? -96.0f : (float) masterVolume.getValue();
        project.setDirty (true);
        repaint (meterArea.expanded (40));
    };
    addAndMakeVisible (masterVolume);

    resetLufs.getProperties().set ("flat", true);
    resetLufs.setTooltip ("Reset the integrated loudness measurement");
    resetLufs.onClick = [this]
    {
        const juce::ScopedLock sl (project.lock);
        engine.loudness.reset();
        clipped = false;
    };
    addAndMakeVisible (resetLufs);

    targetBox.addItem ("Podcast  -16 LUFS", 1);
    targetBox.addItem ("Streaming  -14 LUFS", 2);
    targetBox.addItem ("Broadcast  -23 LUFS", 3);
    targetBox.setSelectedId (1, juce::dontSendNotification);
    targetBox.onChange = [this] { repaint(); };
    targetBox.setTooltip ("Loudness target shown on the meter");
    addAndMakeVisible (targetBox);

    fxButton.onClick = [this] { if (onMasterFx) onMasterFx(); };
    addAndMakeVisible (fxButton);

    startTimerHz (30);
}

MasterPanel::~MasterPanel() { stopTimer(); }

void MasterPanel::refresh()
{
    masterVolume.setValue (juce::jmax (-60.0f, project.masterVolumeDb), juce::dontSendNotification);
}

void MasterPanel::timerCallback()
{
    analyzer.tick();
    const float l = engine.masterPeakL.exchange (0.0f), r = engine.masterPeakR.exchange (0.0f);
    levelL = l > levelL ? l : levelL * 0.86f;
    levelR = r > levelR ? r : levelR * 0.86f;
    if (l > holdL || r > holdR) { holdL = juce::jmax (holdL, l); holdR = juce::jmax (holdR, r); holdTimer = 45; }
    else if (--holdTimer < 0) { holdL *= 0.94f; holdR *= 0.94f; }
    if (l > 0.999f || r > 0.999f) clipped = true;
    repaint (lufsArea.getUnion (meterArea).expanded (6));
}

void MasterPanel::resized()
{
    auto r = getLocalBounds().reduced (12, 10);
    auto header = r.removeFromTop (28);
    fxButton.setBounds (header.removeFromRight (fxButton.getIdealWidth (28)));
    r.removeFromTop (8);

    analyzer.setBounds (r.removeFromTop (juce::jlimit (110, 190, r.getHeight() / 3)));
    r.removeFromTop (10);

    lufsArea = r.removeFromTop (150);
    auto lr = lufsArea.reduced (10, 8);
    auto topRow = lr.removeFromTop (20);
    resetLufs.setBounds (topRow.removeFromRight (54));
    targetBox.setBounds (lufsArea.reduced (10, 8).removeFromBottom (24));

    r.removeFromTop (10);
    meterArea = r;
    auto mr = meterArea.reduced (10, 12).withTrimmedTop (14);
    masterVolume.setBounds (mr.removeFromRight (36).withTrimmedBottom (18));
}

void MasterPanel::paint (juce::Graphics& g)
{
    g.fillAll (colours::bg0);
    g.setColour (colours::outline);
    g.fillRect (getLocalBounds().removeFromLeft (1));

    auto r = getLocalBounds().reduced (12, 10);
    g.setColour (colours::accent);
    g.setFont (uiFont (11.0f, true));
    g.drawText ("MASTER", r.removeFromTop (28), juce::Justification::centredLeft);

    // ---- loudness
    {
        auto a = lufsArea.toFloat();
        g.setColour (colours::bg1);
        g.fillRoundedRectangle (a, 8.0f);
        auto in = lufsArea.reduced (10, 8);
        g.setColour (colours::textFaint);
        g.setFont (uiFont (10.0f, true));
        g.drawText ("LOUDNESS  (LUFS)", in.removeFromTop (20), juce::Justification::centredLeft);

        const float integ = engine.loudness.getIntegrated();
        const float st = engine.loudness.getShortTerm();
        const float mom = engine.loudness.getMomentary();
        const float target = targetBox.getSelectedId() == 1 ? -16.0f : (targetBox.getSelectedId() == 2 ? -14.0f : -23.0f);

        auto fmt = [] (float v) { return v <= -69.9f ? juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x93")) : juce::String (v, 1); };
        auto bigRow = in.removeFromTop (40);
        const bool near = integ > -69.0f && std::abs (integ - target) <= 1.0f;
        g.setColour (integ <= -69.9f ? colours::textDim : (near ? colours::accent : colours::text));
        g.setFont (monoFont (30.0f));
        g.drawText (fmt (integ), bigRow.removeFromLeft (110), juce::Justification::centredLeft);
        g.setColour (colours::textDim);
        g.setFont (uiFont (10.0f, true));
        auto side = bigRow;
        g.drawText ("INTEGRATED", side.removeFromTop (14), juce::Justification::left);
        g.setFont (monoFont (11.5f));
        g.drawText ("S " + fmt (st) + "   M " + fmt (mom), side.removeFromTop (16), juce::Justification::left);

        // short-term bar with target marker
        auto bar = in.removeFromTop (14).toFloat().withTrimmedTop (4.0f);
        g.setColour (colours::bg3);
        g.fillRoundedRectangle (bar, 3.0f);
        auto toX = [&] (float lufs) { return bar.getX() + bar.getWidth() * juce::jlimit (0.0f, 1.0f, (lufs + 40.0f) / 40.0f); };
        if (st > -40.0f)
        {
            const auto col = st > target + 2.0f ? colours::warning : colours::accent;
            g.setColour (col.withAlpha (0.9f));
            g.fillRoundedRectangle (bar.withRight (toX (st)), 3.0f);
        }
        g.setColour (colours::text);
        g.fillRect (toX (target) - 1.0f, bar.getY() - 3.0f, 2.0f, bar.getHeight() + 6.0f);
    }

    // ---- master meter
    {
        auto a = meterArea.toFloat();
        g.setColour (colours::bg1);
        g.fillRoundedRectangle (a, 8.0f);
        auto in = meterArea.reduced (10, 12);
        g.setColour (colours::textFaint);
        g.setFont (uiFont (10.0f, true));
        g.drawText ("OUTPUT", in.removeFromTop (14), juce::Justification::centredLeft);
        in.removeFromRight (44);

        auto meters = in.withTrimmedBottom (18).withTrimmedTop (4);
        auto scale = meters.removeFromLeft (28);
        auto dbToFrac = [] (float db) { return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f); };
        g.setFont (uiFont (9.5f));
        for (float db : { 6.0f, 0.0f, -6.0f, -12.0f, -18.0f, -24.0f, -36.0f, -48.0f, -60.0f })
        {
            const float y = (float) meters.getBottom() - meters.getHeight() * dbToFrac (db);
            g.setColour (colours::textFaint);
            g.drawText (juce::String ((int) db), juce::Rectangle<float> ((float) scale.getX(), y - 6.0f, 22.0f, 12.0f), juce::Justification::right);
            g.setColour (colours::outline.withAlpha (0.6f));
            g.fillRect ((float) meters.getX(), y, (float) meters.getWidth(), 1.0f);
        }

        auto drawBar = [&] (juce::Rectangle<float> b, float level, float hold)
        {
            g.setColour (colours::bg3);
            g.fillRoundedRectangle (b, 2.0f);
            const float frac = dbToFrac (juce::Decibels::gainToDecibels (level, -60.0f));
            auto fill = b.withTop (b.getBottom() - b.getHeight() * frac);
            g.setGradientFill (juce::ColourGradient (colours::record, 0, b.getY(), colours::accent, 0, b.getY() + b.getHeight() * 0.4f, false));
            g.fillRoundedRectangle (fill, 2.0f);
            const float hdb = juce::Decibels::gainToDecibels (hold, -60.0f);
            if (hdb > -59.0f)
            {
                const float hy = b.getBottom() - b.getHeight() * dbToFrac (hdb);
                g.setColour (hdb >= -0.1f ? colours::record : colours::text);
                g.fillRect (b.getX(), hy, b.getWidth(), 2.0f);
            }
        };
        auto m = meters.toFloat().withTrimmedLeft (6.0f);
        const float w = juce::jmin (16.0f, (m.getWidth() - 6.0f) * 0.5f);
        drawBar (m.removeFromLeft (w), levelL, holdL);
        m.removeFromLeft (5.0f);
        drawBar (m.removeFromLeft (w), levelR, holdR);

        auto readout = in.removeFromBottom (16);
        const float peakDb = juce::Decibels::gainToDecibels (juce::jmax (holdL, holdR), -96.0f);
        g.setFont (monoFont (11.0f));
        g.setColour (clipped ? colours::record : colours::textDim);
        g.drawText (clipped ? "CLIP" : (peakDb <= -95.0f ? "-inf" : juce::String (peakDb, 1)), readout, juce::Justification::left);

        g.setColour (colours::textDim);
        auto vr = masterVolume.getBounds().translated (0, masterVolume.getHeight() + 2).withHeight (14).expanded (10, 0);
        g.drawText (project.masterVolumeDb <= -59.9f ? "-inf" : juce::String (project.masterVolumeDb, 1), vr, juce::Justification::centred);
    }
}

} // namespace ethereal

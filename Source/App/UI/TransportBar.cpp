#include "TransportBar.h"
#include "Common/Logo.h"

namespace ethereal
{

TransportBar::TransportBar (Project& p, AudioEngine& e, EditorState& s) : project (p), engine (e), state (s)
{
    for (auto* b : { &homeButton, &playButton, &stopButton, &recordButton, &loopButton,
                     &metronomeButton, &monitorButton, &snapButton, &settingsButton })
    {
        addAndMakeVisible (b);
        b->getProperties().set ("corner", 7.0);
    }
    recordButton.getProperties().set ("record", true);
    recordButton.setOnColour (colours::record);
    recordButton.setIconColour (colours::record);
    playButton.setIconColour (colours::accent);

    homeButton.onClick = [this] { if (onHome) onHome(); else engine.setPosition (0); };
    playButton.onClick = [this] { engine.togglePlay(); refresh(); };
    stopButton.onClick = [this]
    {
        if (! engine.isPlaying() && ! engine.isRecording()) engine.setPosition (0);
        engine.stop();
        refresh();
    };
    recordButton.onClick = [this] { if (onRecord) onRecord(); refresh(); };
    loopButton.onClick = [this]
    {
        project.loopEnabled = ! project.loopEnabled;
        if (project.loopEnabled && project.loopEnd <= project.loopStart)
        {
            project.loopStart = 0;
            project.loopEnd = (juce::int64) (project.sampleRate * 60.0 / project.bpm * project.beatsPerBar * 4);
        }
        project.sendChangeMessage();
        refresh();
    };
    metronomeButton.onClick = [this] { engine.metronomeEnabled = ! engine.metronomeEnabled.load(); refresh(); };
    monitorButton.onClick = [this] { engine.inputMonitoring = ! engine.inputMonitoring.load(); refresh(); };
    snapButton.onClick = [this] { state.snapToGrid = ! state.snapToGrid; state.sendChangeMessage(); refresh(); };
    settingsButton.onClick = [this] { if (onSettings) onSettings(); };

    countInBox.addItem ("No count-in", 1);
    countInBox.addItem ("Count-in: 1 bar", 2);
    countInBox.addItem ("Count-in: 2 bars", 3);
    countInBox.setSelectedId (1, juce::dontSendNotification);
    countInBox.setTooltip ("Metronome count-in before recording starts");
    countInBox.onChange = [this] { engine.countInBars = countInBox.getSelectedId() - 1; };
    addAndMakeVisible (countInBox);

    refresh();
    startTimerHz (30);
}

TransportBar::~TransportBar() { stopTimer(); }

void TransportBar::refresh()
{
    playButton.setIcon (engine.isPlaying() && ! engine.isRecording() ? Icon::Pause : Icon::Play);
    playButton.setToggleState (engine.isPlaying() && ! engine.isRecording(), juce::dontSendNotification);
    recordButton.setToggleState (engine.isRecording(), juce::dontSendNotification);
    loopButton.setToggleState (project.loopEnabled, juce::dontSendNotification);
    metronomeButton.setToggleState (engine.metronomeEnabled.load(), juce::dontSendNotification);
    monitorButton.setToggleState (engine.inputMonitoring.load(), juce::dontSendNotification);
    snapButton.setToggleState (state.snapToGrid, juce::dontSendNotification);
    countInBox.setSelectedId (engine.countInBars.load() + 1, juce::dontSendNotification);
}

void TransportBar::timerCallback()
{
    const float in = engine.inputPeak.exchange (0.0f);
    inputLevel = in > inputLevel ? in : inputLevel * 0.88f;
    cpu = (float) engine.getCpuUsage();
    refresh();
    repaint (timeArea.getUnion (meterArea).expanded (4));
}

void TransportBar::resized()
{
    auto r = getLocalBounds().reduced (14, 0);
    r.removeFromLeft (168);   // logo

    auto row = r.withSizeKeepingCentre (r.getWidth(), 38);
    const int b = 38;
    homeButton.setBounds (row.removeFromLeft (b)); row.removeFromLeft (4);
    playButton.setBounds (row.removeFromLeft (b + 6)); row.removeFromLeft (4);
    stopButton.setBounds (row.removeFromLeft (b)); row.removeFromLeft (4);
    recordButton.setBounds (row.removeFromLeft (b + 6)); row.removeFromLeft (4);
    loopButton.setBounds (row.removeFromLeft (b));
    row.removeFromLeft (16);

    timeArea = row.removeFromLeft (196).withSizeKeepingCentre (196, 48);
    row.removeFromLeft (10);
    bpmArea = row.removeFromLeft (92).withSizeKeepingCentre (92, 48);
    row.removeFromLeft (14);

    metronomeButton.setBounds (row.removeFromLeft (b)); row.removeFromLeft (4);
    countInBox.setBounds (row.removeFromLeft (136).reduced (0, 5)); row.removeFromLeft (8);
    monitorButton.setBounds (row.removeFromLeft (b)); row.removeFromLeft (4);
    snapButton.setBounds (row.removeFromLeft (b));

    settingsButton.setBounds (row.removeFromRight (b));
    row.removeFromRight (10);
    meterArea = row.removeFromRight (juce::jmin (170, row.getWidth())).withSizeKeepingCentre (juce::jmin (170, row.getWidth()), 40);
}

void TransportBar::paint (juce::Graphics& g)
{
    g.fillAll (colours::bg0);
    g.setColour (colours::outline);
    g.fillRect (getLocalBounds().removeFromBottom (1));

    Logo::drawLockup (g, juce::Rectangle<float> (16.0f, (float) getHeight() * 0.5f - 15.0f, 150.0f, 30.0f), colours::text);

    // ---- time display
    {
        auto r = timeArea.toFloat();
        g.setColour (colours::bg1);
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (colours::outline);
        g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.0f);

        const double sr = project.sampleRate;
        const juce::int64 pos = engine.getPosition();
        const double secs = (double) pos / sr;
        const bool rec = engine.isRecording();
        const bool counting = engine.isCountingIn();

        g.setColour (rec && ! counting ? colours::record : colours::accent);
        g.setFont (monoFont (21.0f));
        g.drawText (formatTime (secs), r.withTrimmedBottom (16.0f).translated (0, 3.0f), juce::Justification::centred);

        const double beats = secs * project.bpm / 60.0;
        const int bar = (int) std::floor (beats / project.beatsPerBar) + 1;
        const int beat = (int) std::floor (std::fmod (beats, (double) project.beatsPerBar)) + 1;
        g.setColour (colours::textDim);
        g.setFont (uiFont (11.0f, true));
        juce::String sub = counting ? "COUNT-IN" : (rec ? "RECORDING" : "BAR " + juce::String (bar) + "  BEAT " + juce::String (juce::jmax (1, beat)));
        g.drawText (sub, r.withTrimmedTop (r.getHeight() - 18.0f).translated (0, -3.0f), juce::Justification::centred);
    }

    // ---- tempo
    {
        auto r = bpmArea.toFloat();
        g.setColour (colours::bg1);
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (draggingBpm ? colours::accent.withAlpha (0.6f) : colours::outline);
        g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.0f);
        g.setColour (colours::text);
        g.setFont (monoFont (19.0f));
        g.drawText (juce::String (project.bpm, 1), r.withTrimmedBottom (16.0f).translated (0, 3.0f), juce::Justification::centred);
        g.setColour (colours::textDim);
        g.setFont (uiFont (11.0f, true));
        g.drawText ("BPM  " + juce::String (project.beatsPerBar) + "/4", r.withTrimmedTop (r.getHeight() - 18.0f).translated (0, -3.0f), juce::Justification::centred);
    }

    // ---- input meter + cpu
    if (meterArea.getWidth() > 60)
    {
        auto r = meterArea.toFloat();
        g.setColour (colours::textDim);
        g.setFont (uiFont (10.5f, true));
        g.drawText ("INPUT", r.removeFromTop (14.0f), juce::Justification::left);
        auto bar = r.removeFromTop (8.0f);
        g.setColour (colours::bg3);
        g.fillRoundedRectangle (bar, 3.0f);
        const float db = juce::Decibels::gainToDecibels (inputLevel, -60.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        auto fill = bar.withWidth (bar.getWidth() * frac);
        const auto col = db > -3.0f ? colours::record : (db > -12.0f ? colours::warning : colours::accent);
        g.setColour (col);
        g.fillRoundedRectangle (fill, 3.0f);
        g.setColour (colours::textFaint);
        g.setFont (uiFont (10.5f));
        g.drawText ("CPU " + juce::String (juce::roundToInt (cpu * 100.0f)) + "%", r.translated (0, 3.0f), juce::Justification::left);
        g.drawText (juce::String (juce::roundToInt (project.sampleRate / 100.0) / 10.0, 1) + " kHz", r.translated (0, 3.0f), juce::Justification::right);
    }
}

void TransportBar::mouseDown (const juce::MouseEvent& e)
{
    draggingBpm = bpmArea.contains (e.getPosition());
    dragStartBpm = project.bpm;
}

void TransportBar::mouseDrag (const juce::MouseEvent& e)
{
    if (! draggingBpm) return;
    const double delta = -e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.05 : 0.25);
    project.bpm = juce::jlimit (30.0, 300.0, std::round ((dragStartBpm + delta) * 10.0) / 10.0);
    project.changed();
    repaint (bpmArea);
}

void TransportBar::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (bpmArea.contains (e.getPosition()))
    {
        auto* aw = new juce::AlertWindow ("Tempo", "Enter tempo in BPM (30 - 300):", juce::MessageBoxIconType::NoIcon, this);
        aw->addTextEditor ("bpm", juce::String (project.bpm, 1));
        aw->addComboBox ("sig", { "2/4", "3/4", "4/4", "5/4", "6/4", "7/4" });
        if (auto* cb = aw->getComboBoxComponent ("sig")) cb->setSelectedId (project.beatsPerBar - 1);
        aw->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
        aw->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        aw->enterModalState (true, juce::ModalCallbackFunction::create ([this, aw] (int r)
        {
            if (r == 1)
            {
                project.bpm = juce::jlimit (30.0, 300.0, aw->getTextEditorContents ("bpm").getDoubleValue());
                if (auto* cb = aw->getComboBoxComponent ("sig")) project.beatsPerBar = cb->getSelectedId() + 1;
                project.changed();
                repaint();
            }
        }), true);
    }
}

} // namespace ethereal

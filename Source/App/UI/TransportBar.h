#pragma once

#include "EditorState.h"
#include "App/AudioEngine.h"

namespace ethereal
{

/** Top bar: logo, transport, time display, tempo, metronome, monitoring, meters. */
class TransportBar : public juce::Component, private juce::Timer
{
public:
    TransportBar (Project&, AudioEngine&, EditorState&);
    ~TransportBar() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    std::function<void()> onRecord, onSettings, onHome;
    void refresh();

private:
    void timerCallback() override;
    juce::Rectangle<int> timeArea, bpmArea, meterArea;

    Project& project;
    AudioEngine& engine;
    EditorState& state;

    IconButton homeButton { "Return to start (Home)", Icon::Home };
    IconButton playButton { "Play / Pause (Space)", Icon::Play };
    IconButton stopButton { "Stop", Icon::Stop };
    IconButton recordButton { "Record (R)", Icon::Record };
    IconButton loopButton { "Loop (L)", Icon::Loop };
    IconButton metronomeButton { "Metronome (M)", Icon::Metronome };
    IconButton monitorButton { "Input monitoring - hear yourself through the effects", Icon::Monitor };
    IconButton snapButton { "Snap to grid", Icon::Snap };
    IconButton settingsButton { "Audio settings", Icon::Settings };
    juce::ComboBox countInBox;

    float inputLevel = 0.0f;
    double dragStartBpm = 120.0;
    bool draggingBpm = false;
    float cpu = 0.0f;
};

} // namespace ethereal

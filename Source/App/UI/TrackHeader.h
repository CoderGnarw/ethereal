#pragma once

#include "EditorState.h"
#include "App/AudioEngine.h"

namespace ethereal
{

class TrackHeader : public juce::Component, private juce::Timer
{
public:
    TrackHeader (Project&, AudioEngine&, EditorState&, int trackId);
    ~TrackHeader() override;

    int getTrackId() const noexcept { return trackId; }
    void refresh();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    std::function<void (int trackId)> onFxClicked, onArmClicked, onDeleteRequested, onAutomationToggled;

private:
    void timerCallback() override;
    Track* track() const { return project.findTrack (trackId); }
    void showMenu();

    Project& project;
    AudioEngine& engine;
    EditorState& state;
    const int trackId;

    juce::Label nameLabel;
    IconButton armButton { "Arm for recording", Icon::Record };
    juce::TextButton muteButton { "M" }, soloButton { "S" }, fxButton { "FX" };
    IconButton autoButton { "Show automation (volume / pan)", Icon::Automation };
    juce::Slider volume, pan;
    float levelL = 0.0f, levelR = 0.0f, holdL = 0.0f, holdR = 0.0f;
    int holdCounter = 0;
};

} // namespace ethereal

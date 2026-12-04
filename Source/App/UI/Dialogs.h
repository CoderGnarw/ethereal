#pragma once

#include "EditorState.h"
#include "App/Exporter.h"
#include "DSP/NoiseReduction.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace ethereal
{

namespace dialogs
{
    /** Opens a modal-less dialog window owning 'content'. */
    void show (const juce::String& title, std::unique_ptr<juce::Component> content, juce::Component* parent, bool resizable = false);
    void closeParentDialog (juce::Component* content);
}

//==============================================================================
class ExportPanel : public juce::Component
{
public:
    ExportPanel (const Project&, std::function<void (ExportSettings)> onExport);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void updateVisibility();
    ExportSettings currentSettings() const;

    const Project& project;
    std::function<void (ExportSettings)> onExport;
    juce::ComboBox format, bitDepth, mp3Rate, sampleRate, normalize, range;
    juce::Slider oggQuality;
    juce::TextButton exportButton { "Export..." }, cancelButton { "Cancel" };
    juce::OwnedArray<juce::Label> labels;
};

//==============================================================================
class SpectralDenoisePanel : public juce::Component
{
public:
    SpectralDenoisePanel (bool hasLearnedProfile, const juce::String& profileSource,
                          std::function<void (noise::SpectralSettings, bool useLearned)> onApply);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    std::function<void (noise::SpectralSettings, bool)> onApply;
    juce::Slider reduction, sensitivity, smoothing;
    juce::ToggleButton useLearned { "Use learned noise profile" };
    juce::TextButton applyButton { "Apply" }, cancelButton { "Cancel" };
    juce::String profileText;
    bool hasProfile;
};

//==============================================================================
class AudioSettingsPanel : public juce::Component
{
public:
    explicit AudioSettingsPanel (AudioEngine&);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    AudioEngine& engine;
    juce::AudioDeviceSelectorComponent selector;
    juce::ToggleButton stereo { "Record in stereo (uses inputs 1 + 2)" };
    juce::Slider clickLevel;
};

//==============================================================================
class AboutPanel : public juce::Component
{
public:
    AboutPanel();
    void paint (juce::Graphics&) override;
};

} // namespace ethereal

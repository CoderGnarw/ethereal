#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

namespace ethereal
{

/** Third-party VST3 hosting: scanning, the known-plugin list and instantiation. */
class PluginHost : private juce::ChangeListener
{
public:
    explicit PluginHost (juce::PropertiesFile& settings);
    ~PluginHost() override;

    juce::AudioPluginFormatManager formatManager;
    juce::KnownPluginList knownPlugins;

    std::unique_ptr<juce::AudioPluginInstance> createInstance (const juce::PluginDescription&, double sampleRate,
                                                               int blockSize, juce::String& error);
    /** Effect plug-ins (instruments excluded), sorted by manufacturer then name. */
    juce::Array<juce::PluginDescription> getEffectPlugins() const;

    /** Opens the scan / manage window. */
    void showPluginManager();
    juce::File getDeadMansPedalFile() const;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    juce::PropertiesFile& settings;
    juce::Component::SafePointer<juce::DocumentWindow> managerWindow;
};

/** Floating window for a hosted plug-in's own editor. */
class PluginEditorWindow : public juce::DocumentWindow
{
public:
    PluginEditorWindow (juce::AudioPluginInstance& plugin, std::function<void()> onClose);
    ~PluginEditorWindow() override;
    void closeButtonPressed() override;
private:
    std::function<void()> onCloseCallback;
};

} // namespace ethereal

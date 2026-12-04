#pragma once

#include "EditorState.h"
#include "App/AudioEngine.h"
#include "App/EffectChain.h"
#include "App/PluginHost.h"
#include "Common/EffectEditor.h"

namespace ethereal
{

/** Bottom panel: the effect chain of the selected track (or the master bus). */
class FxRack : public juce::Component, private juce::ChangeListener
{
public:
    FxRack (Project&, AudioEngine&, EditorState&, PluginHost&);
    ~FxRack() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh (bool force = false);
    void closeAllPluginWindows();

private:
    class SlotList;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    EffectChain* currentChain() const;
    juce::String currentTitle() const;
    void selectSlot (int slotId);
    void showAddMenu();
    void showChainPresetMenu();
    void addBuiltin (const juce::String& effectId);
    void addPlugin (const juce::PluginDescription&);
    void removeSlot (int slotId);
    void moveSlot (int slotId, int newIndex);
    void setBypass (int slotId, bool bypassed);
    void openPluginWindow (int slotId);
    void saveChainDialog();

    Project& project;
    AudioEngine& engine;
    EditorState& state;
    PluginHost& host;

    std::unique_ptr<SlotList> slotList;
    juce::TextButton addButton { "+  Add Effect" }, presetButton { "Chain Presets" }, saveButton { "Save Chain" };
    IconButton masterButton { "Show master bus effects", Icon::Fx, "Master FX" };

    juce::Viewport editorViewport;
    std::unique_ptr<EffectEditor> editor;
    std::unique_ptr<DirectParamController> controller;
    juce::TextButton openPluginButton { "Open Plug-in Window" };
    std::map<int, std::unique_ptr<PluginEditorWindow>> pluginWindows;
    std::unique_ptr<juce::AlertWindow> saveWindow;

    EffectChain* shownChain = nullptr;
    int selectedSlotId = -1;
    int shownSlotId = -1;
    juce::String emptyText;
};

} // namespace ethereal

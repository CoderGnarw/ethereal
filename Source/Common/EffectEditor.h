#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DSP/EffectBase.h"

namespace ethereal
{

/** Routes parameter edits either straight into an effect (app) or through
    host-automatable parameters (VST3 wrapper). */
struct ParamController
{
    virtual ~ParamController() = default;
    virtual float get (int index) = 0;
    virtual void  set (int index, float value) = 0;
    virtual void  beginGesture (int) {}
    virtual void  endGesture (int) {}
};

/** ParamController that writes directly into an EffectBase. */
struct DirectParamController : ParamController
{
    explicit DirectParamController (EffectBase& e) : fx (e) {}
    float get (int i) override          { return fx.getParam (i); }
    void  set (int i, float v) override { fx.setParam (i, v); if (onChange) onChange(); }
    EffectBase& fx;
    std::function<void()> onChange;
};

//==============================================================================
class Knob : public juce::Component
{
public:
    Knob (const ParamSpec& spec, ParamController& ctrl, int index);
    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh();
    juce::Slider slider;
private:
    void updateValueText();
    const ParamSpec& spec;
    ParamController& ctrl;
    int index;
    juce::String valueText;
};

class ChoiceControl : public juce::Component
{
public:
    ChoiceControl (const ParamSpec& spec, ParamController& ctrl, int index);
    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh();
private:
    const ParamSpec& spec;
    ParamController& ctrl;
    int index;
    juce::ComboBox box;
};

class ToggleControl : public juce::Component
{
public:
    ToggleControl (const ParamSpec& spec, ParamController& ctrl, int index);
    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh();
private:
    const ParamSpec& spec;
    ParamController& ctrl;
    int index;
    juce::TextButton button;
};

//==============================================================================
class EffectDisplay : public juce::Component
{
public:
    EffectDisplay (EffectBase& e, ParamController& c) : fx (e), ctrl (c) {}
    virtual void tick() { repaint(); }
protected:
    EffectBase& fx;
    ParamController& ctrl;
};

//==============================================================================
/** Complete editor for one effect: header with presets, optional visual
    display and an auto-generated control grid. */
class EffectEditor : public juce::Component, private juce::Timer
{
public:
    EffectEditor (EffectBase& fx, ParamController& ctrl, bool showHeader = true);
    ~EffectEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    int getIdealHeight (int width) const;

    /** Called after a preset changed every parameter (so hosts / undo can react). */
    std::function<void()> onPresetLoaded;

private:
    void timerCallback() override;
    void rebuildPresetMenu();
    void presetChosen();
    void applyAll();
    void savePresetDialog();
    int controlColumns (int width) const;

    EffectBase& fx;
    ParamController& ctrl;
    bool showHeader;

    juce::ComboBox presetBox;
    juce::TextButton savePresetButton { "Save" };
    std::unique_ptr<EffectDisplay> display;
    juce::OwnedArray<juce::Component> controls;
    juce::Array<juce::File> userPresetFiles;
    juce::String currentPresetName { "Default" };
    std::unique_ptr<juce::AlertWindow> saveWindow;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EffectEditor)
};

} // namespace ethereal

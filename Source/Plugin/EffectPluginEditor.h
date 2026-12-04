#pragma once

#include "EffectPluginProcessor.h"
#include "Common/EffectEditor.h"
#include "Common/EtherealLookAndFeel.h"

namespace ethereal
{

class EffectPluginEditor : public juce::AudioProcessorEditor
{
public:
    explicit EffectPluginEditor (EffectPluginProcessor&);
    ~EffectPluginEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct HostController : ParamController
    {
        explicit HostController (EffectPluginProcessor& p) : proc (p) {}
        float get (int i) override
        {
            auto* prm = proc.getParam (i);
            return prm != nullptr ? prm->convertFrom0to1 (prm->getValue()) : 0.0f;
        }
        void set (int i, float v) override
        {
            if (auto* prm = proc.getParam (i))
            {
                prm->setValueNotifyingHost (prm->convertTo0to1 (v));
                proc.getEffect().setParam (i, v);   // keep displays live even without audio
            }
        }
        void beginGesture (int i) override { if (auto* prm = proc.getParam (i)) prm->beginChangeGesture(); }
        void endGesture (int i) override   { if (auto* prm = proc.getParam (i)) prm->endChangeGesture(); }
        EffectPluginProcessor& proc;
    };

    EffectPluginProcessor& proc;
    EtherealLookAndFeel lnf;
    HostController controller;
    std::unique_ptr<EffectEditor> editor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EffectPluginEditor)
};

} // namespace ethereal

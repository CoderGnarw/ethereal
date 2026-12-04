#include "EffectPluginEditor.h"
#include "Common/Logo.h"

namespace ethereal
{

EffectPluginEditor::EffectPluginEditor (EffectPluginProcessor& p)
    : AudioProcessorEditor (p), proc (p), controller (p)
{
    setLookAndFeel (&lnf);
    proc.syncParamsToEffect();
    editor = std::make_unique<EffectEditor> (proc.getEffect(), controller, true);
    addAndMakeVisible (*editor);

    const int w = 560;
    setSize (w, 52 + editor->getIdealHeight (w - 32) + 16);
}

EffectPluginEditor::~EffectPluginEditor()
{
    editor.reset();
    setLookAndFeel (nullptr);
}

void EffectPluginEditor::paint (juce::Graphics& g)
{
    g.fillAll (colours::bg1);
    auto top = getLocalBounds().removeFromTop (44);
    g.setColour (colours::bg0);
    g.fillRect (top);
    g.setColour (colours::outline);
    g.fillRect (top.removeFromBottom (1));
    Logo::drawLockup (g, juce::Rectangle<float> (16.0f, 8.0f, 170.0f, 28.0f), colours::text);
    g.setColour (colours::textFaint);
    g.setFont (uiFont (12.0f));
    g.drawText ("v" JucePlugin_VersionString, getLocalBounds().removeFromTop (44).reduced (16, 0), juce::Justification::centredRight);
}

void EffectPluginEditor::resized()
{
    editor->setBounds (getLocalBounds().withTrimmedTop (52).reduced (16, 0).withTrimmedBottom (8));
}

} // namespace ethereal

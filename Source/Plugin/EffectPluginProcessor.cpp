#include "EffectPluginProcessor.h"
#include "EffectPluginEditor.h"
#include "DSP/EffectFactory.h"

namespace ethereal
{

static std::unique_ptr<EffectBase> makeEffect()
{
    auto fx = EffectFactory::create (ETHEREAL_EFFECT_ID);
    jassert (fx != nullptr);
    return fx;
}

EffectPluginProcessor::EffectPluginProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      effect (makeEffect()),
      apvts (*this, nullptr, "PARAMS", createLayout (*effect))
{
    for (auto& spec : effect->getSpecs())
        params.push_back (apvts.getParameter (spec.id));
}

juce::AudioProcessorValueTreeState::ParameterLayout EffectPluginProcessor::createLayout (const EffectBase& fx)
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (auto& spec : fx.getSpecs())
    {
        const juce::ParameterID pid { spec.id, 1 };
        if (! spec.choices.isEmpty())
            layout.add (std::make_unique<juce::AudioParameterChoice> (pid, spec.name, spec.choices, juce::roundToInt (spec.defaultValue)));
        else if (spec.isToggle)
            layout.add (std::make_unique<juce::AudioParameterBool> (pid, spec.name, spec.defaultValue > 0.5f));
        else
        {
            const ParamSpec s = spec;
            layout.add (std::make_unique<juce::AudioParameterFloat> (
                pid, spec.name, spec.getRange(), spec.defaultValue,
                juce::AudioParameterFloatAttributes()
                    .withLabel (spec.unit)
                    .withStringFromValueFunction ([s] (float v, int) { return s.formatValue (v); })));
        }
    }
    return layout;
}

bool EffectPluginProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void EffectPluginProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    preparedBlock = juce::jmax (32, samplesPerBlock);
    syncParamsToEffect();
    effect->prepare (sampleRate, preparedBlock);
    stereo.setSize (2, preparedBlock);
    setLatencySamples (effect->getLatencySamples());
}

void EffectPluginProcessor::syncParamsToEffect()
{
    for (size_t i = 0; i < params.size(); ++i)
        if (params[i] != nullptr)
            effect->setParam ((int) i, params[i]->convertFrom0to1 (params[i]->getValue()));
}

void EffectPluginProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    syncParamsToEffect();

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
                effect->hostBpm = *bpm;

    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    for (int ch = numIn; ch < numOut; ++ch)
        buffer.copyFrom (ch, 0, buffer, 0, 0, buffer.getNumSamples());

    const int n = buffer.getNumSamples();
    for (int pos = 0; pos < n; pos += preparedBlock)
    {
        const int len = juce::jmin (preparedBlock, n - pos);
        stereo.setSize (2, len, false, false, true);
        stereo.copyFrom (0, 0, buffer, 0, pos, len);
        stereo.copyFrom (1, 0, buffer, juce::jmin (1, buffer.getNumChannels() - 1), pos, len);
        effect->process (stereo);
        if (buffer.getNumChannels() == 1)
        {
            buffer.copyFrom (0, pos, stereo, 0, 0, len);
            buffer.addFrom (0, pos, stereo, 1, 0, len);
            buffer.applyGain (0, pos, len, 0.5f);
        }
        else
        {
            buffer.copyFrom (0, pos, stereo, 0, 0, len);
            buffer.copyFrom (1, pos, stereo, 1, 0, len);
        }
    }
}

juce::AudioProcessorEditor* EffectPluginProcessor::createEditor()
{
    return new EffectPluginEditor (*this);
}

void EffectPluginProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void EffectPluginProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
    syncParamsToEffect();
}

} // namespace ethereal

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ethereal::EffectPluginProcessor();
}

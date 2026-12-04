#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/EffectBase.h"

#ifndef ETHEREAL_EFFECT_ID
 #define ETHEREAL_EFFECT_ID "eq"
#endif

namespace ethereal
{

/** Generic VST3 wrapper around any Ethereal effect (selected at compile time). */
class EffectPluginProcessor : public juce::AudioProcessor
{
public:
    EffectPluginProcessor();
    ~EffectPluginProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return effect->getTailSeconds(); }

    int getNumPrograms() override    { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    EffectBase& getEffect() { return *effect; }
    juce::AudioProcessorValueTreeState& getState() { return apvts; }
    juce::RangedAudioParameter* getParam (int index) { return params[(size_t) index]; }

    /** Copies host parameter values into the DSP object. */
    void syncParamsToEffect();

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout (const EffectBase& fx);

    std::unique_ptr<EffectBase> effect;
    juce::AudioProcessorValueTreeState apvts;
    std::vector<juce::RangedAudioParameter*> params;
    juce::AudioBuffer<float> stereo;
    int preparedBlock = 512;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EffectPluginProcessor)
};

} // namespace ethereal

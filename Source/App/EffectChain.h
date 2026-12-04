#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/EffectBase.h"

namespace ethereal
{

class PluginHost;

/** One insert slot: either a built-in Ethereal effect or a hosted VST3. */
struct FxSlot
{
    int id = 0;
    std::unique_ptr<EffectBase> builtin;
    std::unique_ptr<juce::AudioPluginInstance> plugin;
    std::atomic<bool> bypassed { false };

    juce::String getName() const;
    bool isBuiltin() const noexcept { return builtin != nullptr; }
};

/** Serial insert chain (always processes a stereo buffer). Mutations happen on
    the message thread while holding Project::lock. */
class EffectChain
{
public:
    EffectChain() = default;

    std::vector<std::unique_ptr<FxSlot>> slots;

    void prepare (double sampleRate, int blockSize);
    void reset();
    void process (juce::AudioBuffer<float>& stereo) noexcept;
    void setHostBpm (double bpm);
    int getLatencySamples() const;
    double getTailSeconds() const;

    /** Factory helpers: create a prepared slot ready to be inserted. */
    std::unique_ptr<FxSlot> createBuiltinSlot (const juce::String& effectId) const;
    std::unique_ptr<FxSlot> createPluginSlot (std::unique_ptr<juce::AudioPluginInstance> instance) const;

    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree&, PluginHost* host);

    double getSampleRate() const noexcept { return sampleRate; }
    int getBlockSize() const noexcept { return blockSize; }

private:
    void preparePlugin (juce::AudioPluginInstance&) const;
    double sampleRate = 48000.0;
    int blockSize = 512;
    juce::AudioBuffer<float> pluginBuffer;
    juce::MidiBuffer midi;
    static inline std::atomic<int> nextSlotId { 1 };
};

} // namespace ethereal

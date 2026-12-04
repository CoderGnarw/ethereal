#pragma once

#include "Project.h"
#include "EffectChain.h"

namespace ethereal
{

struct ChainPreset
{
    juce::String name, description;
    std::vector<std::pair<juce::String, juce::String>> effects;   // (effectId, factory preset name)
};

namespace chainpresets
{
    const std::vector<ChainPreset>& factory();

    /** Replaces the chain contents with the preset (built-in effects). */
    void apply (const ChainPreset&, EffectChain&, Project&);
    void applyState (const juce::ValueTree& chainState, EffectChain&, Project&, PluginHost*);

    juce::File userFolder();
    juce::Array<juce::File> listUser();
    bool saveUser (const EffectChain&, const juce::String& name);
    juce::ValueTree loadUser (const juce::File&);
}

} // namespace ethereal

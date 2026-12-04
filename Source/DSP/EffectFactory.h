#pragma once

#include "EffectBase.h"

namespace ethereal
{

struct EffectInfo
{
    juce::String id, name, category, description;
};

struct EffectFactory
{
    static const std::vector<EffectInfo>& getAll();
    static std::unique_ptr<EffectBase> create (const juce::String& id);
    static const EffectInfo* find (const juce::String& id);
};

} // namespace ethereal

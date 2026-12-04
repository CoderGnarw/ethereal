#pragma once

#include "DSP/EffectBase.h"

namespace ethereal
{

/** User preset storage for single effects:
    %APPDATA%/Ethereal/Presets/<effectId>/<name>.etherealfx */
struct EffectPresets
{
    static juce::File getRootFolder();
    static juce::File getFolderFor (const juce::String& effectId);
    static juce::Array<juce::File> listUserPresets (const juce::String& effectId);
    static bool save (const EffectBase& fx, const juce::String& name);
    static bool load (const juce::File& file, EffectBase& fx);
    static juce::String sanitiseName (const juce::String& name);
};

} // namespace ethereal

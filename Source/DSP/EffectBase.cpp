#include "EffectBase.h"

namespace ethereal
{

//==============================================================================
juce::NormalisableRange<float> ParamSpec::getRange() const
{
    if (! choices.isEmpty())
        return { 0.0f, (float) (choices.size() - 1), 1.0f };
    if (isToggle)
        return { 0.0f, 1.0f, 1.0f };

    juce::NormalisableRange<float> r (minValue, maxValue);
    if (skewCentre > minValue && skewCentre < maxValue)
        r.setSkewForCentre (skewCentre);
    return r;
}

juce::String ParamSpec::formatValue (float v) const
{
    if (! choices.isEmpty())
        return choices[juce::jlimit (0, choices.size() - 1, juce::roundToInt (v))];
    if (isToggle)
        return v >= 0.5f ? "On" : "Off";

    if (unit == "Hz" && v >= 1000.0f)
        return juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz";
    if (unit == "ms" && v >= 1000.0f)
        return juce::String (v / 1000.0f, 2) + " s";

    juce::String s = juce::String (v, decimals);
    if (unit == "dB" && v > 0.0f) s = "+" + s;
    return unit.isEmpty() ? s : s + (unit == "%" ? "%" : " " + unit);
}

ParamSpec ParamSpec::continuous (juce::String id, juce::String name, float mn, float mx, float def,
                                 juce::String unit, float skewCentre, int decimals)
{
    ParamSpec s;
    s.id = std::move (id); s.name = std::move (name);
    s.minValue = mn; s.maxValue = mx; s.defaultValue = def;
    s.unit = std::move (unit); s.skewCentre = skewCentre; s.decimals = decimals;
    return s;
}

ParamSpec ParamSpec::choice (juce::String id, juce::String name, juce::StringArray choices, int def)
{
    ParamSpec s;
    s.id = std::move (id); s.name = std::move (name);
    s.choices = std::move (choices);
    s.minValue = 0.0f; s.maxValue = (float) (s.choices.size() - 1); s.defaultValue = (float) def;
    s.decimals = 0;
    return s;
}

ParamSpec ParamSpec::toggle (juce::String id, juce::String name, bool def)
{
    ParamSpec s;
    s.id = std::move (id); s.name = std::move (name);
    s.isToggle = true; s.minValue = 0.0f; s.maxValue = 1.0f; s.defaultValue = def ? 1.0f : 0.0f;
    s.decimals = 0;
    return s;
}

//==============================================================================
EffectBase::EffectBase (juce::String id, juce::String name, std::vector<ParamSpec> s)
    : effectId (std::move (id)), displayName (std::move (name)), specs (std::move (s))
{
    valuesStorage.reset (new std::atomic<float>[specs.size()]);
    values.data = valuesStorage.get();
    resetToDefaults();
}

int EffectBase::indexOf (const juce::String& paramId) const
{
    for (size_t i = 0; i < specs.size(); ++i)
        if (specs[i].id == paramId)
            return (int) i;
    return -1;
}

void EffectBase::setParam (int index, float v) noexcept
{
    if (! juce::isPositiveAndBelow (index, (int) specs.size()))
        return;
    const auto& s = specs[(size_t) index];
    v = juce::jlimit (s.minValue, s.maxValue, v);
    if (! s.choices.isEmpty() || s.isToggle)
        v = (float) juce::roundToInt (v);
    values[(size_t) index].store (v, std::memory_order_relaxed);
}

float EffectBase::getParam (const juce::String& id) const
{
    const int i = indexOf (id);
    return i >= 0 ? getParam (i) : 0.0f;
}

void EffectBase::setParam (const juce::String& id, float v)
{
    const int i = indexOf (id);
    if (i >= 0) setParam (i, v);
}

void EffectBase::resetToDefaults()
{
    for (size_t i = 0; i < specs.size(); ++i)
        values[i].store (specs[i].defaultValue);
}

void EffectBase::prepare (double sr, int maxBlock)
{
    sampleRate = sr > 0 ? sr : 48000.0;
    maxBlockSize = juce::jmax (16, maxBlock);
    prepareInternal (sampleRate, maxBlockSize);
    reset();
}

void EffectBase::applyPreset (const EffectPreset& preset)
{
    resetToDefaults();
    for (auto& [id, v] : preset.values)
        setParam (id, v);
}

juce::ValueTree EffectBase::getState() const
{
    juce::ValueTree t ("EFFECT");
    t.setProperty ("type", effectId, nullptr);
    for (size_t i = 0; i < specs.size(); ++i)
        t.setProperty (juce::Identifier ("p_" + specs[i].id), (double) getParam ((int) i), nullptr);
    return t;
}

void EffectBase::setState (const juce::ValueTree& t)
{
    for (size_t i = 0; i < specs.size(); ++i)
    {
        const juce::Identifier key ("p_" + specs[i].id);
        setParam ((int) i, t.hasProperty (key) ? (float) (double) t[key] : specs[i].defaultValue);
    }
}

} // namespace ethereal

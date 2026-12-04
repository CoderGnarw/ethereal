#include "Effects.h"

namespace ethereal
{
using namespace dsp_util;
using T = BiquadCoeffs::Type;

//==============================================================================
//  Saturation (2x oversampled waveshaper)
//==============================================================================
SaturationEffect::SaturationEffect()
    : EffectBase ("satur", "Saturation", {
        ParamSpec::continuous ("drive", "Drive", 0.0f, 36.0f, 9.0f, "dB"),
        ParamSpec::choice     ("type",  "Type", { "Tape", "Tube", "Fuzz" }, 0),
        ParamSpec::continuous ("tone",  "Tone", -100.0f, 100.0f, 0.0f, "%", -1.0f, 0),
        ParamSpec::continuous ("out",   "Output", -24.0f, 12.0f, 0.0f, "dB"),
        ParamSpec::continuous ("mix",   "Mix", 0.0f, 100.0f, 100.0f, "%", -1.0f, 0) })
{
}

void SaturationEffect::prepareInternal (double sr, int maxBlock)
{
    oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
        2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    oversampling->initProcessing ((size_t) maxBlock);
    dcBlock.set (BiquadCoeffs::make (T::HighPass, sr, 12.0, 0.707));
    dryWet.prepare (maxBlock);
}

int SaturationEffect::getLatencySamples() const
{
    return oversampling ? (int) std::round (oversampling->getLatencyInSamples()) : 0;
}

void SaturationEffect::reset()
{
    if (oversampling) oversampling->reset();
    tilt.reset(); dcBlock.reset();
}

static inline float shape (int type, float x) noexcept
{
    switch (type)
    {
        case 0:  return std::tanh (x);                                                       // tape: symmetric soft
        case 1:  return x >= 0.0f ? 1.0f - std::exp (-x) : -0.8f * (1.0f - std::exp (x * 1.25f)); // tube: asymmetric
        default:
        {
            const float c = juce::jlimit (-1.0f, 1.0f, x * 1.5f);                           // fuzz: hard-ish
            return c - (c * c * c) / 3.0f;
        }
    }
}

void SaturationEffect::process (juce::AudioBuffer<float>& buffer)
{
    const int type = juce::roundToInt (p (Type));
    const float g = dbToGain (p (Drive));
    const float ref = 0.3f;
    const float comp = ref / juce::jmax (1.0e-4f, std::abs (shape (type, ref * g)));
    const float outGain = dbToGain (p (Output));
    tilt.set (BiquadCoeffs::make (T::HighShelf, sampleRate, 2500.0, 0.6, p (Tone) * 0.12f));

    dryWet.pushDry (buffer);
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || oversampling == nullptr)
        return;

    juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), 2, (size_t) n);
    auto up = oversampling->processSamplesUp (block);
    for (size_t ch = 0; ch < up.getNumChannels(); ++ch)
    {
        auto* d = up.getChannelPointer (ch);
        for (size_t i = 0; i < up.getNumSamples(); ++i)
            d[i] = shape (type, d[i] * g) * comp;
    }
    oversampling->processSamplesDown (block);

    for (int ch = 0; ch < 2; ++ch)
    {
        auto* d = buffer.getWritePointer (ch);
        for (int i = 0; i < n; ++i)
            d[i] = dcBlock.process (tilt.process (d[i], ch), ch) * outGain;
    }
    tilt.snap(); dcBlock.snap();
    dryWet.mix (buffer, p (Mix) * 0.01f);
}

std::vector<EffectPreset> SaturationEffect::getFactoryPresets() const
{
    return {
        { "Subtle Warmth",  { { "drive", 6 },  { "type", 0 }, { "tone", -10 } } },
        { "Tape Glue",      { { "drive", 12 }, { "type", 0 }, { "tone", -20 }, { "mix", 70 } } },
        { "Tube Presence",  { { "drive", 14 }, { "type", 1 }, { "tone", 20 } } },
        { "Gritty",         { { "drive", 24 }, { "type", 2 }, { "tone", 10 }, { "mix", 60 } } },
        { "Destroyed",      { { "drive", 36 }, { "type", 2 }, { "tone", 30 }, { "out", -6 } } },
    };
}

} // namespace ethereal

#include "Effects.h"

namespace ethereal
{
using T = BiquadCoeffs::Type;

//==============================================================================
//  Parametric EQ
//==============================================================================
EqEffect::EqEffect()
    : EffectBase ("eq", "Parametric EQ", {
        ParamSpec::continuous ("hpf",    "High-Pass",  10.0f, 500.0f, 10.0f, "Hz", 80.0f, 0),
        ParamSpec::continuous ("lf",     "Low Freq",   30.0f, 500.0f, 100.0f, "Hz", 120.0f, 0),
        ParamSpec::continuous ("lg",     "Low Gain",  -18.0f, 18.0f, 0.0f, "dB"),
        ParamSpec::continuous ("p1f",    "Bell 1 Freq", 80.0f, 4000.0f, 300.0f, "Hz", 500.0f, 0),
        ParamSpec::continuous ("p1g",    "Bell 1 Gain", -18.0f, 18.0f, 0.0f, "dB"),
        ParamSpec::continuous ("p1q",    "Bell 1 Q",    0.2f, 8.0f, 1.0f, {}, 1.2f, 2),
        ParamSpec::continuous ("p2f",    "Bell 2 Freq", 500.0f, 16000.0f, 3000.0f, "Hz", 3000.0f, 0),
        ParamSpec::continuous ("p2g",    "Bell 2 Gain", -18.0f, 18.0f, 0.0f, "dB"),
        ParamSpec::continuous ("p2q",    "Bell 2 Q",    0.2f, 8.0f, 1.0f, {}, 1.2f, 2),
        ParamSpec::continuous ("hf",     "High Freq",  2000.0f, 20000.0f, 10000.0f, "Hz", 8000.0f, 0),
        ParamSpec::continuous ("hg",     "High Gain", -18.0f, 18.0f, 0.0f, "dB"),
        ParamSpec::continuous ("out",    "Output",    -18.0f, 18.0f, 0.0f, "dB") })
{
}

void EqEffect::prepareInternal (double, int)
{
    outGain.reset (sampleRate, 0.02);
    for (auto& v : lastParams) v = -99999.0f;
}

void EqEffect::reset()
{
    for (auto& f : filters) f.reset();
    outGain.setCurrentAndTargetValue (dsp_util::dbToGain (p (Output)));
}

void EqEffect::updateCoeffs (BiquadCoeffs out[6], double sr) const
{
    const float hpf = p (HPF);
    if (hpf <= 12.0f)
        out[0] = out[5] = BiquadCoeffs();
    else
    {
        out[0] = BiquadCoeffs::make (T::HighPass, sr, hpf, 0.5412);   // 4th order Butterworth
        out[5] = BiquadCoeffs::make (T::HighPass, sr, hpf, 1.3066);
    }
    out[1] = BiquadCoeffs::make (T::LowShelf,  sr, p (LowFreq),  0.707, p (LowGain));
    out[2] = BiquadCoeffs::make (T::Peak,      sr, p (P1Freq),   p (P1Q), p (P1Gain));
    out[3] = BiquadCoeffs::make (T::Peak,      sr, p (P2Freq),   p (P2Q), p (P2Gain));
    out[4] = BiquadCoeffs::make (T::HighShelf, sr, p (HighFreq), 0.707, p (HighGain));
}

double EqEffect::getMagnitudeForFrequency (double f) const
{
    BiquadCoeffs c[6];
    const double sr = sampleRate > 0 ? sampleRate : 48000.0;
    updateCoeffs (c, sr);
    double m = dsp_util::dbToGain (p (Output));
    for (auto& k : c) m *= k.magnitude (f, sr);
    return m;
}

void EqEffect::process (juce::AudioBuffer<float>& buffer)
{
    bool changed = false;
    for (int i = 0; i < NumParams; ++i)
        if (lastParams[i] != p (i)) { changed = true; lastParams[i] = p (i); }

    if (changed)
    {
        BiquadCoeffs c[6];
        updateCoeffs (c, sampleRate);
        for (int i = 0; i < 6; ++i) filters[i].set (c[i]);
    }
    outGain.setTargetValue (dsp_util::dbToGain (p (Output)));

    const int n = buffer.getNumSamples();
    const int order[6] = { 0, 5, 1, 2, 3, 4 };
    for (int ch = 0; ch < juce::jmin (2, buffer.getNumChannels()); ++ch)
    {
        auto* d = buffer.getWritePointer (ch);
        for (int k : order)
            filters[k].processBlock (d, n, ch);
    }
    for (auto& f : filters) f.snap();

    if (outGain.isSmoothing())
    {
        for (int i = 0; i < n; ++i)
        {
            const float g = outGain.getNextValue();
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.getWritePointer (ch)[i] *= g;
        }
    }
    else
        buffer.applyGain (outGain.getTargetValue());
}

std::vector<EffectPreset> EqEffect::getFactoryPresets() const
{
    return {
        { "Flat", {} },
        { "Voice Clarity", { { "hpf", 80 }, { "lg", -1.5f }, { "p1f", 300 }, { "p1g", -2.5f }, { "p1q", 1.2f },
                             { "p2f", 4000 }, { "p2g", 2.5f }, { "p2q", 0.9f }, { "hg", 2.0f }, { "hf", 11000 } } },
        { "Warm Broadcast", { { "hpf", 60 }, { "lf", 140 }, { "lg", 3.0f }, { "p1f", 450 }, { "p1g", -2.0f },
                              { "p2f", 2800 }, { "p2g", 1.5f }, { "hg", -1.0f } } },
        { "Air & Presence", { { "hpf", 90 }, { "p2f", 5000 }, { "p2g", 3.0f }, { "p2q", 0.7f }, { "hf", 12000 }, { "hg", 4.0f } } },
        { "De-Mud", { { "hpf", 100 }, { "p1f", 250 }, { "p1g", -5.0f }, { "p1q", 1.4f } } },
        { "Telephone Cut", { { "hpf", 400 }, { "hf", 3500 }, { "hg", -18.0f }, { "p2f", 1500 }, { "p2g", 4.0f } } },
        { "Rumble Remover", { { "hpf", 120 } } },
    };
}

//==============================================================================
//  Radio / Telephone
//==============================================================================
RadioEffect::RadioEffect()
    : EffectBase ("radio", "Radio", {
        ParamSpec::choice ("mode", "Character", { "Telephone", "AM Radio", "Megaphone", "Walkie-Talkie", "Lo-Fi" }, 0),
        ParamSpec::continuous ("lc", "Low Cut", 80.0f, 1500.0f, 400.0f, "Hz", 400.0f, 0),
        ParamSpec::continuous ("hc", "High Cut", 1200.0f, 10000.0f, 3400.0f, "Hz", 3500.0f, 0),
        ParamSpec::continuous ("drive", "Drive", 0.0f, 100.0f, 30.0f, "%", -1.0f, 0),
        ParamSpec::continuous ("noise", "Noise", 0.0f, 100.0f, 10.0f, "%", -1.0f, 0),
        ParamSpec::continuous ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", -1.0f, 0) })
{
}

void RadioEffect::prepareInternal (double, int maxBlock) { dryWet.prepare (maxBlock); }

void RadioEffect::reset()
{
    hp1.reset(); hp2.reset(); lp1.reset(); lp2.reset(); mid.reset();
    crackleEnv = 0.0f;
}

void RadioEffect::process (juce::AudioBuffer<float>& buffer)
{
    const int mode = juce::roundToInt (p (Mode));
    const double sr = sampleRate;
    const float lc = p (LowCut), hc = juce::jmax (p (HighCut), p (LowCut) * 1.5f);
    hp1.set (BiquadCoeffs::make (T::HighPass, sr, lc, 0.5412));
    hp2.set (BiquadCoeffs::make (T::HighPass, sr, lc, 1.3066));
    lp1.set (BiquadCoeffs::make (T::LowPass, sr, hc, 0.5412));
    lp2.set (BiquadCoeffs::make (T::LowPass, sr, hc, mode == 2 ? 2.5 : 1.3066));

    static const float midFreq[] = { 1500.0f, 1000.0f, 1800.0f, 2000.0f, 1200.0f };
    static const float midGain[] = { 4.0f, 3.0f, 9.0f, 6.0f, 2.0f };
    mid.set (BiquadCoeffs::make (T::Peak, sr, midFreq[mode], 1.2, midGain[mode]));

    dryWet.pushDry (buffer);
    const float drive = p (Drive) * 0.01f;
    const float g = 1.0f + drive * (mode == 2 ? 30.0f : 12.0f);
    const float comp = 1.0f / std::tanh (g * 0.5f) * 0.5f;
    const float noiseAmt = p (Noise) * 0.01f;
    const int n = buffer.getNumSamples();
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    const float crushSteps = 24.0f;

    for (int i = 0; i < n; ++i)
    {
        float x = R ? 0.5f * (L[i] + R[i]) : L[i];
        x = mid.process (hp2.process (hp1.process (x, 0), 0), 0);

        if (mode == 4)   // lo-fi: bit crush
            x = std::round (x * crushSteps) / crushSteps;

        x = std::tanh (x * g) * comp;

        // noise
        if (noiseAmt > 0.0f)
        {
            float nz = (rng.nextFloat() * 2.0f - 1.0f);
            float add = nz * 0.02f * noiseAmt;
            if (mode == 1 || mode == 4)  // crackle
            {
                if (rng.nextFloat() < 0.0004f * noiseAmt) crackleEnv = 0.4f + rng.nextFloat() * 0.6f;
                crackleEnv *= 0.995f;
                add += nz * crackleEnv * 0.25f * noiseAmt;
            }
            if (mode == 3)  // walkie: noise rides with signal (squelch)
                add *= juce::jmin (1.0f, std::abs (x) * 6.0f + 0.15f) * 2.0f;
            x += add;
        }

        x = lp2.process (lp1.process (x, 0), 0);
        L[i] = x;
        if (R) R[i] = x;
    }
    hp1.snap(); hp2.snap(); lp1.snap(); lp2.snap(); mid.snap();
    dryWet.mix (buffer, p (Mix) * 0.01f);
}

std::vector<EffectPreset> RadioEffect::getFactoryPresets() const
{
    return {
        { "Telephone",       { { "mode", 0 }, { "lc", 400 }, { "hc", 3400 }, { "drive", 30 }, { "noise", 5 } } },
        { "Old AM Radio",    { { "mode", 1 }, { "lc", 250 }, { "hc", 4500 }, { "drive", 40 }, { "noise", 35 } } },
        { "Megaphone",       { { "mode", 2 }, { "lc", 600 }, { "hc", 4000 }, { "drive", 70 }, { "noise", 0 } } },
        { "Walkie-Talkie",   { { "mode", 3 }, { "lc", 500 }, { "hc", 3000 }, { "drive", 55 }, { "noise", 40 } } },
        { "Lo-Fi Memory",    { { "mode", 4 }, { "lc", 200 }, { "hc", 6000 }, { "drive", 20 }, { "noise", 25 }, { "mix", 80 } } },
    };
}

} // namespace ethereal

#include "Effects.h"

namespace ethereal
{
using namespace dsp_util;
using T = BiquadCoeffs::Type;

//==============================================================================
//  Compressor
//==============================================================================
CompressorEffect::CompressorEffect()
    : EffectBase ("comp", "Compressor", {
        ParamSpec::continuous ("thr",  "Threshold", -60.0f, 0.0f, -18.0f, "dB"),
        ParamSpec::continuous ("ratio","Ratio", 1.0f, 20.0f, 3.0f, ":1", 4.0f, 1),
        ParamSpec::continuous ("att",  "Attack", 0.1f, 100.0f, 10.0f, "ms", 10.0f, 1),
        ParamSpec::continuous ("rel",  "Release", 10.0f, 1000.0f, 120.0f, "ms", 150.0f, 0),
        ParamSpec::continuous ("knee", "Knee", 0.0f, 18.0f, 6.0f, "dB"),
        ParamSpec::continuous ("makeup","Makeup", 0.0f, 24.0f, 0.0f, "dB"),
        ParamSpec::toggle     ("auto", "Auto Gain", true),
        ParamSpec::continuous ("mix",  "Mix", 0.0f, 100.0f, 100.0f, "%", -1.0f, 0) })
{
}

void CompressorEffect::prepareInternal (double, int maxBlock) { dryWet.prepare (maxBlock); }
void CompressorEffect::reset() { envDb = 0.0f; meterGainReduction = 0.0f; }

void CompressorEffect::process (juce::AudioBuffer<float>& buffer)
{
    const float thr = p (Threshold), ratio = p (Ratio), knee = p (Knee);
    const float att = msToCoeff (p (Attack), sampleRate), rel = msToCoeff (p (Release), sampleRate);
    float makeup = p (Makeup);
    if (p (AutoMakeup) > 0.5f)
        makeup += -thr * (1.0f - 1.0f / ratio) * 0.5f;
    const float slope = 1.0f - 1.0f / ratio;

    dryWet.pushDry (buffer);
    const int n = buffer.getNumSamples();
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    float maxGr = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        const float level = juce::jmax (std::abs (L[i]), R ? std::abs (R[i]) : 0.0f);
        const float inDb = gainToDb (level);
        const float over = inDb - thr;
        float gr = 0.0f;
        if (knee > 0.0f && std::abs (over) <= knee * 0.5f)
            gr = slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);
        else if (over > 0.0f)
            gr = slope * over;

        const float c = gr > envDb ? att : rel;
        envDb = gr + c * (envDb - gr);
        maxGr = juce::jmax (maxGr, envDb);

        const float g = dbToGain (makeup - envDb);
        L[i] *= g;
        if (R) R[i] *= g;
    }
    meterGainReduction.store (maxGr);
    dryWet.mix (buffer, p (Mix) * 0.01f);
}

std::vector<EffectPreset> CompressorEffect::getFactoryPresets() const
{
    return {
        { "Gentle Leveler",  { { "thr", -20 }, { "ratio", 2.0f }, { "att", 15 }, { "rel", 200 }, { "knee", 10 } } },
        { "Podcast Voice",   { { "thr", -22 }, { "ratio", 3.5f }, { "att", 6 },  { "rel", 120 }, { "knee", 6 } } },
        { "Radio Punch",     { { "thr", -26 }, { "ratio", 6.0f }, { "att", 3 },  { "rel", 80 },  { "knee", 4 } } },
        { "Vocal Glue",      { { "thr", -18 }, { "ratio", 2.5f }, { "att", 20 }, { "rel", 250 }, { "knee", 12 } } },
        { "Parallel Smash",  { { "thr", -35 }, { "ratio", 12.0f },{ "att", 1 },  { "rel", 60 },  { "knee", 2 }, { "mix", 40 } } },
    };
}

//==============================================================================
//  Noise Gate
//==============================================================================
GateEffect::GateEffect()
    : EffectBase ("gate", "Noise Gate", {
        ParamSpec::continuous ("thr",  "Threshold", -80.0f, 0.0f, -45.0f, "dB"),
        ParamSpec::continuous ("range","Range", -80.0f, 0.0f, -40.0f, "dB"),
        ParamSpec::continuous ("att",  "Attack", 0.1f, 50.0f, 1.0f, "ms", 5.0f, 1),
        ParamSpec::continuous ("hold", "Hold", 0.0f, 500.0f, 60.0f, "ms", 100.0f, 0),
        ParamSpec::continuous ("rel",  "Release", 5.0f, 1000.0f, 150.0f, "ms", 150.0f, 0),
        ParamSpec::continuous ("hyst", "Hysteresis", 0.0f, 12.0f, 4.0f, "dB"),
        ParamSpec::toggle     ("schpf","SC High-Pass", true) })
{
}

void GateEffect::prepareInternal (double sr, int)
{
    scHpf.set (BiquadCoeffs::make (T::HighPass, sr, 120.0, 0.707));
}

void GateEffect::reset() { env = 0.0f; gain = 1.0f; holdCounter = 0; open = false; scHpf.reset(); }

void GateEffect::process (juce::AudioBuffer<float>& buffer)
{
    const float thr = p (Threshold), closeThr = thr - p (Hysteresis);
    const float floorGain = dbToGain (p (Range));
    const float att = msToCoeff (p (Attack), sampleRate), rel = msToCoeff (p (Release), sampleRate);
    const float envRel = msToCoeff (25.0f, sampleRate);
    const int holdSamples = (int) (p (Hold) * 0.001 * sampleRate);
    const bool useHpf = p (SidechainHPF) > 0.5f;

    const int n = buffer.getNumSamples();
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    float minGain = 1.0f;

    for (int i = 0; i < n; ++i)
    {
        float sc = R ? 0.5f * (L[i] + R[i]) : L[i];
        if (useHpf) sc = scHpf.process (sc, 0);
        const float a = std::abs (sc);
        env = a > env ? a : a + envRel * (env - a);
        const float envDb = gainToDb (env);

        if (envDb > thr) { open = true; holdCounter = holdSamples; }
        else if (open && envDb < closeThr)
        {
            if (holdCounter > 0) --holdCounter;
            else open = false;
        }

        const float target = open ? 1.0f : floorGain;
        const float c = target > gain ? att : rel;
        gain = target + c * (gain - target);
        minGain = juce::jmin (minGain, gain);

        L[i] *= gain;
        if (R) R[i] *= gain;
    }
    scHpf.snap();
    meterGainReduction.store (-gainToDb (minGain));
}

std::vector<EffectPreset> GateEffect::getFactoryPresets() const
{
    return {
        { "Gentle Room Tamer", { { "thr", -50 }, { "range", -12 }, { "hold", 120 }, { "rel", 250 } } },
        { "Voice Gate",        { { "thr", -45 }, { "range", -40 }, { "hold", 60 },  { "rel", 150 } } },
        { "Tight Podcast",     { { "thr", -40 }, { "range", -60 }, { "hold", 40 },  { "rel", 90 }, { "att", 0.5f } } },
        { "Noisy Room",        { { "thr", -35 }, { "range", -30 }, { "hold", 80 },  { "rel", 200 }, { "hyst", 6 } } },
    };
}

//==============================================================================
//  De-Esser
//==============================================================================
DeEsserEffect::DeEsserEffect()
    : EffectBase ("deess", "De-Esser", {
        ParamSpec::continuous ("freq", "Frequency", 2000.0f, 12000.0f, 6500.0f, "Hz", 5500.0f, 0),
        ParamSpec::continuous ("thr",  "Threshold", -60.0f, 0.0f, -30.0f, "dB"),
        ParamSpec::continuous ("range","Max Reduction", 0.0f, 24.0f, 8.0f, "dB"),
        ParamSpec::choice     ("mode", "Mode", { "Split Band", "Wideband" }, 0),
        ParamSpec::toggle     ("listen", "Listen", false) })
{
}

void DeEsserEffect::prepareInternal (double, int) {}
void DeEsserEffect::reset() { detector.reset(); detector2.reset(); reducer.reset(); env = 0.0f; grDb = 0.0f; }

void DeEsserEffect::process (juce::AudioBuffer<float>& buffer)
{
    const double sr = sampleRate;
    const float freq = juce::jmin (p (Frequency), (float) (sr * 0.45));
    detector.set  (BiquadCoeffs::make (T::BandPass, sr, freq, 1.4));
    detector2.set (BiquadCoeffs::make (T::BandPass, sr, freq, 1.4));
    const float thr = p (Threshold), range = p (Range);
    const bool split = juce::roundToInt (p (Mode)) == 0;
    const bool listen = p (Listen) > 0.5f;
    const float envAtt = msToCoeff (0.5f, sr), envRel = msToCoeff (60.0f, sr);
    const float grAtt = msToCoeff (1.0f, sr), grRel = msToCoeff (50.0f, sr);

    const int n = buffer.getNumSamples();
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    float maxGr = 0.0f;
    constexpr int sub = 16;

    for (int start = 0; start < n; start += sub)
    {
        const int end = juce::jmin (n, start + sub);
        // detection over the sub-block
        for (int i = start; i < end; ++i)
        {
            const float x = R ? 0.5f * (L[i] + R[i]) : L[i];
            const float s = detector2.process (detector.process (x, 0), 0);
            const float a = std::abs (s);
            env = a > env ? a + envAtt * (env - a) : a + envRel * (env - a);
            const float over = gainToDb (env) - thr;
            const float target = juce::jlimit (0.0f, range, over * 0.75f);
            grDb = target + (target > grDb ? grAtt : grRel) * (grDb - target);

            if (listen)
            {
                L[i] = s;
                if (R) R[i] = s;
            }
        }
        maxGr = juce::jmax (maxGr, grDb);
        if (listen) continue;

        if (split)
        {
            reducer.set (BiquadCoeffs::make (T::HighShelf, sr, freq * 0.7, 0.8, -grDb));
            for (int i = start; i < end; ++i)
            {
                L[i] = reducer.process (L[i], 0);
                if (R) R[i] = reducer.process (R[i], 1);
            }
        }
        else
        {
            const float g = dbToGain (-grDb);
            for (int i = start; i < end; ++i) { L[i] *= g; if (R) R[i] *= g; }
        }
    }
    detector.snap(); detector2.snap(); reducer.snap();
    meterGainReduction.store (maxGr);
}

std::vector<EffectPreset> DeEsserEffect::getFactoryPresets() const
{
    return {
        { "Gentle",          { { "freq", 6500 }, { "thr", -28 }, { "range", 5 } } },
        { "Male Voice",      { { "freq", 5000 }, { "thr", -32 }, { "range", 8 } } },
        { "Female Voice",    { { "freq", 7500 }, { "thr", -32 }, { "range", 8 } } },
        { "Aggressive",      { { "freq", 6500 }, { "thr", -40 }, { "range", 14 } } },
    };
}

//==============================================================================
//  Limiter
//==============================================================================
LimiterEffect::LimiterEffect()
    : EffectBase ("limit", "Limiter", {
        ParamSpec::continuous ("gain", "Input Gain", 0.0f, 24.0f, 0.0f, "dB"),
        ParamSpec::continuous ("ceil", "Ceiling", -12.0f, 0.0f, -1.0f, "dB"),
        ParamSpec::continuous ("rel",  "Release", 1.0f, 1000.0f, 80.0f, "ms", 100.0f, 0) })
{
}

void LimiterEffect::prepareInternal (double sr, int)
{
    lookahead = juce::jmax (8, (int) std::round (sr * 0.0015));
    for (auto& b : delayBuf) b.assign ((size_t) lookahead + 1, 0.0f);
    gainBuf.assign ((size_t) lookahead + 1, 1.0f);
}

void LimiterEffect::reset()
{
    for (auto& b : delayBuf) std::fill (b.begin(), b.end(), 0.0f);
    std::fill (gainBuf.begin(), gainBuf.end(), 1.0f);
    pos = 0; current = 1.0f;
}

void LimiterEffect::process (juce::AudioBuffer<float>& buffer)
{
    const float inGain = dbToGain (p (Gain));
    const float ceil = dbToGain (p (Ceiling));
    const float rel = msToCoeff (p (Release), sampleRate);
    const float att = (float) std::exp (-1.0 / (lookahead / 5.0));
    const int len = lookahead + 1;
    const int n = buffer.getNumSamples();
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    float minG = 1.0f;

    for (int i = 0; i < n; ++i)
    {
        const float l = L[i] * inGain, r = (R ? R[i] : L[i]) * inGain;
        const float peak = juce::jmax (std::abs (l), std::abs (r));
        gainBuf[(size_t) pos] = peak > ceil ? ceil / peak : 1.0f;
        delayBuf[0][(size_t) pos] = l;
        delayBuf[1][(size_t) pos] = r;

        float target = 1.0f;
        for (float g : gainBuf) target = juce::jmin (target, g);

        current = target < current ? target + att * (current - target)
                                   : target + rel * (current - target);
        current = juce::jmin (current, 1.0f);

        const int readPos = (pos + 1) % len;    // oldest sample = lookahead delay
        float outL = delayBuf[0][(size_t) readPos] * current;
        float outR = delayBuf[1][(size_t) readPos] * current;
        outL = juce::jlimit (-ceil, ceil, outL);
        outR = juce::jlimit (-ceil, ceil, outR);
        L[i] = outL;
        if (R) R[i] = outR;
        pos = readPos;
        minG = juce::jmin (minG, current);
    }
    meterGainReduction.store (-gainToDb (minG));
}

std::vector<EffectPreset> LimiterEffect::getFactoryPresets() const
{
    return {
        { "Safety (-1 dB)",   { { "gain", 0 },  { "ceil", -1.0f }, { "rel", 80 } } },
        { "Podcast Loud",     { { "gain", 6 },  { "ceil", -1.0f }, { "rel", 60 } } },
        { "Streaming Master", { { "gain", 4 },  { "ceil", -1.0f }, { "rel", 120 } } },
        { "Maximum",          { { "gain", 12 }, { "ceil", -0.3f }, { "rel", 40 } } },
    };
}

} // namespace ethereal

#include "Effects.h"

namespace ethereal
{
using namespace dsp_util;
using T = BiquadCoeffs::Type;

//==============================================================================
//  Reverb  (8-line FDN with Hadamard feedback matrix, input diffusion,
//           per-line damping and gentle delay modulation)
//==============================================================================
ReverbEffect::ReverbEffect()
    : EffectBase ("verb", "Reverb", {
        ParamSpec::continuous ("size",  "Size", 0.0f, 100.0f, 50.0f, "%", -1.0f, 0),
        ParamSpec::continuous ("decay", "Decay", 0.2f, 12.0f, 2.2f, "s", 2.0f, 2),
        ParamSpec::continuous ("pre",   "Pre-Delay", 0.0f, 200.0f, 20.0f, "ms", 40.0f, 0),
        ParamSpec::continuous ("damp",  "Damping", 1000.0f, 20000.0f, 7000.0f, "Hz", 5000.0f, 0),
        ParamSpec::continuous ("lc",    "Low Cut", 20.0f, 1000.0f, 150.0f, "Hz", 200.0f, 0),
        ParamSpec::continuous ("width", "Width", 0.0f, 100.0f, 100.0f, "%", -1.0f, 0),
        ParamSpec::continuous ("mix",   "Mix", 0.0f, 100.0f, 25.0f, "%", -1.0f, 0) })
{
    const float ms[N] = { 31.7f, 37.3f, 41.9f, 47.3f, 53.1f, 59.9f, 67.3f, 73.7f };
    for (int i = 0; i < N; ++i) baseLen[i] = ms[i];
}

float ReverbEffect::Allpass::process (float x) noexcept
{
    const float delayed = d.readInt (len);
    const float y = -g * x + delayed;
    d.push (x + g * y);
    return y;
}

void ReverbEffect::prepareInternal (double sr, int maxBlock)
{
    const int maxLen = (int) (sr * 0.0737 * 1.7) + (int) (sr * 0.004) + 8;
    for (auto& l : lines) l.setMaxDelay (maxLen);
    pre.setMaxDelay ((int) (sr * 0.21));
    const float apMs[4] = { 4.7f, 3.6f, 12.7f, 9.3f };
    for (int i = 0; i < 4; ++i)
    {
        diffusers[i].len = juce::jmax (2, (int) (apMs[i] * 0.001 * sr));
        diffusers[i].d.setMaxDelay (diffusers[i].len + 4);
        diffusers[i].g = i < 2 ? 0.7f : 0.6f;
    }
    dryWet.prepare (maxBlock);
}

void ReverbEffect::reset()
{
    for (auto& l : lines) l.clear();
    pre.clear();
    for (auto& d : diffusers) d.d.clear();
    for (auto& v : lp) v = 0.0f;
    lowCut.reset();
    lfoPhase = 0.0;
}

static inline void hadamard8 (float* x) noexcept
{
    for (int h = 1; h < 8; h <<= 1)
        for (int i = 0; i < 8; i += h << 1)
            for (int j = i; j < i + h; ++j)
            {
                const float a = x[j], b = x[j + h];
                x[j] = a + b; x[j + h] = a - b;
            }
    const float s = 0.35355339f; // 1/sqrt(8)
    for (int i = 0; i < 8; ++i) x[i] *= s;
}

void ReverbEffect::process (juce::AudioBuffer<float>& buffer)
{
    const double sr = sampleRate;
    const float sizeScale = 0.35f + 1.3f * p (Size) * 0.01f;
    const float decay = p (Decay);
    const float preSamples = juce::jmax (2.0f, (float) (p (PreDelay) * 0.001 * sr));
    const float dampA = (float) std::exp (-juce::MathConstants<double>::twoPi * p (Damping) / sr);
    lowCut.setLowpass (p (LowCut), sr);
    const float width = p (Width) * 0.01f;

    float len[N], fbGain[N];
    for (int i = 0; i < N; ++i)
    {
        len[i] = baseLen[i] * 0.001f * (float) sr * sizeScale;
        fbGain[i] = std::pow (10.0f, -3.0f * (len[i] / (float) sr) / decay);
    }
    const float modDepth = (float) (0.0012 * sr);
    const double lfoInc = juce::MathConstants<double>::twoPi * 0.35 / sr;

    dryWet.pushDry (buffer);
    const int n = buffer.getNumSamples();
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int s = 0; s < n; ++s)
    {
        float in = R ? 0.5f * (L[s] + R[s]) : L[s];
        in = lowCut.hp (in, 0);
        pre.push (in);
        float x = pre.read (preSamples);
        for (auto& d : diffusers) x = d.process (x);

        float o[N];
        for (int i = 0; i < N; ++i)
        {
            const float mod = (i & 1) ? (float) std::sin (lfoPhase + i * 0.7853) : (float) std::cos (lfoPhase + i * 0.9);
            o[i] = lines[i].read (len[i] + modDepth * (0.5f + 0.5f * mod));
            lp[i] = o[i] + dampA * (lp[i] - o[i]);
        }
        lfoPhase += lfoInc;
        if (lfoPhase > juce::MathConstants<double>::twoPi) lfoPhase -= juce::MathConstants<double>::twoPi;

        float fb[N];
        for (int i = 0; i < N; ++i) fb[i] = lp[i] * fbGain[i];
        hadamard8 (fb);
        for (int i = 0; i < N; ++i)
        {
            float v = fb[i] + x * ((i & 1) ? -0.5f : 0.5f);
            if (std::abs (v) < 1.0e-18f) v = 0.0f;
            lines[i].push (v);
        }

        const float outL = (o[0] - o[2] + o[4] - o[6]) * 0.5f;
        const float outR = (o[1] - o[3] + o[5] - o[7]) * 0.5f;
        const float mid = 0.5f * (outL + outR), side = 0.5f * (outL - outR) * width;
        L[s] = mid + side;
        if (R) R[s] = mid - side;
    }
    dryWet.mix (buffer, p (Mix) * 0.01f);
}

std::vector<EffectPreset> ReverbEffect::getFactoryPresets() const
{
    return {
        { "Vocal Room",     { { "size", 30 }, { "decay", 0.9f }, { "pre", 10 }, { "damp", 6000 }, { "mix", 15 } } },
        { "Studio Plate",   { { "size", 50 }, { "decay", 1.8f }, { "pre", 25 }, { "damp", 9000 }, { "lc", 200 }, { "mix", 22 } } },
        { "Warm Hall",      { { "size", 75 }, { "decay", 3.2f }, { "pre", 35 }, { "damp", 4500 }, { "mix", 25 } } },
        { "Cathedral",      { { "size", 100 },{ "decay", 8.0f }, { "pre", 60 }, { "damp", 3500 }, { "lc", 250 }, { "mix", 35 } } },
        { "Ethereal Wash",  { { "size", 100 },{ "decay", 12.0f },{ "pre", 90 }, { "damp", 8000 }, { "lc", 300 }, { "mix", 50 } } },
        { "Small Booth",    { { "size", 10 }, { "decay", 0.4f }, { "pre", 0 },  { "damp", 5000 }, { "mix", 10 } } },
    };
}

//==============================================================================
//  Delay
//==============================================================================
DelayEffect::DelayEffect()
    : EffectBase ("delay", "Delay", {
        ParamSpec::continuous ("time",  "Time", 1.0f, 2000.0f, 350.0f, "ms", 300.0f, 0),
        ParamSpec::choice     ("sync",  "Sync", { "Off", "1/2", "1/4", "1/4 T", "1/8 D", "1/8", "1/16" }, 0),
        ParamSpec::continuous ("fb",    "Feedback", 0.0f, 95.0f, 35.0f, "%", -1.0f, 0),
        ParamSpec::toggle     ("pp",    "Ping-Pong", false),
        ParamSpec::continuous ("hc",    "High Cut", 1000.0f, 20000.0f, 6000.0f, "Hz", 5000.0f, 0),
        ParamSpec::continuous ("lc",    "Low Cut", 20.0f, 1000.0f, 120.0f, "Hz", 200.0f, 0),
        ParamSpec::continuous ("width", "Width", 0.0f, 100.0f, 100.0f, "%", -1.0f, 0),
        ParamSpec::continuous ("mix",   "Mix", 0.0f, 100.0f, 25.0f, "%", -1.0f, 0) })
{
}

void DelayEffect::prepareInternal (double sr, int maxBlock)
{
    for (auto& l : line) l.setMaxDelay ((int) (sr * 2.1) + 8);
    delaySamples.reset (sr, 0.15);
    dryWet.prepare (maxBlock);
}

void DelayEffect::reset()
{
    for (auto& l : line) l.clear();
    hc.reset(); lc.reset();
    delaySamples.setCurrentAndTargetValue ((float) (p (Time) * 0.001 * sampleRate));
}

void DelayEffect::process (juce::AudioBuffer<float>& buffer)
{
    const double sr = sampleRate;
    double ms = p (Time);
    const int sync = juce::roundToInt (p (Sync));
    if (sync > 0)
    {
        const double beat = 60000.0 / juce::jlimit (30.0, 300.0, hostBpm.load());
        static const double mult[] = { 0, 2.0, 1.0, 2.0 / 3.0, 0.75, 0.5, 0.25 };
        ms = juce::jmin (2000.0, beat * mult[sync]);
    }
    delaySamples.setTargetValue ((float) juce::jmax (2.0, ms * 0.001 * sr));
    hc.set (BiquadCoeffs::make (T::LowPass, sr, p (HighCut), 0.707));
    lc.set (BiquadCoeffs::make (T::HighPass, sr, p (LowCut), 0.707));
    const float fb = p (Feedback) * 0.01f;
    const bool pingPong = p (PingPong) > 0.5f;
    const float width = p (Width) * 0.01f;

    dryWet.pushDry (buffer);
    const int n = buffer.getNumSamples();
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < n; ++i)
    {
        const float d = delaySamples.getNextValue();
        const float inL = L[i], inR = R ? R[i] : L[i];
        float dl = line[0].read (d), dr = line[1].read (d);
        const float fl = lc.process (hc.process (dl, 0), 0);
        const float fr = lc.process (hc.process (dr, 1), 1);

        if (pingPong)
        {
            line[0].push (0.5f * (inL + inR) + fr * fb);
            line[1].push (fl * fb);
        }
        else
        {
            line[0].push (inL + fl * fb);
            line[1].push (inR + fr * fb);
        }

        const float mid = 0.5f * (dl + dr), side = 0.5f * (dl - dr) * width;
        L[i] = mid + side;
        if (R) R[i] = mid - side;
    }
    hc.snap(); lc.snap();
    dryWet.mix (buffer, p (Mix) * 0.01f);
}

std::vector<EffectPreset> DelayEffect::getFactoryPresets() const
{
    return {
        { "Slapback",        { { "time", 110 }, { "fb", 10 }, { "mix", 18 }, { "hc", 5000 } } },
        { "Quarter Echo",    { { "sync", 2 }, { "fb", 30 }, { "mix", 20 } } },
        { "Ping-Pong Eighths",{ { "sync", 5 }, { "fb", 40 }, { "pp", 1 }, { "mix", 22 } } },
        { "Dub Space",       { { "sync", 4 }, { "fb", 70 }, { "hc", 2500 }, { "lc", 300 }, { "mix", 30 } } },
        { "Distant Voice",   { { "time", 450 }, { "fb", 55 }, { "hc", 3000 }, { "mix", 25 }, { "pp", 1 } } },
    };
}

//==============================================================================
//  Chorus
//==============================================================================
ChorusEffect::ChorusEffect()
    : EffectBase ("chorus", "Chorus", {
        ParamSpec::continuous ("rate",  "Rate", 0.05f, 5.0f, 0.8f, "Hz", 1.0f, 2),
        ParamSpec::continuous ("depth", "Depth", 0.0f, 100.0f, 50.0f, "%", -1.0f, 0),
        ParamSpec::continuous ("delay", "Delay", 5.0f, 30.0f, 12.0f, "ms"),
        ParamSpec::continuous ("fb",    "Feedback", -90.0f, 90.0f, 0.0f, "%", -1.0f, 0),
        ParamSpec::choice     ("voices","Voices", { "1", "2", "3" }, 1),
        ParamSpec::continuous ("mix",   "Mix", 0.0f, 100.0f, 50.0f, "%", -1.0f, 0) })
{
}

void ChorusEffect::prepareInternal (double sr, int maxBlock)
{
    for (auto& l : line) l.setMaxDelay ((int) (sr * 0.05) + 8);
    dryWet.prepare (maxBlock);
}

void ChorusEffect::reset()
{
    for (auto& l : line) l.clear();
    phase = 0.0; fb[0] = fb[1] = 0.0f;
}

void ChorusEffect::process (juce::AudioBuffer<float>& buffer)
{
    const double sr = sampleRate;
    const double inc = p (Rate) / sr;
    const float base = (float) (p (Delay) * 0.001 * sr);
    const float depth = (float) (p (Depth) * 0.01 * 0.004 * sr);
    const float feedback = p (Feedback) * 0.01f;
    const int voices = juce::roundToInt (p (Voices)) + 1;
    const float voiceGain = 1.0f / std::sqrt ((float) voices);

    dryWet.pushDry (buffer);
    const int n = buffer.getNumSamples();
    float* ch[2] = { buffer.getWritePointer (0), buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr };

    for (int i = 0; i < n; ++i)
    {
        const float inL = ch[0][i], inR = ch[1] ? ch[1][i] : ch[0][i];
        const float in[2] = { inL, inR };
        float out[2] = {};
        for (int c = 0; c < 2; ++c)
        {
            line[c].push (in[c] + fb[c] * feedback);
            float sum = 0.0f;
            for (int v = 0; v < voices; ++v)
            {
                const double ph = phase + (double) v / voices + c * 0.25;
                const float lfo = 0.5f + 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * ph);
                sum += line[c].read (base + depth * lfo);
            }
            out[c] = sum * voiceGain;
            fb[c] = out[c];
        }
        phase += inc;
        if (phase >= 1.0) phase -= 1.0;
        ch[0][i] = out[0];
        if (ch[1]) ch[1][i] = out[1];
    }
    dryWet.mix (buffer, p (Mix) * 0.01f);
}

std::vector<EffectPreset> ChorusEffect::getFactoryPresets() const
{
    return {
        { "Subtle Width",   { { "rate", 0.4f }, { "depth", 30 }, { "delay", 10 }, { "mix", 30 } } },
        { "Vocal Double",   { { "rate", 0.9f }, { "depth", 45 }, { "delay", 18 }, { "voices", 2 }, { "mix", 45 } } },
        { "Lush 80s",       { { "rate", 0.6f }, { "depth", 80 }, { "delay", 14 }, { "fb", 25 }, { "mix", 50 } } },
        { "Flanger-ish",    { { "rate", 0.2f }, { "depth", 70 }, { "delay", 5 },  { "fb", 70 }, { "voices", 0 }, { "mix", 50 } } },
    };
}

} // namespace ethereal

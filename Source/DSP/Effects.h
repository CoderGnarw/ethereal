#pragma once

#include "EffectBase.h"
#include "Biquad.h"

namespace ethereal
{

//==============================================================================
//  Shared building blocks
//==============================================================================

/** Delay-line based pitch shifter (two crossfaded read taps). Real-time, low CPU. */
struct PitchShifterCore
{
    DelayLine line[2];
    double phase = 0.0;
    double sr = 48000.0;
    float maxWindow = 4096.0f;

    void prepare (double sampleRate, float maxWindowMs = 120.0f);
    void reset();
    /** ratio = output/input frequency, windowSamples = grain length. */
    void process (float& l, float& r, float ratio, float windowSamples) noexcept;
};

/** YIN pitch detector running on a 4x decimated mono signal. */
struct PitchDetector
{
    void prepare (double sampleRate);
    void reset();
    /** Push one input sample; returns true when a new estimate is available. */
    bool push (float x) noexcept;
    float getFrequency() const noexcept   { return frequency; }   // 0 = unvoiced
    float getConfidence() const noexcept  { return confidence; }

private:
    void analyse() noexcept;
    double sr = 48000.0, decimatedRate = 12000.0;
    int decimation = 4, decimCounter = 0, hopCounter = 0;
    Biquad aa1, aa2;
    std::vector<float> ring, frame, diff;
    int ringPos = 0;
    static constexpr int windowSize = 384;   // ~32 ms at 12 kHz
    static constexpr int hop = 48;
    int minLag = 12, maxLag = 180;
    float frequency = 0.0f, confidence = 0.0f;
};

//==============================================================================
//  Effects
//==============================================================================

class EqEffect : public EffectBase
{
public:
    enum { HPF, LowFreq, LowGain, P1Freq, P1Gain, P1Q, P2Freq, P2Gain, P2Q, HighFreq, HighGain, Output, NumParams };
    EqEffect();
    void reset() override;
    void process (juce::AudioBuffer<float>&) override;
    DisplayKind getDisplayKind() const override { return DisplayKind::EqCurve; }
    double getMagnitudeForFrequency (double f) const override;
    std::vector<EffectPreset> getFactoryPresets() const override;
protected:
    void prepareInternal (double, int) override;
private:
    void updateCoeffs (BiquadCoeffs out[6], double sr) const;
    Biquad filters[6];
    float lastParams[NumParams] {};
    juce::SmoothedValue<float> outGain;
};

class CompressorEffect : public EffectBase
{
public:
    enum { Threshold, Ratio, Attack, Release, Knee, Makeup, AutoMakeup, Mix, NumParams };
    CompressorEffect();
    void reset() override;
    void process (juce::AudioBuffer<float>&) override;
    DisplayKind getDisplayKind() const override { return DisplayKind::GainReduction; }
    std::vector<EffectPreset> getFactoryPresets() const override;
protected:
    void prepareInternal (double, int) override;
private:
    float envDb = 0.0f;   // smoothed gain reduction in dB
    dsp_util::DryWet dryWet;
};

class GateEffect : public EffectBase
{
public:
    enum { Threshold, Range, Attack, Hold, Release, Hysteresis, SidechainHPF, NumParams };
    GateEffect();
    void reset() override;
    void process (juce::AudioBuffer<float>&) override;
    DisplayKind getDisplayKind() const override { return DisplayKind::GainReduction; }
    std::vector<EffectPreset> getFactoryPresets() const override;
protected:
    void prepareInternal (double, int) override;
private:
    float env = 0.0f, gain = 1.0f;
    int holdCounter = 0;
    bool open = false;
    Biquad scHpf;
};

class DeEsserEffect : public EffectBase
{
public:
    enum { Frequency, Threshold, Range, Mode, Listen, NumParams };
    DeEsserEffect();
    void reset() override;
    void process (juce::AudioBuffer<float>&) override;
    DisplayKind getDisplayKind() const override { return DisplayKind::GainReduction; }
    std::vector<EffectPreset> getFactoryPresets() const override;
protected:
    void prepareInternal (double, int) override;
private:
    Biquad detector, detector2, reducer;
    float env = 0.0f, grDb = 0.0f;
};

class LimiterEffect : public EffectBase
{
public:
    enum { Gain, Ceiling, Release, NumParams };
    LimiterEffect();
    void reset() override;
    void process (juce::AudioBuffer<float>&) override;
    int getLatencySamples() const override { return lookahead; }
    DisplayKind getDisplayKind() const override { return DisplayKind::GainReduction; }
    std::vector<EffectPreset> getFactoryPresets() const override;
protected:
    void prepareInternal (double, int) override;
private:
    int lookahead = 64;
    std::vector<float> delayBuf[2], gainBuf;
    int pos = 0;
    float current = 1.0f;
};

class ReverbEffect : public EffectBase
{
public:
    enum { Size, Decay, PreDelay, Damping, LowCut, Width, Mix, NumParams };
    ReverbEffect();
    void reset() override;
    void process (juce::AudioBuffer<float>&) override;
    double getTailSeconds() const override { return 10.0; }
    std::vector<EffectPreset> getFactoryPresets() const override;
protected:
    void prepareInternal (double, int) override;
private:
    static constexpr int N = 8;
    DelayLine lines[N];
    DelayLine pre;
    struct Allpass { DelayLine d; int len = 100; float g = 0.6f; float process (float x) noexcept; } diffusers[4];
    float lp[N] {};
    float baseLen[N] {};
    double lfoPhase = 0.0;
    OnePole lowCut;
    dsp_util::DryWet dryWet;
};

class DelayEffect : public EffectBase
{
public:
    enum { Time, Sync, Feedback, PingPong, HighCut, LowCut, Width, Mix, NumParams };
    DelayEffect();
    void reset() override;
    void process (juce::AudioBuffer<float>&) override;
    double getTailSeconds() const override { return 8.0; }
    std::vector<EffectPreset> getFactoryPresets() const override;
protected:
    void prepareInternal (double, int) override;
private:
    DelayLine line[2];
    Biquad hc, lc;
    juce::SmoothedValue<float> delaySamples;
    dsp_util::DryWet dryWet;
};

class ChorusEffect : public EffectBase
{
public:
    enum { Rate, Depth, Delay, Feedback, Voices, Mix, NumParams };
    ChorusEffect();
    void reset() override;
    void process (juce::AudioBuffer<float>&) override;
    std::vector<EffectPreset> getFactoryPresets() const override;
protected:
    void prepareInternal (double, int) override;
private:
    DelayLine line[2];
    double phase = 0.0;
    float fb[2] {};
    dsp_util::DryWet dryWet;
};

class SaturationEffect : public EffectBase
{
public:
    enum { Drive, Type, Tone, Output, Mix, NumParams };
    SaturationEffect();
    void reset() override;
    void process (juce::AudioBuffer<float>&) override;
    int getLatencySamples() const override;
    std::vector<EffectPreset> getFactoryPresets() const override;
protected:
    void prepareInternal (double, int) override;
private:
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    Biquad tilt, dcBlock;
    dsp_util::DryWet dryWet;
};

class PitchShiftEffect : public EffectBase
{
public:
    enum { Semitones, Cents, Grain, Mix, NumParams };
    PitchShiftEffect();
    void reset() override;
    void process (juce::AudioBuffer<float>&) override;
    std::vector<EffectPreset> getFactoryPresets() const override;
protected:
    void prepareInternal (double, int) override;
private:
    PitchShifterCore core;
    dsp_util::DryWet dryWet;
};

class RadioEffect : public EffectBase
{
public:
    enum { Mode, LowCut, HighCut, Drive, Noise, Mix, NumParams };
    RadioEffect();
    void reset() override;
    void process (juce::AudioBuffer<float>&) override;
    std::vector<EffectPreset> getFactoryPresets() const override;
protected:
    void prepareInternal (double, int) override;
private:
    Biquad hp1, hp2, lp1, lp2, mid;
    juce::Random rng;
    float crackleEnv = 0.0f;
    dsp_util::DryWet dryWet;
};

class TuneEffect : public EffectBase
{
public:
    enum { Key, Scale, Speed, Amount, Mix, NumParams };
    TuneEffect();
    void reset() override;
    void process (juce::AudioBuffer<float>&) override;
    DisplayKind getDisplayKind() const override { return DisplayKind::Pitch; }
    std::vector<EffectPreset> getFactoryPresets() const override;
    static float nearestScaleFrequency (float freq, int key, int scale);
protected:
    void prepareInternal (double, int) override;
private:
    PitchDetector detector;
    PitchShifterCore core;
    float logRatio = 0.0f, targetLogRatio = 0.0f;
    float window = 1024.0f;
    float lastDetected = 0.0f;
    int unvoicedCount = 0;
    dsp_util::DryWet dryWet;
};

} // namespace ethereal

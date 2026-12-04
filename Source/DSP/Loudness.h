#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "Biquad.h"
#include <atomic>
#include <array>

namespace ethereal
{

/** ITU-R BS.1770-4 / EBU R128 loudness meter.
    Feed it from the audio thread; read momentary / short-term / integrated
    values from any thread. */
class LoudnessMeter
{
public:
    void prepare (double sampleRate);
    void reset();
    void process (const float* left, const float* right, int numSamples) noexcept;

    float getMomentary() const noexcept  { return momentary.load(); }
    float getShortTerm() const noexcept  { return shortTerm.load(); }
    float getIntegrated() const noexcept { return integrated.load(); }

    /** Integrated loudness (LUFS) of an entire buffer. Returns -70 or lower for silence. */
    static float measureIntegrated (const juce::AudioBuffer<float>& buffer, double sampleRate);

private:
    void finishBin() noexcept;
    static float powerToLufs (double p) noexcept { return p <= 1.0e-12 ? -120.0f : (float) (-0.691 + 10.0 * std::log10 (p)); }

    Biquad pre, rlb;
    double sr = 48000.0;
    int binLength = 4800, binCount = 0;
    double binSum = 0.0;
    std::array<double, 30> bins {};
    int binIndex = 0, binsFilled = 0;

    static constexpr int histSize = 1000;     // -70 .. +30 LUFS in 0.1 steps
    std::array<int, histSize> histCount {};
    std::array<double, histSize> histPower {};

    std::atomic<float> momentary { -120.0f }, shortTerm { -120.0f }, integrated { -120.0f };
};

} // namespace ethereal

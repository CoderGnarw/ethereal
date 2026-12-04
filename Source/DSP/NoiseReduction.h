#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <functional>
#include <vector>

namespace ethereal::noise
{

/** Return false from the callback to cancel. Progress is 0..1. */
using ProgressFn = std::function<bool (float)>;

//==============================================================================
//  AI noise reduction (RNNoise recurrent neural network, 48 kHz internally)
//==============================================================================
/** Removes background noise from speech. amount 0..1 blends dry/denoised. */
bool aiDenoise (juce::AudioBuffer<float>& audio, double sampleRate, float amount, const ProgressFn& progress = {});

//==============================================================================
//  Spectral noise reduction (noise-profile subtraction)
//==============================================================================
struct SpectralSettings
{
    float reductionDb = 18.0f;  // how far noise gets pushed down (max attenuation)
    float sensitivity = 1.5f;   // over-subtraction factor (higher = more aggressive)
    float smoothing   = 0.5f;   // 0..1 temporal smoothing, reduces "musical noise"
};

using NoiseProfile = std::vector<float>;   // average magnitude per FFT bin

constexpr int spectralFftOrder = 11;       // 2048 point FFT
constexpr int spectralFftSize = 1 << spectralFftOrder;

/** Learn a noise profile from audio that contains only noise. */
NoiseProfile learnProfile (const juce::AudioBuffer<float>& noiseOnly);

/** Estimate a noise profile automatically from the quietest parts of the audio. */
NoiseProfile estimateProfile (const juce::AudioBuffer<float>& audio);

bool spectralDenoise (juce::AudioBuffer<float>& audio, const NoiseProfile& profile,
                      const SpectralSettings& settings, const ProgressFn& progress = {});

} // namespace ethereal::noise

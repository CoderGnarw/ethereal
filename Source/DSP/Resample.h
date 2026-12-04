#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace ethereal
{

/** High quality offline sample-rate conversion of a whole buffer (windowed sinc). */
inline juce::AudioBuffer<float> resampleBuffer (const juce::AudioBuffer<float>& in, double fromRate, double toRate)
{
    if (std::abs (fromRate - toRate) < 0.5 || in.getNumSamples() == 0)
        return in;

    const double ratio = fromRate / toRate;       // input samples per output sample
    const int outLen = (int) std::ceil (in.getNumSamples() / ratio);
    juce::AudioBuffer<float> out (in.getNumChannels(), outLen);
    out.clear();

    for (int ch = 0; ch < in.getNumChannels(); ++ch)
    {
        juce::WindowedSincInterpolator interp;
        // pad the input so the interpolator can flush its history
        std::vector<float> src ((size_t) in.getNumSamples() + 256, 0.0f);
        std::memcpy (src.data(), in.getReadPointer (ch), sizeof (float) * (size_t) in.getNumSamples());
        interp.process (ratio, src.data(), out.getWritePointer (ch), outLen, (int) src.size(), 0);
    }
    return out;
}

} // namespace ethereal

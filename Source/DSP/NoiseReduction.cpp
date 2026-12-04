#include "NoiseReduction.h"
#include "Resample.h"
#include <juce_dsp/juce_dsp.h>

extern "C" {
#include <rnnoise.h>
}

namespace ethereal::noise
{

//==============================================================================
bool aiDenoise (juce::AudioBuffer<float>& audio, double sampleRate, float amount, const ProgressFn& progress)
{
    constexpr double rnRate = 48000.0;
    const int frameSize = rnnoise_get_frame_size();   // 480
    amount = juce::jlimit (0.0f, 1.0f, amount);

    juce::AudioBuffer<float> work = resampleBuffer (audio, sampleRate, rnRate);
    const int len = work.getNumSamples();
    const int numCh = work.getNumChannels();

    std::vector<float> in ((size_t) frameSize), out ((size_t) frameSize);
    juce::AudioBuffer<float> result (numCh, len);
    result.clear();

    const int totalFrames = (len + frameSize) / frameSize + 1;
    int framesDone = 0;

    for (int ch = 0; ch < numCh; ++ch)
    {
        DenoiseState* st = rnnoise_create (nullptr);
        if (st == nullptr) return false;

        const float* src = work.getReadPointer (ch);
        float* dst = result.getWritePointer (ch);
        // RNNoise output lags its input by one frame -> run one extra frame and skip it
        const int latency = frameSize;

        for (int pos = 0; pos < len + latency; pos += frameSize)
        {
            for (int i = 0; i < frameSize; ++i)
            {
                const int idx = pos + i;
                in[(size_t) i] = idx < len ? src[idx] * 32768.0f : 0.0f;
            }
            rnnoise_process_frame (st, out.data(), in.data());

            for (int i = 0; i < frameSize; ++i)
            {
                const int outIdx = pos + i - latency;
                if (outIdx >= 0 && outIdx < len)
                    dst[outIdx] = out[(size_t) i] / 32768.0f;
            }

            if (progress && (++framesDone % 200) == 0)
                if (! progress (juce::jmin (0.99f, (float) framesDone / (float) (totalFrames * numCh))))
                {
                    rnnoise_destroy (st);
                    return false;
                }
        }
        rnnoise_destroy (st);
    }

    juce::AudioBuffer<float> denoised = resampleBuffer (result, rnRate, sampleRate);
    const int n = juce::jmin (audio.getNumSamples(), denoised.getNumSamples());
    for (int ch = 0; ch < audio.getNumChannels(); ++ch)
    {
        auto* d = audio.getWritePointer (ch);
        const auto* w = denoised.getReadPointer (juce::jmin (ch, denoised.getNumChannels() - 1));
        for (int i = 0; i < n; ++i)
            d[i] = d[i] * (1.0f - amount) + w[i] * amount;
    }
    if (progress) progress (1.0f);
    return true;
}

//==============================================================================
namespace
{
    constexpr int N = spectralFftSize;
    constexpr int hop = N / 4;
    constexpr int bins = N / 2 + 1;

    std::vector<float> makeHann()
    {
        std::vector<float> w ((size_t) N);
        for (int i = 0; i < N; ++i)
            w[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) N);
        return w;
    }

    /** Calls fn(frameMagnitudes) for every analysis frame of a mono mixdown. */
    template <typename Fn>
    void forEachFrameMagnitude (const juce::AudioBuffer<float>& audio, Fn&& fn)
    {
        juce::dsp::FFT fft (spectralFftOrder);
        const auto window = makeHann();
        std::vector<float> data ((size_t) N * 2);
        std::vector<float> mags ((size_t) bins);
        const int len = audio.getNumSamples();
        const int numCh = audio.getNumChannels();

        for (int start = 0; start + N <= juce::jmax (len, N); start += hop)
        {
            std::fill (data.begin(), data.end(), 0.0f);
            for (int i = 0; i < N; ++i)
            {
                const int idx = start + i;
                float v = 0.0f;
                if (idx < len)
                    for (int ch = 0; ch < numCh; ++ch) v += audio.getSample (ch, idx);
                data[(size_t) i] = v / (float) numCh * window[(size_t) i];
            }
            fft.performRealOnlyForwardTransform (data.data());
            for (int k = 0; k < bins; ++k)
                mags[(size_t) k] = std::hypot (data[(size_t) (2 * k)], data[(size_t) (2 * k + 1)]);
            fn (mags);
            if (start + N >= len) break;
        }
    }
}

NoiseProfile learnProfile (const juce::AudioBuffer<float>& noiseOnly)
{
    NoiseProfile profile ((size_t) bins, 0.0f);
    int frames = 0;
    forEachFrameMagnitude (noiseOnly, [&] (const std::vector<float>& m)
    {
        for (int k = 0; k < bins; ++k) profile[(size_t) k] += m[(size_t) k];
        ++frames;
    });
    if (frames > 0)
        for (auto& v : profile) v /= (float) frames;
    return profile;
}

NoiseProfile estimateProfile (const juce::AudioBuffer<float>& audio)
{
    std::vector<std::vector<float>> frames;
    std::vector<std::pair<double, int>> energies;
    forEachFrameMagnitude (audio, [&] (const std::vector<float>& m)
    {
        double e = 0.0;
        for (float v : m) e += (double) v * v;
        if (e > 1.0e-10)   // ignore digital silence
        {
            energies.push_back ({ e, (int) frames.size() });
            frames.push_back (m);
        }
    });

    NoiseProfile profile ((size_t) bins, 0.0f);
    if (frames.empty()) return profile;

    std::sort (energies.begin(), energies.end());
    const int use = juce::jlimit (1, (int) energies.size(), juce::jmax (4, (int) energies.size() / 10));
    for (int i = 0; i < use; ++i)
        for (int k = 0; k < bins; ++k)
            profile[(size_t) k] += frames[(size_t) energies[(size_t) i].second][(size_t) k];
    for (auto& v : profile) v /= (float) use;
    return profile;
}

bool spectralDenoise (juce::AudioBuffer<float>& audio, const NoiseProfile& profile,
                      const SpectralSettings& s, const ProgressFn& progress)
{
    if ((int) profile.size() != bins) return false;

    juce::dsp::FFT fft (spectralFftOrder);
    const auto window = makeHann();
    const float floorGain = std::pow (10.0f, -s.reductionDb / 20.0f);
    const float sens = juce::jmax (0.1f, s.sensitivity);
    const float smooth = juce::jlimit (0.0f, 0.95f, s.smoothing);
    const float norm = 1.0f / 1.5f;   // Hann^2 at 75 % overlap sums to 1.5

    const int len = audio.getNumSamples();
    const int numCh = audio.getNumChannels();
    std::vector<float> data ((size_t) N * 2);
    std::vector<float> gains ((size_t) bins), prevGains ((size_t) bins), smoothed ((size_t) bins);
    const int totalFrames = (len + N) / hop + 1;
    int framesDone = 0;

    for (int ch = 0; ch < numCh; ++ch)
    {
        // pad by N on both sides to get full overlap-add coverage
        std::vector<float> in ((size_t) (len + 2 * N), 0.0f), out ((size_t) (len + 2 * N), 0.0f);
        std::memcpy (in.data() + N, audio.getReadPointer (ch), sizeof (float) * (size_t) len);
        std::fill (prevGains.begin(), prevGains.end(), 1.0f);

        for (int start = 0; start + N <= (int) in.size(); start += hop)
        {
            std::fill (data.begin(), data.end(), 0.0f);
            for (int i = 0; i < N; ++i)
                data[(size_t) i] = in[(size_t) (start + i)] * window[(size_t) i];

            fft.performRealOnlyForwardTransform (data.data());

            for (int k = 0; k < bins; ++k)
            {
                const float mag = std::hypot (data[(size_t) (2 * k)], data[(size_t) (2 * k + 1)]);
                float g = 1.0f - sens * profile[(size_t) k] / (mag + 1.0e-9f);
                g = juce::jmax (floorGain, g);
                // fast attack (let speech through), smoothed release
                g = g > prevGains[(size_t) k] ? g : smooth * prevGains[(size_t) k] + (1.0f - smooth) * g;
                gains[(size_t) k] = g;
            }
            prevGains = gains;

            // frequency smoothing (3-tap)
            for (int k = 0; k < bins; ++k)
            {
                const float a = gains[(size_t) juce::jmax (0, k - 1)], b = gains[(size_t) k], c = gains[(size_t) juce::jmin (bins - 1, k + 1)];
                smoothed[(size_t) k] = 0.25f * a + 0.5f * b + 0.25f * c;
            }

            for (int k = 0; k < bins; ++k)
            {
                data[(size_t) (2 * k)]     *= smoothed[(size_t) k];
                data[(size_t) (2 * k + 1)] *= smoothed[(size_t) k];
                if (k > 0 && k < N / 2)
                {
                    data[(size_t) (2 * (N - k))]     *= smoothed[(size_t) k];
                    data[(size_t) (2 * (N - k) + 1)] *= smoothed[(size_t) k];
                }
            }

            fft.performRealOnlyInverseTransform (data.data());
            for (int i = 0; i < N; ++i)
                out[(size_t) (start + i)] += data[(size_t) i] * window[(size_t) i] * norm;

            if (progress && (++framesDone % 64) == 0)
                if (! progress (juce::jmin (0.99f, (float) framesDone / (float) (totalFrames * numCh))))
                    return false;
        }

        std::memcpy (audio.getWritePointer (ch), out.data() + N, sizeof (float) * (size_t) len);
    }
    if (progress) progress (1.0f);
    return true;
}

} // namespace ethereal::noise

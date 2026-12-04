// Headless DSP sanity tests for Ethereal. Run: ./EtherealTests
#include <juce_core/juce_core.h>
#include "DSP/EffectFactory.h"
#include "DSP/Effects.h"
#include "DSP/Loudness.h"
#include "DSP/NoiseReduction.h"
#include "DSP/Resample.h"

using namespace ethereal;

static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { ++failures; std::cout << "  FAIL: " << msg << "\n"; } } while (0)

static juce::AudioBuffer<float> makeVoiceLike (double sr, double seconds, float noiseLevel)
{
    juce::Random rng (42);
    const int n = (int) (sr * seconds);
    juce::AudioBuffer<float> b (2, n);
    double ph = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr;
        const double f0 = 180.0 + 30.0 * std::sin (t * 3.0);
        ph += juce::MathConstants<double>::twoPi * f0 / sr;
        const double env = (std::fmod (t, 1.0) < 0.6) ? 1.0 : 0.0;   // phrases with pauses
        double v = 0.0;
        for (int h = 1; h <= 8; ++h) v += std::sin (ph * h) / h;
        const float s = (float) (0.25 * env * v) + noiseLevel * (rng.nextFloat() * 2.0f - 1.0f);
        b.setSample (0, i, s); b.setSample (1, i, s);
    }
    return b;
}

static float rms (const juce::AudioBuffer<float>& b, int start = 0, int len = -1)
{
    if (len < 0) len = b.getNumSamples() - start;
    return b.getRMSLevel (0, start, len);
}

int main()
{
    juce::ScopedJuceInitialiser_GUI* noGui = nullptr; juce::ignoreUnused (noGui);
    const double sr = 48000.0;
    const int block = 480;

    std::cout << "== Effects stability\n";
    for (auto& info : EffectFactory::getAll())
    {
        auto fx = EffectFactory::create (info.id);
        CHECK (fx != nullptr, "create " << info.id);
        fx->prepare (sr, block);

        auto presets = fx->getFactoryPresets();
        presets.insert (presets.begin(), EffectPreset { "Default", {} });
        for (auto& preset : presets)
        {
            fx->applyPreset (preset);
            fx->reset();
            auto audio = makeVoiceLike (sr, 2.0, 0.01f);
            bool finite = true;
            float peak = 0.0f;
            juce::AudioBuffer<float> chunk (2, block);
            for (int pos = 0; pos + block <= audio.getNumSamples(); pos += block)
            {
                for (int c = 0; c < 2; ++c) chunk.copyFrom (c, 0, audio, c, pos, block);
                fx->process (chunk);
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < block; ++i)
                    {
                        const float v = chunk.getSample (c, i);
                        if (! std::isfinite (v)) finite = false;
                        peak = juce::jmax (peak, std::abs (v));
                    }
            }
            CHECK (finite, info.id << " / " << preset.name << " produced NaN/Inf");
            CHECK (peak < 8.0f, info.id << " / " << preset.name << " peak too high: " << peak);
            std::cout << "  " << info.id.paddedRight (' ', 7) << " " << preset.name.paddedRight (' ', 24)
                      << " peak " << juce::String (peak, 3) << "\n";
        }

        // state round trip
        auto state = fx->getState();
        auto fx2 = EffectFactory::create (info.id);
        fx2->setState (state);
        for (int i = 0; i < fx->getNumParams(); ++i)
            CHECK (std::abs (fx->getParam (i) - fx2->getParam (i)) < 1.0e-4f, "state round-trip " << info.id);
    }

    std::cout << "== Limiter ceiling\n";
    {
        LimiterEffect lim;
        lim.prepare (sr, block);
        lim.setParam (LimiterEffect::Gain, 18.0f);
        lim.setParam (LimiterEffect::Ceiling, -1.0f);
        auto audio = makeVoiceLike (sr, 1.0, 0.0f);
        float peak = 0.0f;
        juce::AudioBuffer<float> chunk (2, block);
        for (int pos = 0; pos + block <= audio.getNumSamples(); pos += block)
        {
            for (int c = 0; c < 2; ++c) chunk.copyFrom (c, 0, audio, c, pos, block);
            lim.process (chunk);
            peak = juce::jmax (peak, chunk.getMagnitude (0, block));
        }
        std::cout << "  peak " << juce::Decibels::gainToDecibels (peak) << " dBFS\n";
        CHECK (peak <= juce::Decibels::decibelsToGain (-1.0f) + 1.0e-4f, "limiter exceeded ceiling");
    }

    std::cout << "== Pitch detection / tune\n";
    {
        PitchDetector det;
        det.prepare (sr);
        float last = 0.0f;
        for (int i = 0; i < (int) sr; ++i)
        {
            const float x = 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * i / sr)
                          + 0.2f * (float) std::sin (juce::MathConstants<double>::twoPi * 440.0 * i / sr);
            if (det.push (x)) last = det.getFrequency();
        }
        std::cout << "  detected " << last << " Hz (expected 220)\n";
        CHECK (std::abs (last - 220.0f) < 2.0f, "pitch detector");
        CHECK (std::abs (TuneEffect::nearestScaleFrequency (450.0f, 0, 0) - 440.0f) < 0.1f, "nearest chromatic");
        CHECK (std::abs (TuneEffect::nearestScaleFrequency (466.0f, 0, 1) - 440.0f) < 0.1f
            || std::abs (TuneEffect::nearestScaleFrequency (466.0f, 0, 1) - 493.88f) < 0.1f, "nearest C major");
    }

    std::cout << "== Loudness\n";
    {
        juce::AudioBuffer<float> sine (2, (int) (sr * 5));
        const float a = juce::Decibels::decibelsToGain (-20.0f);
        for (int i = 0; i < sine.getNumSamples(); ++i)
        {
            const float v = a * (float) std::sin (juce::MathConstants<double>::twoPi * 1000.0 * i / sr);
            sine.setSample (0, i, v); sine.setSample (1, i, v);
        }
        const float lufs = LoudnessMeter::measureIntegrated (sine, sr);
        std::cout << "  1 kHz @ -20 dBFS stereo -> " << lufs << " LUFS (expected ~ -20)\n";
        CHECK (std::abs (lufs + 20.0f) < 0.3f, "LUFS accuracy");
    }

    std::cout << "== Spectral denoise identity + reduction\n";
    {
        auto audio = makeVoiceLike (sr, 3.0, 0.0f);
        auto copy = audio;
        noise::NoiseProfile zero ((size_t) noise::spectralFftSize / 2 + 1, 0.0f);
        noise::spectralDenoise (copy, zero, {});
        float maxErr = 0.0f;
        for (int i = 0; i < audio.getNumSamples(); ++i)
            maxErr = juce::jmax (maxErr, std::abs (audio.getSample (0, i) - copy.getSample (0, i)));
        std::cout << "  identity max error " << maxErr << "\n";
        CHECK (maxErr < 1.0e-3f, "spectral identity");

        auto noisy = makeVoiceLike (sr, 3.0, 0.03f);
        const int pauseStart = (int) (sr * 0.7), pauseLen = (int) (sr * 0.25);
        const float before = rms (noisy, pauseStart, pauseLen);
        auto profile = noise::estimateProfile (noisy);
        noise::spectralDenoise (noisy, profile, {});
        const float after = rms (noisy, pauseStart, pauseLen);
        std::cout << "  noise in pause: " << juce::Decibels::gainToDecibels (before) << " dB -> "
                  << juce::Decibels::gainToDecibels (after) << " dB\n";
        CHECK (after < before * 0.3f, "spectral reduction");
    }

    std::cout << "== AI denoise (RNNoise)\n";
    {
        for (double rate : { 48000.0, 44100.0 })
        {
            auto noisy = makeVoiceLike (rate, 3.0, 0.03f);
            const int pauseStart = (int) (rate * 0.7), pauseLen = (int) (rate * 0.25);
            const float before = rms (noisy, pauseStart, pauseLen);
            const float voiceBefore = rms (noisy, (int) (rate * 0.1), (int) (rate * 0.4));
            const bool ok = noise::aiDenoise (noisy, rate, 1.0f);
            const float after = rms (noisy, pauseStart, pauseLen);
            const float voiceAfter = rms (noisy, (int) (rate * 0.1), (int) (rate * 0.4));
            std::cout << "  @" << rate << " noise " << juce::Decibels::gainToDecibels (before) << " -> "
                      << juce::Decibels::gainToDecibels (after) << " dB, voice "
                      << juce::Decibels::gainToDecibels (voiceBefore) << " -> " << juce::Decibels::gainToDecibels (voiceAfter) << " dB\n";
            CHECK (ok, "aiDenoise ran");
            CHECK (after < before * 0.5f, "ai reduction");
        }
    }

    std::cout << "== Resampler\n";
    {
        juce::AudioBuffer<float> b (1, 44100);
        for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, (float) std::sin (juce::MathConstants<double>::twoPi * 440.0 * i / 44100.0));
        auto r = resampleBuffer (b, 44100.0, 48000.0);
        std::cout << "  44100 -> 48000: " << r.getNumSamples() << " samples, rms " << rms (r, 1000, 40000) << "\n";
        CHECK (std::abs (r.getNumSamples() - 48000) <= 2, "resample length");
        CHECK (std::abs (rms (r, 1000, 40000) - 0.7071f) < 0.01f, "resample level");
    }

    std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\nTESTS FAILED: " + std::to_string (failures) + "\n");
    return failures == 0 ? 0 : 1;
}

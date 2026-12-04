#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_data_structures/juce_data_structures.h>
#include <atomic>
#include <vector>

namespace ethereal
{

//==============================================================================
/** Describes one parameter of an effect. Used to build host parameters (VST3),
    the generic knob editor and preset / project serialisation. */
struct ParamSpec
{
    juce::String id;
    juce::String name;
    float minValue = 0.0f, maxValue = 1.0f, defaultValue = 0.0f;
    float skewCentre = -1.0f;          // value at the middle of the knob travel (-1 = linear)
    juce::String unit;                 // "dB", "Hz", "ms", "%", "st" ...
    juce::StringArray choices;         // non-empty -> discrete choice parameter
    bool isToggle = false;
    int decimals = 1;

    juce::NormalisableRange<float> getRange() const;
    juce::String formatValue (float v) const;

    static ParamSpec continuous (juce::String id, juce::String name, float mn, float mx, float def,
                                 juce::String unit = {}, float skewCentre = -1.0f, int decimals = 1);
    static ParamSpec choice (juce::String id, juce::String name, juce::StringArray choices, int def);
    static ParamSpec toggle (juce::String id, juce::String name, bool def);
};

//==============================================================================
/** A factory preset: name + (paramId -> value). */
struct EffectPreset
{
    juce::String name;
    std::vector<std::pair<juce::String, float>> values;
};

//==============================================================================
/** Base class of every Ethereal effect.

    Parameter values live in atomics so the UI / host can write them from any
    thread while the audio thread reads them.  Effects always process stereo
    (2-channel) buffers; mono input is handled by the caller.
*/
class EffectBase
{
public:
    enum class DisplayKind { None, EqCurve, GainReduction, Pitch };

    EffectBase (juce::String effectId, juce::String displayName, std::vector<ParamSpec> specs);
    virtual ~EffectBase() = default;

    const juce::String& getId() const noexcept           { return effectId; }
    const juce::String& getName() const noexcept         { return displayName; }
    const std::vector<ParamSpec>& getSpecs() const noexcept { return specs; }
    int getNumParams() const noexcept                    { return (int) specs.size(); }
    int indexOf (const juce::String& paramId) const;

    float getParam (int index) const noexcept            { return values[(size_t) index].load (std::memory_order_relaxed); }
    void  setParam (int index, float v) noexcept;
    float getParam (const juce::String& id) const;
    void  setParam (const juce::String& id, float v);
    void  resetToDefaults();

    // ---- processing
    void prepare (double sampleRate, int maxBlockSize);
    virtual void reset() {}
    virtual void process (juce::AudioBuffer<float>& buffer) = 0;
    virtual int  getLatencySamples() const               { return 0; }
    virtual double getTailSeconds() const                { return 0.0; }

    // ---- extra UI information
    virtual DisplayKind getDisplayKind() const           { return DisplayKind::None; }
    /** Gain reduction in dB (positive number) for dynamics displays. */
    float getGainReductionDb() const noexcept            { return meterGainReduction.load(); }
    /** For EQ: magnitude (linear) at a frequency, computed from the current parameters. */
    virtual double getMagnitudeForFrequency (double /*freqHz*/) const { return 1.0; }
    /** For pitch correction: detected frequency (0 = none) and target frequency. */
    float getDetectedPitch() const noexcept              { return meterPitch.load(); }
    float getTargetPitch() const noexcept                { return meterTargetPitch.load(); }

    virtual std::vector<EffectPreset> getFactoryPresets() const { return {}; }
    void applyPreset (const EffectPreset& p);

    // ---- state
    juce::ValueTree getState() const;
    void setState (const juce::ValueTree& state);

    /** Host BPM (set by the app / plug-in wrapper), may be used for synced effects. */
    std::atomic<double> hostBpm { 120.0 };

    double getSampleRate() const noexcept                { return sampleRate; }

protected:
    virtual void prepareInternal (double sr, int maxBlock) = 0;

    /** Convenience for derived classes. */
    float p (int index) const noexcept                   { return getParam (index); }

    double sampleRate = 48000.0;
    int maxBlockSize = 512;

    std::atomic<float> meterGainReduction { 0.0f };
    std::atomic<float> meterPitch { 0.0f }, meterTargetPitch { 0.0f };

private:
    juce::String effectId, displayName;
    std::vector<ParamSpec> specs;
    std::unique_ptr<std::atomic<float>[]> valuesStorage;
    struct AtomicArrayView
    {
        std::atomic<float>* data = nullptr;
        std::atomic<float>& operator[] (size_t i) const noexcept { return data[i]; }
    } values;

    JUCE_DECLARE_NON_COPYABLE (EffectBase)
};

//==============================================================================
namespace dsp_util
{
    inline float dbToGain (float db) noexcept       { return db <= -120.0f ? 0.0f : std::pow (10.0f, db * 0.05f); }
    inline float gainToDb (float g) noexcept        { return g <= 1.0e-6f ? -120.0f : 20.0f * std::log10 (g); }
    inline float msToCoeff (float ms, double sr) noexcept
    {
        return ms <= 0.0f ? 0.0f : (float) std::exp (-1.0 / (ms * 0.001 * sr));
    }

    /** Simple dry/wet helper that keeps a copy of the dry signal. */
    struct DryWet
    {
        juce::AudioBuffer<float> dry;
        void prepare (int maxBlock) { dry.setSize (2, maxBlock, false, false, true); }
        void pushDry (const juce::AudioBuffer<float>& b)
        {
            const int n = b.getNumSamples();
            if (dry.getNumSamples() < n) dry.setSize (2, n, false, false, true);
            for (int c = 0; c < 2; ++c) dry.copyFrom (c, 0, b, juce::jmin (c, b.getNumChannels() - 1), 0, n);
        }
        void mix (juce::AudioBuffer<float>& wet, float wetAmount)
        {
            if (wetAmount >= 0.999f) return;
            const int n = wet.getNumSamples();
            for (int c = 0; c < wet.getNumChannels(); ++c)
            {
                wet.applyGain (c, 0, n, wetAmount);
                wet.addFrom (c, 0, dry, juce::jmin (c, 1), 0, n, 1.0f - wetAmount);
            }
        }
    };
}

} // namespace ethereal

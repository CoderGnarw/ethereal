#include "Effects.h"

namespace ethereal
{
using T = BiquadCoeffs::Type;

//==============================================================================
//  PitchShifterCore
//==============================================================================
void PitchShifterCore::prepare (double sampleRate, float maxWindowMs)
{
    sr = sampleRate;
    maxWindow = (float) (maxWindowMs * 0.001 * sr);
    for (auto& l : line) l.setMaxDelay ((int) maxWindow + 16);
    reset();
}

void PitchShifterCore::reset()
{
    for (auto& l : line) l.clear();
    phase = 0.0;
}

void PitchShifterCore::process (float& l, float& r, float ratio, float window) noexcept
{
    window = juce::jlimit (64.0f, maxWindow, window);
    line[0].push (l);
    line[1].push (r);

    phase += (1.0 - ratio) / window;
    phase -= std::floor (phase);
    double phase2 = phase + 0.5;
    phase2 -= std::floor (phase2);

    const float d1 = (float) phase * window + 2.0f;
    const float d2 = (float) phase2 * window + 2.0f;
    const float s = (float) std::sin (juce::MathConstants<double>::pi * phase);
    const float g1 = s * s, g2 = 1.0f - g1;

    l = line[0].read (d1) * g1 + line[0].read (d2) * g2;
    r = line[1].read (d1) * g1 + line[1].read (d2) * g2;
}

//==============================================================================
//  PitchDetector (YIN)
//==============================================================================
void PitchDetector::prepare (double sampleRate)
{
    sr = sampleRate;
    decimation = juce::jmax (1, (int) std::round (sr / 12000.0));
    decimatedRate = sr / decimation;
    const double cutoff = decimatedRate * 0.4;
    aa1.set (BiquadCoeffs::make (T::LowPass, sr, cutoff, 0.5412));
    aa2.set (BiquadCoeffs::make (T::LowPass, sr, cutoff, 1.3066));
    minLag = juce::jmax (2, (int) (decimatedRate / 1000.0));
    maxLag = (int) (decimatedRate / 70.0);
    ring.assign (2048, 0.0f);
    frame.assign ((size_t) (windowSize + maxLag + 2), 0.0f);
    diff.assign ((size_t) maxLag + 2, 0.0f);
    reset();
}

void PitchDetector::reset()
{
    aa1.reset(); aa2.reset();
    std::fill (ring.begin(), ring.end(), 0.0f);
    ringPos = 0; decimCounter = 0; hopCounter = 0;
    frequency = 0.0f; confidence = 0.0f;
}

bool PitchDetector::push (float x) noexcept
{
    const float y = aa2.process (aa1.process (x, 0), 0);
    if (++decimCounter < decimation)
        return false;
    decimCounter = 0;

    ring[(size_t) ringPos] = y;
    ringPos = (ringPos + 1) & 2047;

    if (++hopCounter < hop)
        return false;
    hopCounter = 0;
    analyse();
    return true;
}

void PitchDetector::analyse() noexcept
{
    const int total = windowSize + maxLag;
    double energy = 0.0;
    for (int i = 0; i < total; ++i)
    {
        frame[(size_t) i] = ring[(size_t) ((ringPos - total + i) & 2047)];
        energy += frame[(size_t) i] * frame[(size_t) i];
    }
    aa1.snap(); aa2.snap();

    if (energy / total < 1.0e-6)  // ~ -60 dBFS
    {
        frequency = 0.0f; confidence = 0.0f;
        return;
    }

    // difference function
    diff[0] = 1.0f;
    double running = 0.0;
    int best = -1;
    for (int tau = 1; tau <= maxLag; ++tau)
    {
        double d = 0.0;
        const float* a = frame.data();
        const float* b = frame.data() + tau;
        for (int j = 0; j < windowSize; ++j)
        {
            const float v = a[j] - b[j];
            d += v * v;
        }
        running += d;
        diff[(size_t) tau] = running > 0.0 ? (float) (d * tau / running) : 1.0f;   // CMNDF
    }

    constexpr float thresh = 0.15f;
    for (int tau = minLag; tau < maxLag; ++tau)
    {
        if (diff[(size_t) tau] < thresh)
        {
            while (tau + 1 < maxLag && diff[(size_t) tau + 1] < diff[(size_t) tau]) ++tau;
            best = tau;
            break;
        }
    }

    if (best < 0)
    {
        frequency = 0.0f; confidence = 0.0f;
        return;
    }

    // parabolic interpolation
    double betterTau = best;
    if (best > 1 && best < maxLag)
    {
        const double s0 = diff[(size_t) best - 1], s1 = diff[(size_t) best], s2 = diff[(size_t) best + 1];
        const double den = 2.0 * (2.0 * s1 - s2 - s0);
        if (std::abs (den) > 1.0e-9) betterTau = best + (s2 - s0) / den;
    }
    frequency = (float) (decimatedRate / betterTau);
    confidence = 1.0f - diff[(size_t) best];
}

//==============================================================================
//  Pitch Shifter
//==============================================================================
PitchShiftEffect::PitchShiftEffect()
    : EffectBase ("pitch", "Pitch Shifter", {
        ParamSpec::continuous ("semi",  "Semitones", -12.0f, 12.0f, 0.0f, "st", -1.0f, 1),
        ParamSpec::continuous ("cents", "Fine", -100.0f, 100.0f, 0.0f, "ct", -1.0f, 0),
        ParamSpec::continuous ("grain", "Grain", 20.0f, 120.0f, 50.0f, "ms", -1.0f, 0),
        ParamSpec::continuous ("mix",   "Mix", 0.0f, 100.0f, 100.0f, "%", -1.0f, 0) })
{
}

void PitchShiftEffect::prepareInternal (double sr, int maxBlock)
{
    core.prepare (sr, 125.0f);
    dryWet.prepare (maxBlock);
}

void PitchShiftEffect::reset() { core.reset(); }

void PitchShiftEffect::process (juce::AudioBuffer<float>& buffer)
{
    const float semis = p (Semitones) + p (Cents) * 0.01f;
    const float ratio = std::pow (2.0f, semis / 12.0f);
    const float window = (float) (p (Grain) * 0.001 * sampleRate);

    dryWet.pushDry (buffer);
    const int n = buffer.getNumSamples();
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    for (int i = 0; i < n; ++i)
    {
        float l = L[i], r = R ? R[i] : L[i];
        core.process (l, r, ratio, window);
        L[i] = l;
        if (R) R[i] = r;
    }
    dryWet.mix (buffer, p (Mix) * 0.01f);
}

std::vector<EffectPreset> PitchShiftEffect::getFactoryPresets() const
{
    return {
        { "Octave Down (Monster)", { { "semi", -12 }, { "grain", 70 } } },
        { "Deeper Voice",          { { "semi", -3 },  { "grain", 50 } } },
        { "Brighter Voice",        { { "semi", 2 },   { "grain", 40 } } },
        { "Chipmunk",              { { "semi", 9 },   { "grain", 30 } } },
        { "Thickener",             { { "semi", 0 },   { "cents", 12 }, { "mix", 50 } } },
        { "Fifth Harmony",         { { "semi", 7 },   { "mix", 45 } } },
    };
}

//==============================================================================
//  Tune (automatic pitch correction)
//==============================================================================
static const juce::StringArray keyNames { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

TuneEffect::TuneEffect()
    : EffectBase ("tune", "Tune", {
        ParamSpec::choice     ("key",   "Key", keyNames, 0),
        ParamSpec::choice     ("scale", "Scale", { "Chromatic", "Major", "Minor", "Major Penta", "Minor Penta", "Blues" }, 0),
        ParamSpec::continuous ("speed", "Retune Speed", 0.0f, 400.0f, 40.0f, "ms", 60.0f, 0),
        ParamSpec::continuous ("amount","Amount", 0.0f, 100.0f, 100.0f, "%", -1.0f, 0),
        ParamSpec::continuous ("mix",   "Mix", 0.0f, 100.0f, 100.0f, "%", -1.0f, 0) })
{
}

float TuneEffect::nearestScaleFrequency (float freq, int key, int scale)
{
    static const int masks[6] = {
        0b111111111111,                                   // chromatic
        (1<<0)|(1<<2)|(1<<4)|(1<<5)|(1<<7)|(1<<9)|(1<<11),  // major
        (1<<0)|(1<<2)|(1<<3)|(1<<5)|(1<<7)|(1<<8)|(1<<10),  // natural minor
        (1<<0)|(1<<2)|(1<<4)|(1<<7)|(1<<9),                 // major pentatonic
        (1<<0)|(1<<3)|(1<<5)|(1<<7)|(1<<10),                // minor pentatonic
        (1<<0)|(1<<3)|(1<<5)|(1<<6)|(1<<7)|(1<<10)          // blues
    };
    const int mask = masks[juce::jlimit (0, 5, scale)];
    const float midi = 69.0f + 12.0f * std::log2 (freq / 440.0f);
    float bestNote = std::round (midi), bestDist = 1000.0f;
    for (int n = (int) std::floor (midi) - 6; n <= (int) std::ceil (midi) + 6; ++n)
    {
        const int pc = ((n - key) % 12 + 12) % 12;
        if ((mask >> pc) & 1)
        {
            const float dist = std::abs ((float) n - midi);
            if (dist < bestDist) { bestDist = dist; bestNote = (float) n; }
        }
    }
    return 440.0f * std::pow (2.0f, (bestNote - 69.0f) / 12.0f);
}

void TuneEffect::prepareInternal (double sr, int maxBlock)
{
    detector.prepare (sr);
    core.prepare (sr, 60.0f);
    dryWet.prepare (maxBlock);
}

void TuneEffect::reset()
{
    detector.reset(); core.reset();
    logRatio = targetLogRatio = 0.0f;
    window = (float) (0.025 * sampleRate);
    lastDetected = 0.0f; unvoicedCount = 0;
    meterPitch = 0.0f; meterTargetPitch = 0.0f;
}

void TuneEffect::process (juce::AudioBuffer<float>& buffer)
{
    const int key = juce::roundToInt (p (Key)), scale = juce::roundToInt (p (Scale));
    const float speedMs = p (Speed);
    const float coeff = speedMs <= 0.5f ? 0.0f : (float) std::exp (-1.0 / (speedMs * 0.001 * sampleRate));
    const float amount = p (Amount) * 0.01f;
    const float minWindow = (float) (0.012 * sampleRate), maxWindow = (float) (0.045 * sampleRate);

    dryWet.pushDry (buffer);
    const int n = buffer.getNumSamples();
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < n; ++i)
    {
        float l = L[i], r = R ? R[i] : L[i];

        if (detector.push (0.5f * (l + r)))
        {
            const float f = detector.getFrequency();
            if (f > 60.0f && f < 1100.0f && detector.getConfidence() > 0.8f)
            {
                const float target = nearestScaleFrequency (f, key, scale);
                targetLogRatio = std::log2 (target / f) * amount;
                // grain of ~3 periods keeps formants stable and artefacts low
                const float wantWindow = juce::jlimit (minWindow, maxWindow, 3.0f * (float) sampleRate / f);
                window += 0.2f * (wantWindow - window);
                lastDetected = f;
                unvoicedCount = 0;
                meterPitch.store (f);
                meterTargetPitch.store (target);
            }
            else if (++unvoicedCount > 6)
            {
                targetLogRatio = 0.0f;
                meterPitch.store (0.0f);
                meterTargetPitch.store (0.0f);
            }
        }

        logRatio = targetLogRatio + coeff * (logRatio - targetLogRatio);
        const float ratio = std::exp2 (logRatio);
        core.process (l, r, ratio, window);
        L[i] = l;
        if (R) R[i] = r;
    }
    dryWet.mix (buffer, p (Mix) * 0.01f);
}

std::vector<EffectPreset> TuneEffect::getFactoryPresets() const
{
    return {
        { "Natural Correction", { { "speed", 80 },  { "amount", 80 } } },
        { "Pop Polish",         { { "speed", 30 },  { "amount", 100 } } },
        { "Hard Tune (Robot)",  { { "speed", 0 },   { "amount", 100 } } },
        { "C Major Hard",       { { "key", 0 }, { "scale", 1 }, { "speed", 0 } } },
        { "A Minor Smooth",     { { "key", 9 }, { "scale", 2 }, { "speed", 60 } } },
    };
}

} // namespace ethereal

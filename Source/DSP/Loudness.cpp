#include "Loudness.h"

namespace ethereal
{

void LoudnessMeter::prepare (double sampleRate)
{
    sr = sampleRate > 0 ? sampleRate : 48000.0;
    const double pi = juce::MathConstants<double>::pi;

    {   // stage 1: high shelf (head model)
        const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
        const double K = std::tan (pi * f0 / sr);
        const double Vh = std::pow (10.0, G / 20.0);
        const double Vb = std::pow (Vh, 0.4996667741545416);
        const double a0 = 1.0 + K / Q + K * K;
        BiquadCoeffs c;
        c.b0 = (Vh + Vb * K / Q + K * K) / a0;
        c.b1 = 2.0 * (K * K - Vh) / a0;
        c.b2 = (Vh - Vb * K / Q + K * K) / a0;
        c.a1 = 2.0 * (K * K - 1.0) / a0;
        c.a2 = (1.0 - K / Q + K * K) / a0;
        pre.set (c);
    }
    {   // stage 2: RLB high-pass
        const double f0 = 38.13547087602444, Q = 0.5003270373238773;
        const double K = std::tan (pi * f0 / sr);
        const double a0 = 1.0 + K / Q + K * K;
        BiquadCoeffs c;
        c.b0 = 1.0; c.b1 = -2.0; c.b2 = 1.0;
        c.a1 = 2.0 * (K * K - 1.0) / a0;
        c.a2 = (1.0 - K / Q + K * K) / a0;
        rlb.set (c);
    }
    binLength = juce::jmax (1, (int) std::round (sr * 0.1));
    reset();
}

void LoudnessMeter::reset()
{
    pre.reset(); rlb.reset();
    binCount = 0; binSum = 0.0;
    bins.fill (0.0); binIndex = 0; binsFilled = 0;
    histCount.fill (0); histPower.fill (0.0);
    momentary = -120.0f; shortTerm = -120.0f; integrated = -120.0f;
}

void LoudnessMeter::process (const float* left, const float* right, int n) noexcept
{
    for (int i = 0; i < n; ++i)
    {
        const float l = rlb.process (pre.process (left[i], 0), 0);
        const float r = right != nullptr ? rlb.process (pre.process (right[i], 1), 1) : l;
        binSum += (double) l * l + (double) r * r;
        if (++binCount >= binLength)
            finishBin();
    }
    pre.snap(); rlb.snap();
}

void LoudnessMeter::finishBin() noexcept
{
    bins[(size_t) binIndex] = binSum / binCount;
    binIndex = (binIndex + 1) % (int) bins.size();
    binsFilled = juce::jmin (binsFilled + 1, (int) bins.size());
    binSum = 0.0; binCount = 0;

    auto meanOfLast = [this] (int count)
    {
        double s = 0.0;
        for (int k = 1; k <= count; ++k)
            s += bins[(size_t) ((binIndex - k + (int) bins.size()) % (int) bins.size())];
        return s / count;
    };

    if (binsFilled >= 4)
    {
        const double blockPower = meanOfLast (4);
        const float m = powerToLufs (blockPower);
        momentary = m;

        // integrated: gated histogram of 400 ms blocks (75 % overlap)
        if (m > -70.0f)
        {
            const int idx = juce::jlimit (0, histSize - 1, (int) ((m + 70.0f) * 10.0f));
            histCount[(size_t) idx]++;
            histPower[(size_t) idx] += blockPower;

            double sum = 0.0; long count = 0;
            for (int k = 0; k < histSize; ++k) { sum += histPower[(size_t) k]; count += histCount[(size_t) k]; }
            if (count > 0)
            {
                const float relGate = powerToLufs (sum / (double) count) - 10.0f;
                const int startIdx = juce::jlimit (0, histSize - 1, (int) std::ceil ((relGate + 70.0f) * 10.0f));
                double s2 = 0.0; long c2 = 0;
                for (int k = startIdx; k < histSize; ++k) { s2 += histPower[(size_t) k]; c2 += histCount[(size_t) k]; }
                integrated = c2 > 0 ? powerToLufs (s2 / (double) c2) : -120.0f;
            }
        }
    }
    else
        momentary = powerToLufs (meanOfLast (binsFilled));

    if (binsFilled >= 30)
        shortTerm = powerToLufs (meanOfLast (30));
    else
        shortTerm = powerToLufs (meanOfLast (binsFilled));
}

float LoudnessMeter::measureIntegrated (const juce::AudioBuffer<float>& buffer, double sampleRate)
{
    LoudnessMeter m;
    m.prepare (sampleRate);
    const int n = buffer.getNumSamples();
    const float* l = buffer.getReadPointer (0);
    const float* r = buffer.getNumChannels() > 1 ? buffer.getReadPointer (1) : nullptr;
    constexpr int chunk = 4096;
    for (int pos = 0; pos < n; pos += chunk)
    {
        const int len = juce::jmin (chunk, n - pos);
        m.process (l + pos, r != nullptr ? r + pos : nullptr, len);
    }
    return m.getIntegrated();
}

} // namespace ethereal

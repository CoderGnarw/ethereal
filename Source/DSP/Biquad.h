#pragma once

#include <cmath>
#include <complex>
#include <juce_core/juce_core.h>

namespace ethereal
{

/** RBJ-cookbook biquad coefficients (normalised, a0 = 1). */
struct BiquadCoeffs
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

    enum class Type { LowPass, HighPass, BandPass, Notch, Peak, LowShelf, HighShelf };

    static BiquadCoeffs make (Type type, double sr, double freq, double q, double gainDb = 0.0)
    {
        freq = juce::jlimit (5.0, sr * 0.49, freq);
        q = juce::jmax (0.025, q);
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w0 = juce::MathConstants<double>::twoPi * freq / sr;
        const double cw = std::cos (w0), sw = std::sin (w0);
        const double alpha = sw / (2.0 * q);
        double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;

        switch (type)
        {
            case Type::LowPass:  b0 = (1 - cw) / 2; b1 = 1 - cw; b2 = (1 - cw) / 2; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
            case Type::HighPass: b0 = (1 + cw) / 2; b1 = -(1 + cw); b2 = (1 + cw) / 2; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
            case Type::BandPass: b0 = alpha; b1 = 0; b2 = -alpha; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
            case Type::Notch:    b0 = 1; b1 = -2 * cw; b2 = 1; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
            case Type::Peak:
                b0 = 1 + alpha * A; b1 = -2 * cw; b2 = 1 - alpha * A;
                a0 = 1 + alpha / A; a1 = -2 * cw; a2 = 1 - alpha / A; break;
            case Type::LowShelf:
            {
                const double s = 2 * std::sqrt (A) * alpha;
                b0 = A * ((A + 1) - (A - 1) * cw + s);
                b1 = 2 * A * ((A - 1) - (A + 1) * cw);
                b2 = A * ((A + 1) - (A - 1) * cw - s);
                a0 = (A + 1) + (A - 1) * cw + s;
                a1 = -2 * ((A - 1) + (A + 1) * cw);
                a2 = (A + 1) + (A - 1) * cw - s;
                break;
            }
            case Type::HighShelf:
            {
                const double s = 2 * std::sqrt (A) * alpha;
                b0 = A * ((A + 1) + (A - 1) * cw + s);
                b1 = -2 * A * ((A - 1) + (A + 1) * cw);
                b2 = A * ((A + 1) + (A - 1) * cw - s);
                a0 = (A + 1) - (A - 1) * cw + s;
                a1 = 2 * ((A - 1) - (A + 1) * cw);
                a2 = (A + 1) - (A - 1) * cw - s;
                break;
            }
        }

        BiquadCoeffs c;
        c.b0 = b0 / a0; c.b1 = b1 / a0; c.b2 = b2 / a0; c.a1 = a1 / a0; c.a2 = a2 / a0;
        return c;
    }

    double magnitude (double freq, double sr) const
    {
        const double w = juce::MathConstants<double>::twoPi * freq / sr;
        const std::complex<double> z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2.0 * w);
        const auto num = b0 + b1 * z1 + b2 * z2;
        const auto den = 1.0 + a1 * z1 + a2 * z2;
        return std::abs (num / den);
    }
};

/** Stereo transposed-direct-form-II biquad. */
struct Biquad
{
    BiquadCoeffs c;
    double s1[2] {}, s2[2] {};

    void reset() noexcept { s1[0] = s1[1] = s2[0] = s2[1] = 0; }
    void set (const BiquadCoeffs& coeffs) noexcept { c = coeffs; }

    inline float process (float x, int ch) noexcept
    {
        const double y = c.b0 * x + s1[ch];
        s1[ch] = c.b1 * x - c.a1 * y + s2[ch];
        s2[ch] = c.b2 * x - c.a2 * y;
        return (float) y;
    }

    void processBlock (float* data, int n, int ch) noexcept
    {
        for (int i = 0; i < n; ++i)
            data[i] = process (data[i], ch);
    }

    static void snapDenormals (double& v) noexcept { if (std::abs (v) < 1.0e-20) v = 0; }
    void snap() noexcept { for (int c2 = 0; c2 < 2; ++c2) { snapDenormals (s1[c2]); snapDenormals (s2[c2]); } }
};

/** One-pole smoother / filter helpers. */
struct OnePole
{
    float a = 0.0f, z[2] {};
    void setLowpass (double freq, double sr) { a = (float) std::exp (-juce::MathConstants<double>::twoPi * freq / sr); }
    void reset() { z[0] = z[1] = 0.0f; }
    inline float lp (float x, int ch) noexcept { z[ch] = x + a * (z[ch] - x); return z[ch]; }
    inline float hp (float x, int ch) noexcept { return x - lp (x, ch); }
};

/** Fractional-delay line with cubic (Hermite) interpolation. */
struct DelayLine
{
    std::vector<float> buf;
    int mask = 0, writePos = 0;

    void setMaxDelay (int samples)
    {
        int size = 1;
        while (size < samples + 4) size <<= 1;
        buf.assign ((size_t) size, 0.0f);
        mask = size - 1; writePos = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); writePos = 0; }
    inline void push (float x) noexcept { buf[(size_t) writePos] = x; writePos = (writePos + 1) & mask; }

    /** delay in samples (>= 1) relative to the most recent pushed sample. */
    inline float read (float delay) const noexcept
    {
        const float d = juce::jlimit (2.0f, (float) (mask - 3), delay);
        const int di = (int) d;
        const float frac = d - (float) di;
        const int i0 = (writePos - di) & mask;          // newer
        const float xm1 = buf[(size_t) ((i0 + 1) & mask)];
        const float x0  = buf[(size_t) i0];
        const float x1  = buf[(size_t) ((i0 - 1) & mask)];
        const float x2  = buf[(size_t) ((i0 - 2) & mask)];
        // Hermite interpolation between x0 (t=0) and x1 (t=1)
        const float c0 = x0;
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * frac + c2) * frac + c1) * frac + c0;
    }
    inline float readInt (int delay) const noexcept { return buf[(size_t) ((writePos - delay) & mask)]; }
};

} // namespace ethereal

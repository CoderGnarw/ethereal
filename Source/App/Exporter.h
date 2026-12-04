#pragma once

#include "Project.h"
#include "AudioEngine.h"

namespace ethereal
{

struct ExportSettings
{
    enum class Format { Wav, Flac, Mp3, Ogg };
    enum class Normalize { None, Peak, Podcast16, Streaming14, Broadcast23 };

    juce::File file;
    Format format = Format::Wav;
    int bitDepth = 24;           // WAV: 16 / 24 / 32 (float), FLAC: 16 / 24
    int mp3Kbps = 256;
    int oggQuality = 7;          // 0..10
    double sampleRate = 0.0;     // 0 = project rate
    bool loopRangeOnly = false;
    Normalize normalize = Normalize::None;
    float truePeakCeilingDb = -1.0f;

    static juce::String extensionFor (Format f);
};

struct ExportResult
{
    bool ok = false;
    juce::String error;
    double seconds = 0.0;
    float integratedLufs = -70.0f;
    float peakDb = -120.0f;
};

namespace exporter
{
    /** Renders the project mix (with all effects) and writes it to disk.
        Shows a progress window; call from the message thread. */
    ExportResult exportProject (Project&, AudioEngine&, const ExportSettings&);

    /** Writes an MP3 file (Shine encoder). Rate must be 32, 44.1 or 48 kHz. */
    bool writeMp3 (const juce::File&, const juce::AudioBuffer<float>&, double sampleRate, int kbps, juce::String& error);
}

} // namespace ethereal

#include "Exporter.h"
#include "EffectChain.h"
#include "DSP/Effects.h"
#include "DSP/Loudness.h"
#include "DSP/Resample.h"
#include <juce_gui_basics/juce_gui_basics.h>

extern "C" {
#include <layer3.h>
}

namespace ethereal
{

juce::String ExportSettings::extensionFor (Format f)
{
    switch (f)
    {
        case Format::Wav:  return ".wav";
        case Format::Flac: return ".flac";
        case Format::Mp3:  return ".mp3";
        case Format::Ogg:  return ".ogg";
    }
    return ".wav";
}

namespace exporter
{

//==============================================================================
bool writeMp3 (const juce::File& file, const juce::AudioBuffer<float>& buffer, double sampleRate, int kbps, juce::String& error)
{
    shine_config_t config;
    shine_set_config_mpeg_defaults (&config.mpeg);
    config.wave.channels = PCM_STEREO;
    config.wave.samplerate = (int) sampleRate;
    config.mpeg.mode = JOINT_STEREO;
    config.mpeg.bitr = kbps;
    config.mpeg.emph = NONE;
    config.mpeg.copyright = 0;
    config.mpeg.original = 1;

    if (shine_check_config (config.wave.samplerate, config.mpeg.bitr) < 0)
    {
        error = "Unsupported MP3 sample rate / bitrate combination.";
        return false;
    }

    shine_t enc = shine_initialise (&config);
    if (enc == nullptr) { error = "Could not initialise MP3 encoder."; return false; }

    juce::FileOutputStream out (file);
    if (! out.openedOk()) { shine_close (enc); error = "Cannot write " + file.getFullPathName(); return false; }
    out.setPosition (0);
    out.truncate();

    const int perPass = shine_samples_per_pass (enc);
    std::vector<int16_t> left ((size_t) perPass), right ((size_t) perPass);
    int16_t* planes[2] = { left.data(), right.data() };
    const int n = buffer.getNumSamples();
    const float* l = buffer.getReadPointer (0);
    const float* r = buffer.getNumChannels() > 1 ? buffer.getReadPointer (1) : l;
    juce::Random rng (1234);

    for (int pos = 0; pos < n; pos += perPass)
    {
        for (int i = 0; i < perPass; ++i)
        {
            const int idx = pos + i;
            const float dither = (rng.nextFloat() - rng.nextFloat()) / 32768.0f;   // TPDF
            const float lv = idx < n ? l[idx] + dither : 0.0f;
            const float rv = idx < n ? r[idx] + dither : 0.0f;
            left[(size_t) i]  = (int16_t) juce::jlimit (-32768, 32767, (int) std::lrint (lv * 32767.0f));
            right[(size_t) i] = (int16_t) juce::jlimit (-32768, 32767, (int) std::lrint (rv * 32767.0f));
        }
        int written = 0;
        unsigned char* data = shine_encode_buffer (enc, planes, &written);
        if (written > 0) out.write (data, (size_t) written);
    }
    int written = 0;
    unsigned char* data = shine_flush (enc, &written);
    if (written > 0) out.write (data, (size_t) written);
    shine_close (enc);
    out.flush();
    return true;
}

//==============================================================================
namespace
{
    class RenderTask : public juce::ThreadWithProgressWindow
    {
    public:
        RenderTask (Project& p, AudioEngine& e, juce::int64 s, juce::int64 en, double tailSec)
            : ThreadWithProgressWindow ("Exporting", true, true), project (p), engine (e), start (s), end (en), tail (tailSec) {}

        void run() override
        {
            const double sr = project.sampleRate;
            const juce::int64 tailSamples = (juce::int64) (tail * sr);
            const juce::int64 total = end - start + tailSamples;
            if (total <= 0 || total > (juce::int64) std::numeric_limits<int>::max()) return;

            result.setSize (2, (int) total);
            result.clear();

            const juce::ScopedLock sl (project.lock);   // the live callback outputs silence meanwhile
            engine.prepareForOffline();
            for (auto& t : project.tracks) t->fx->reset();
            project.masterFx->reset();

            const int block = juce::jmax (64, engine.getBlockSize());
            juce::AudioBuffer<float> tmp (2, block);
            for (juce::int64 pos = 0; pos < total; pos += block)
            {
                const int n = (int) juce::jmin ((juce::int64) block, total - pos);
                juce::AudioBuffer<float> view (tmp.getArrayOfWritePointers(), 2, n);
                engine.renderMix (view, start + pos, n, nullptr, 0, false);
                result.copyFrom (0, (int) pos, view, 0, 0, n);
                result.copyFrom (1, (int) pos, view, 1, 0, n);
                if (((pos / block) & 63) == 0)
                {
                    setProgress ((double) pos / (double) total);
                    if (threadShouldExit()) { cancelled = true; break; }
                }
            }
            for (auto& t : project.tracks) t->fx->reset();
            project.masterFx->reset();

            // trim silent tail (keep the musical end)
            const juce::int64 minLen = end - start;
            juce::int64 last = total - 1;
            const float thresh = juce::Decibels::decibelsToGain (-80.0f);
            while (last > minLen && std::abs (result.getSample (0, (int) last)) < thresh && std::abs (result.getSample (1, (int) last)) < thresh)
                --last;
            const int finalLen = (int) juce::jmin (total, last + (juce::int64) (sr * 0.05));
            result.setSize (2, finalLen, true);
            done = ! cancelled;
        }

        juce::AudioBuffer<float> result;
        bool done = false, cancelled = false;
    private:
        Project& project;
        AudioEngine& engine;
        juce::int64 start, end;
        double tail;
    };

    void applyCeilingLimiter (juce::AudioBuffer<float>& audio, double sr, float ceilingDb)
    {
        LimiterEffect lim;
        lim.prepare (sr, 1024);
        lim.setParam (LimiterEffect::Ceiling, ceilingDb);
        lim.setParam (LimiterEffect::Release, 150.0f);
        const int latency = lim.getLatencySamples();
        const int n = audio.getNumSamples();
        juce::AudioBuffer<float> padded (2, n + latency);
        padded.clear();
        for (int ch = 0; ch < 2; ++ch) padded.copyFrom (ch, 0, audio, juce::jmin (ch, audio.getNumChannels() - 1), 0, n);
        juce::AudioBuffer<float> chunk (2, 1024);
        for (int pos = 0; pos < padded.getNumSamples(); pos += 1024)
        {
            const int len = juce::jmin (1024, padded.getNumSamples() - pos);
            juce::AudioBuffer<float> view (chunk.getArrayOfWritePointers(), 2, len);
            for (int ch = 0; ch < 2; ++ch) view.copyFrom (ch, 0, padded, ch, pos, len);
            lim.process (view);
            for (int ch = 0; ch < 2; ++ch) padded.copyFrom (ch, pos, view, ch, 0, len);
        }
        for (int ch = 0; ch < audio.getNumChannels(); ++ch)
            audio.copyFrom (ch, 0, padded, ch, latency, n);
    }
}

ExportResult exportProject (Project& project, AudioEngine& engine, const ExportSettings& settings)
{
    ExportResult res;
    juce::int64 start = 0, end = project.getLength();
    if (settings.loopRangeOnly && project.loopEnd > project.loopStart)
    {
        start = project.loopStart;
        end = project.loopEnd;
    }
    if (end <= start) { res.error = "There is nothing to export yet - record or import some audio first."; return res; }

    double tail = 0.5;
    for (auto& t : project.tracks) tail = juce::jmax (tail, t->fx->getTailSeconds());
    tail = juce::jmin (12.0, tail + project.masterFx->getTailSeconds());

    RenderTask task (project, engine, start, end, tail);
    task.setStatusMessage ("Rendering mix...");
    task.runThread();
    if (! task.done) { res.error = task.cancelled ? "Export cancelled." : "Rendering failed."; return res; }

    auto audio = std::move (task.result);
    double sr = project.sampleRate;

    // ---- loudness normalisation
    float targetLufs = 0.0f;
    switch (settings.normalize)
    {
        case ExportSettings::Normalize::Podcast16:   targetLufs = -16.0f; break;
        case ExportSettings::Normalize::Streaming14: targetLufs = -14.0f; break;
        case ExportSettings::Normalize::Broadcast23: targetLufs = -23.0f; break;
        default: break;
    }
    if (targetLufs < 0.0f)
    {
        const float lufs = LoudnessMeter::measureIntegrated (audio, sr);
        if (lufs > -70.0f)
        {
            audio.applyGain (juce::Decibels::decibelsToGain (targetLufs - lufs));
            const float peak = juce::jmax (audio.getMagnitude (0, 0, audio.getNumSamples()), audio.getMagnitude (1, 0, audio.getNumSamples()));
            if (juce::Decibels::gainToDecibels (peak) > settings.truePeakCeilingDb)
                applyCeilingLimiter (audio, sr, settings.truePeakCeilingDb);
        }
    }
    else if (settings.normalize == ExportSettings::Normalize::Peak)
    {
        const float peak = juce::jmax (audio.getMagnitude (0, 0, audio.getNumSamples()), audio.getMagnitude (1, 0, audio.getNumSamples()));
        if (peak > 1.0e-6f) audio.applyGain (juce::Decibels::decibelsToGain (settings.truePeakCeilingDb) / peak);
    }

    // ---- sample rate
    double targetRate = settings.sampleRate > 0.0 ? settings.sampleRate : sr;
    if (settings.format == ExportSettings::Format::Mp3 && targetRate != 44100.0 && targetRate != 48000.0 && targetRate != 32000.0)
        targetRate = 48000.0;
    if (std::abs (targetRate - sr) > 0.5)
    {
        audio = resampleBuffer (audio, sr, targetRate);
        sr = targetRate;
    }

    res.integratedLufs = LoudnessMeter::measureIntegrated (audio, sr);
    res.peakDb = juce::Decibels::gainToDecibels (juce::jmax (audio.getMagnitude (0, 0, audio.getNumSamples()), audio.getMagnitude (1, 0, audio.getNumSamples())));
    res.seconds = audio.getNumSamples() / sr;

    // ---- write
    auto file = settings.file;
    if (settings.format == ExportSettings::Format::Mp3)
    {
        res.ok = writeMp3 (file, audio, sr, settings.mp3Kbps, res.error);
        return res;
    }

    std::unique_ptr<juce::AudioFormat> format;
    int bits = settings.bitDepth, quality = 0;
    switch (settings.format)
    {
        case ExportSettings::Format::Wav:  format = std::make_unique<juce::WavAudioFormat>(); break;
        case ExportSettings::Format::Flac: format = std::make_unique<juce::FlacAudioFormat>(); bits = juce::jmin (24, bits); quality = 5; break;
        case ExportSettings::Format::Ogg:  format = std::make_unique<juce::OggVorbisAudioFormat>(); bits = 16; quality = juce::jlimit (0, 10, settings.oggQuality); break;
        case ExportSettings::Format::Mp3:  break;
    }

    file.deleteFile();
    auto stream = std::make_unique<juce::FileOutputStream> (file);
    if (! stream->openedOk()) { res.error = "Cannot write " + file.getFullPathName(); return res; }

    std::unique_ptr<juce::AudioFormatWriter> writer (format->createWriterFor (stream.get(), sr, 2, bits, {}, quality));
    if (writer == nullptr) { res.error = "This format does not support the chosen settings."; return res; }
    stream.release();   // writer owns it now

    if (bits < 32 && settings.format != ExportSettings::Format::Ogg)
    {
        // TPDF dither before integer conversion
        juce::Random rng (99);
        const float lsb = 1.0f / (float) (1 << (bits - 1));
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = audio.getWritePointer (ch);
            for (int i = 0; i < audio.getNumSamples(); ++i)
                d[i] += (rng.nextFloat() - rng.nextFloat()) * lsb;
        }
    }
    res.ok = writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
    if (! res.ok) res.error = "Writing the file failed (disk full?).";
    return res;
}

} // namespace exporter
} // namespace ethereal

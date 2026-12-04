#include "Processing.h"
#include "DSP/Resample.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace ethereal::processing
{

bool splitClip (Project& project, int clipId, juce::int64 at)
{
    Track* owner = nullptr;
    auto* c = project.findClip (clipId, &owner);
    if (c == nullptr || at <= c->start + 16 || at >= c->end() - 16)
        return false;

    project.edit ("Split", [&]
    {
        auto* clip = project.findClip (clipId, &owner);
        Clip right = *clip;
        right.id = project.newId();
        const juce::int64 cut = at - clip->start;
        right.start = at;
        right.offset = clip->offset + cut;
        right.length = clip->length - cut;
        right.fadeIn = 0;
        clip->length = cut;
        clip->fadeOut = 0;
        owner->clips.push_back (right);
    });
    return true;
}

bool splitAllAt (Project& project, juce::int64 at, int onlyTrackId)
{
    std::vector<int> ids;
    for (auto& t : project.tracks)
        if (onlyTrackId < 0 || t->id == onlyTrackId)
            for (auto& c : t->clips)
                if (at > c.start + 16 && at < c.end() - 16)
                    ids.push_back (c.id);
    if (ids.empty()) return false;

    project.edit ("Split", [&]
    {
        for (int id : ids)
        {
            Track* owner = nullptr;
            auto* clip = project.findClip (id, &owner);
            if (clip == nullptr) continue;
            Clip right = *clip;
            right.id = project.newId();
            const juce::int64 cut = at - clip->start;
            right.start = at; right.offset = clip->offset + cut; right.length = clip->length - cut; right.fadeIn = 0;
            clip->length = cut; clip->fadeOut = 0;
            owner->clips.push_back (right);
        }
    });
    return true;
}

bool deleteClip (Project& project, int clipId)
{
    Track* owner = nullptr;
    if (project.findClip (clipId, &owner) == nullptr) return false;
    project.edit ("Delete Clip", [&]
    {
        auto& v = owner->clips;
        v.erase (std::remove_if (v.begin(), v.end(), [clipId] (const Clip& c) { return c.id == clipId; }), v.end());
    });
    return true;
}

int duplicateClip (Project& project, int clipId)
{
    Track* owner = nullptr;
    auto* c = project.findClip (clipId, &owner);
    if (c == nullptr) return -1;
    int newId = -1;
    project.edit ("Duplicate Clip", [&]
    {
        auto* clip = project.findClip (clipId, &owner);
        Clip copy = *clip;
        copy.id = newId = project.newId();
        copy.start = clip->end();
        owner->clips.push_back (copy);
    });
    return newId;
}

bool setClipGain (Project& project, int clipId, float gainDb)
{
    if (project.findClip (clipId) == nullptr) return false;
    project.edit ("Clip Gain", [&] { project.findClip (clipId)->gainDb = juce::jlimit (-60.0f, 24.0f, gainDb); });
    return true;
}

bool normalizeClip (Project& project, int clipId, float targetDb)
{
    auto* c = project.findClip (clipId);
    if (c == nullptr || c->source == nullptr) return false;
    const auto& buf = c->source->buffer;
    const int start = (int) juce::jlimit ((juce::int64) 0, (juce::int64) buf.getNumSamples(), c->offset);
    const int len = (int) juce::jlimit ((juce::int64) 0, (juce::int64) buf.getNumSamples() - start, c->length);
    float peak = 0.0f;
    for (int ch = 0; ch < buf.getNumChannels(); ++ch)
        peak = juce::jmax (peak, buf.getMagnitude (ch, start, len));
    if (peak < 1.0e-6f) return false;
    const float gain = targetDb - juce::Decibels::gainToDecibels (peak);
    return setClipGain (project, clipId, gain);
}

//==============================================================================
namespace
{
    class ProcessTask : public juce::ThreadWithProgressWindow
    {
    public:
        ProcessTask (const juce::String& title, juce::AudioBuffer<float>& b, double sr,
                     std::function<bool (juce::AudioBuffer<float>&, double, const noise::ProgressFn&)> f)
            : ThreadWithProgressWindow (title, true, true), buffer (b), rate (sr), fn (std::move (f)) {}

        void run() override
        {
            ok = fn (buffer, rate, [this] (float p)
            {
                setProgress (p);
                return ! threadShouldExit();
            });
        }
        bool ok = false;
    private:
        juce::AudioBuffer<float>& buffer;
        double rate;
        std::function<bool (juce::AudioBuffer<float>&, double, const noise::ProgressFn&)> fn;
    };
}

bool processClip (Project& project, int clipId, const juce::String& actionName,
                  std::function<bool (juce::AudioBuffer<float>&, double, const noise::ProgressFn&)> fn)
{
    auto* c = project.findClip (clipId);
    if (c == nullptr || c->source == nullptr) return false;

    const auto& src = c->source->buffer;
    const int start = (int) juce::jlimit ((juce::int64) 0, (juce::int64) src.getNumSamples(), c->offset);
    const int len = (int) juce::jlimit ((juce::int64) 0, (juce::int64) src.getNumSamples() - start, c->length);
    if (len <= 0) return false;

    juce::AudioBuffer<float> work (src.getNumChannels(), len);
    for (int ch = 0; ch < src.getNumChannels(); ++ch)
        work.copyFrom (ch, 0, src, ch, start, len);

    ProcessTask task (actionName, work, project.sampleRate, std::move (fn));
    task.setStatusMessage (actionName + "...");
    if (! task.runThread() || ! task.ok)
        return false;

    auto newSource = project.makeSource (std::move (work), c->source->name, project.sampleRate);
    project.edit (actionName, [&]
    {
        if (auto* clip = project.findClip (clipId))
        {
            clip->source = newSource;
            clip->offset = 0;
            clip->length = juce::jmin (clip->length, newSource->getLength());
        }
    });
    return true;
}

bool aiDenoiseClip (Project& project, int clipId, float amount)
{
    return processClip (project, clipId, "AI Voice Clean-Up",
                        [amount] (juce::AudioBuffer<float>& b, double sr, const noise::ProgressFn& p)
                        { return noise::aiDenoise (b, sr, amount, p); });
}

bool spectralDenoiseClip (Project& project, int clipId, const noise::NoiseProfile& profile, const noise::SpectralSettings& s)
{
    return processClip (project, clipId, "Spectral Noise Reduction",
                        [profile, s] (juce::AudioBuffer<float>& b, double, const noise::ProgressFn& p)
                        {
                            const auto prof = profile.empty() ? noise::estimateProfile (b) : profile;
                            return noise::spectralDenoise (b, prof, s, p);
                        });
}

bool reverseClip (Project& project, int clipId)
{
    return processClip (project, clipId, "Reverse",
                        [] (juce::AudioBuffer<float>& b, double, const noise::ProgressFn&)
                        { b.reverse (0, b.getNumSamples()); return true; });
}

juce::AudioBuffer<float> extractTrackAudio (const Project& project, int trackId, juce::int64 start, juce::int64 end)
{
    juce::AudioBuffer<float> out (1, (int) juce::jmax ((juce::int64) 0, end - start));
    out.clear();
    if (auto* t = project.findTrack (trackId))
        for (auto& c : t->clips)
        {
            if (c.source == nullptr) continue;
            const juce::int64 s = juce::jmax (start, c.start), e = juce::jmin (end, c.end());
            for (juce::int64 p = s; p < e; ++p)
            {
                const juce::int64 idx = c.offset + (p - c.start);
                if (idx >= 0 && idx < c.source->getLength())
                    out.addSample (0, (int) (p - start), c.source->buffer.getSample (0, (int) idx));
            }
        }
    return out;
}

juce::String getImportWildcard()
{
    return "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a;*.wma";
}

int importAudioFile (Project& project, const juce::File& file, int trackId, juce::int64 position, juce::String& error)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr) { error = "Unsupported or damaged audio file: " + file.getFileName(); return -1; }
    if (reader->lengthInSamples <= 0 || reader->lengthInSamples > (juce::int64) reader->sampleRate * 60 * 60 * 3)
    {
        error = "File is empty or too long (max 3 hours).";
        return -1;
    }

    const int chans = (int) juce::jmin (2u, reader->numChannels);
    juce::AudioBuffer<float> buf (chans, (int) reader->lengthInSamples);
    reader->read (&buf, 0, (int) reader->lengthInSamples, 0, true, chans > 1);
    auto converted = resampleBuffer (buf, reader->sampleRate, project.sampleRate);
    auto source = project.makeSource (std::move (converted), file.getFileNameWithoutExtension(), project.sampleRate);

    int newId = -1;
    project.edit ("Import Audio", [&]
    {
        if (auto* t = project.findTrack (trackId))
        {
            Clip c;
            c.id = newId = project.newId();
            c.source = source;
            c.name = file.getFileNameWithoutExtension();
            c.start = juce::jmax ((juce::int64) 0, position);
            c.length = source->getLength();
            t->clips.push_back (c);
        }
    });
    return newId;
}

} // namespace ethereal::processing

#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_data_structures/juce_data_structures.h>
#include <atomic>
#include <memory>
#include <vector>

namespace ethereal
{

class EffectChain;
class PluginHost;

//==============================================================================
/** Immutable audio data (recording or import). Edits create new sources, so
    clips, undo snapshots and the audio thread can share them safely. */
struct AudioSourceData
{
    int id = 0;
    juce::String name;
    double sampleRate = 48000.0;
    juce::AudioBuffer<float> buffer;

    static constexpr int peakBlock = 256;
    std::vector<float> peakMin, peakMax;   // mono peaks per peakBlock samples

    void buildPeaks();
    juce::int64 getLength() const noexcept { return buffer.getNumSamples(); }
};
using SourcePtr = std::shared_ptr<const AudioSourceData>;

//==============================================================================
struct Clip
{
    int id = 0;
    SourcePtr source;
    juce::String name;
    juce::int64 start = 0;     // timeline position (samples)
    juce::int64 offset = 0;    // start inside the source
    juce::int64 length = 0;
    juce::int64 fadeIn = 0, fadeOut = 0;
    float gainDb = 0.0f;

    juce::int64 end() const noexcept { return start + length; }
};

//==============================================================================
struct AutomationPoint
{
    juce::int64 time = 0;
    float value = 0.0f;   // normalised 0..1
};

struct AutomationLane
{
    std::vector<AutomationPoint> points;   // sorted by time
    bool isActive() const noexcept { return ! points.empty(); }
    float valueAt (juce::int64 t) const noexcept;
    void sort();
};

/** Volume automation uses a cubic fader law: 0 -> -inf, 0.794 -> 0 dB, 1 -> +6 dB. */
inline float automationToGain (float norm) noexcept { norm = juce::jlimit (0.0f, 1.0f, norm); return norm * norm * norm * 2.0f; }
inline float gainToAutomation (float gain) noexcept { return std::cbrt (juce::jlimit (0.0f, 2.0f, gain) * 0.5f); }

//==============================================================================
struct Track
{
    Track();
    ~Track();

    int id = 0;
    juce::String name;
    int colourIndex = 0;
    float volumeDb = 0.0f;
    float pan = 0.0f;          // -1 .. +1
    bool mute = false, solo = false, armed = false;
    bool showAutomation = false;
    int automationTarget = 0;  // 0 = volume, 1 = pan

    std::vector<Clip> clips;
    AutomationLane volumeAuto, panAuto;
    std::unique_ptr<EffectChain> fx;

    // runtime meters (written by the audio thread)
    std::atomic<float> meterL { 0.0f }, meterR { 0.0f };

    juce::int64 getEnd() const;
};

//==============================================================================
struct ProjectSnapshot
{
    struct TrackState
    {
        int trackId = 0;
        std::vector<Clip> clips;
        AutomationLane volumeAuto, panAuto;
    };
    std::vector<TrackState> tracks;
};

//==============================================================================
class Project : public juce::ChangeBroadcaster
{
public:
    Project();
    ~Project() override;

    /** Held by the message thread while mutating; the audio thread only try-locks. */
    juce::CriticalSection lock;

    std::vector<std::unique_ptr<Track>> tracks;
    std::unique_ptr<EffectChain> masterFx;
    float masterVolumeDb = 0.0f;

    double sampleRate = 48000.0;
    double bpm = 120.0;
    int beatsPerBar = 4;
    juce::int64 loopStart = 0, loopEnd = 0;
    bool loopEnabled = false;

    juce::File file;
    juce::UndoManager undoManager { 0, 100 };

    // ---- engine prepare details (so newly created chains can be prepared immediately)
    double preparedRate = 48000.0;
    int preparedBlock = 512;

    // ---- structure
    Track* addTrack (const juce::String& name = {});
    void removeTrack (int trackId);
    void moveTrack (int trackId, int newIndex);
    Track* findTrack (int trackId) const;
    int indexOfTrack (int trackId) const;
    Clip* findClip (int clipId, Track** owner = nullptr) const;
    bool anySolo() const;
    juce::int64 getLength() const;
    int newId() { return nextId++; }
    SourcePtr makeSource (juce::AudioBuffer<float>&& buffer, const juce::String& name, double rate);

    // ---- edits / undo
    ProjectSnapshot snapshot() const;
    void restore (const ProjectSnapshot&);
    /** Records an undo step from 'before' to the current state. */
    void commit (const ProjectSnapshot& before, const juce::String& actionName);
    /** Runs fn under the lock and records an undo step. */
    void edit (const juce::String& actionName, const std::function<void()>& fn);
    void changed();   // notifies listeners + marks dirty

    bool isDirty() const noexcept { return dirty; }
    void setDirty (bool d) { dirty = d; }

    // ---- persistence (.ethereal = zip with project.xml + FLAC audio)
    bool save (const juce::File& f, juce::String& error);
    bool load (const juce::File& f, PluginHost& host, juce::String& error);
    /** Writes a project file from a pre-made snapshot (used by background autosave). */
    static bool writeArchive (const juce::File& f, const juce::ValueTree& state,
                              const std::vector<SourcePtr>& sources, juce::String& error);
    juce::ValueTree createState (std::vector<SourcePtr>& sourcesOut) const;
    void clear();
    void convertSampleRate (double newRate);
    void prepareAllChains (double sr, int block);

private:
    int nextId = 1;
    bool dirty = false;

    JUCE_DECLARE_NON_COPYABLE (Project)
};

} // namespace ethereal

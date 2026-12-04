#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include "Project.h"
#include "DSP/Loudness.h"

namespace ethereal
{

/** Real-time engine: transport, recording, monitoring, mixing, metronome,
    metering and analyser feed. */
class AudioEngine : public juce::AudioIODeviceCallback, private juce::Timer
{
public:
    explicit AudioEngine (Project&);
    ~AudioEngine() override;

    juce::AudioDeviceManager deviceManager;
    void initialise (const juce::XmlElement* savedState);
    void shutdown();

    // ---- transport (message thread)
    void play();
    void stop();
    void togglePlay();
    bool startRecording (int trackId);
    bool isPlaying() const noexcept    { return playing.load(); }
    bool isRecording() const noexcept  { return recording.load(); }
    bool isCountingIn() const noexcept { return recording.load() && position.load() < recordStart.load(); }
    juce::int64 getPosition() const noexcept { return position.load(); }
    void setPosition (juce::int64 pos);
    juce::int64 getRecordStart() const noexcept { return recordStart.load(); }
    juce::int64 getRecordedLength() const noexcept { return recordWritten.load(); }
    int getRecordingTrackId() const noexcept { return recordTrackId.load(); }
    /** Peaks of the take in progress (for live waveform drawing). */
    /** Appends peaks of newly recorded audio to out (clear out when a new take starts). */
    void getLivePeaks (std::vector<float>& out, int samplesPerPeak) const;

    std::atomic<bool> metronomeEnabled { false };
    std::atomic<bool> inputMonitoring { false };
    std::atomic<int>  countInBars { 0 };
    std::atomic<float> metronomeLevel { 0.5f };
    std::atomic<bool> recordStereo { false };

    /** Called on the message thread when a take has finished. */
    std::function<void (int trackId, juce::int64 start, SourcePtr source, juce::int64 latencyOffset)> onTakeFinished;

    // ---- meters
    std::atomic<float> masterPeakL { 0.0f }, masterPeakR { 0.0f }, inputPeak { 0.0f };
    LoudnessMeter loudness;
    int readAnalyser (float* dest, int maxSamples);
    double getCpuUsage() const { return deviceManager.getCpuUsage(); }
    double getSampleRate() const noexcept { return currentRate; }
    int getBlockSize() const noexcept { return currentBlock; }

    /** Offline rendering for export: must be called with Project::lock held. */
    void renderMix (juce::AudioBuffer<float>& out, juce::int64 pos, int numSamples, const float* const* input, int numInputs, bool liveMonitoring);
    void prepareForOffline();

    // ---- AudioIODeviceCallback
    void audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut,
                                           int numSamples, const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override;
    void audioDeviceStopped() override;

private:
    void timerCallback() override;
    void finishRecording();
    void renderMetronome (float* const* out, int numOut, juce::int64 pos, int n);
    void allocateScratch (int block);

    Project& project;
    double currentRate = 48000.0;
    int currentBlock = 512;

    std::atomic<bool> playing { false }, recording { false };
    std::atomic<juce::int64> position { 0 };
    std::atomic<juce::int64> recordStart { 0 }, recordWritten { 0 };
    std::atomic<int> recordTrackId { -1 };
    std::atomic<bool> stopRequested { false };
    int recordChannels = 1;

    // recording memory: pre-allocated chunks (allocation happens on the message thread)
    static constexpr int chunkSize = 1 << 17;
    static constexpr int maxChunks = 8192;
    std::unique_ptr<float[]> chunks[2][maxChunks];
    std::atomic<int> chunksAllocated { 0 };
    std::atomic<bool> recordOverflow { false };

    // scratch buffers
    juce::AudioBuffer<float> trackBuffer, mixBuffer, monoInput;

    // metronome
    double clickPhase = 0.0, clickEnv = 0.0, clickFreq = 1000.0;

    // analyser fifo
    juce::AbstractFifo analyserFifo { 16384 };
    std::vector<float> analyserData = std::vector<float> (16384, 0.0f);

    JUCE_DECLARE_NON_COPYABLE (AudioEngine)
};

} // namespace ethereal

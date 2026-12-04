#pragma once

#include "Project.h"
#include "DSP/NoiseReduction.h"

namespace ethereal
{

/** Clip / audio operations used by the UI. All are undoable. */
namespace processing
{
    bool splitClip (Project&, int clipId, juce::int64 at);
    bool splitAllAt (Project&, juce::int64 at, int onlyTrackId = -1);
    bool deleteClip (Project&, int clipId);
    int  duplicateClip (Project&, int clipId);
    bool normalizeClip (Project&, int clipId, float targetDb = -1.0f);
    bool setClipGain (Project&, int clipId, float gainDb);

    /** Replaces the clip's audio with a processed copy (runs on a background thread with a progress window). */
    bool processClip (Project&, int clipId, const juce::String& actionName,
                      std::function<bool (juce::AudioBuffer<float>&, double sampleRate, const noise::ProgressFn&)> fn);

    bool aiDenoiseClip (Project&, int clipId, float amount = 1.0f);
    bool spectralDenoiseClip (Project&, int clipId, const noise::NoiseProfile&, const noise::SpectralSettings&);
    bool reverseClip (Project&, int clipId);

    /** Copies the timeline audio of a track between two positions (for noise learning). */
    juce::AudioBuffer<float> extractTrackAudio (const Project&, int trackId, juce::int64 start, juce::int64 end);

    /** Imports an audio file onto a track; returns the new clip id or -1. */
    int importAudioFile (Project&, const juce::File&, int trackId, juce::int64 position, juce::String& error);
    juce::String getImportWildcard();
}

} // namespace ethereal

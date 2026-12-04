#include "AudioEngine.h"
#include "EffectChain.h"

namespace ethereal
{

AudioEngine::AudioEngine (Project& p) : project (p)
{
    for (int k = 0; k < 6; ++k)
    {
        chunks[0][k].reset (new float[(size_t) chunkSize]);
        chunks[1][k].reset (new float[(size_t) chunkSize]);
    }
    chunksAllocated = 6;
    allocateScratch (2048);
}

AudioEngine::~AudioEngine()
{
    shutdown();
}

void AudioEngine::initialise (const juce::XmlElement* savedState)
{
    auto err = deviceManager.initialise (2, 2, savedState, true);
    if (err.isNotEmpty())
    {
        DBG ("Audio device error: " << err);
    }
    deviceManager.addAudioCallback (this);
    startTimer (100);
}

void AudioEngine::shutdown()
{
    stopTimer();
    deviceManager.removeAudioCallback (this);
    deviceManager.closeAudioDevice();
}

void AudioEngine::allocateScratch (int block)
{
    trackBuffer.setSize (2, block, false, false, true);
    mixBuffer.setSize (2, block, false, false, true);
    monoInput.setSize (2, block, false, false, true);
}

void AudioEngine::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    currentRate = device->getCurrentSampleRate();
    currentBlock = juce::jmax (32, device->getCurrentBufferSizeSamples());
    allocateScratch (juce::jmax (currentBlock, 2048));
    project.prepareAllChains (currentRate, currentBlock);
    loudness.prepare (currentRate);

    if (std::abs (project.sampleRate - currentRate) > 0.5)
    {
        if (project.getLength() == 0)
            project.sampleRate = currentRate;
        else
            juce::MessageManager::callAsync ([this, rate = currentRate] { project.convertSampleRate (rate); });
    }
}

void AudioEngine::audioDeviceStopped() {}

void AudioEngine::prepareForOffline()
{
    allocateScratch (juce::jmax (currentBlock, 2048));
}

//==============================================================================
void AudioEngine::play()
{
    if (playing) return;
    loudness.reset();
    playing = true;
}

void AudioEngine::stop()
{
    const bool wasRecording = recording.load();
    {
        const juce::ScopedLock sl (project.lock);   // waits for the audio callback to finish its block
        playing = false;
        recording = false;
        if (wasRecording && position.load() < recordStart.load())
            position = recordStart.load();
    }
    if (wasRecording)
        finishRecording();
}

void AudioEngine::togglePlay()
{
    if (playing) stop(); else play();
}

void AudioEngine::setPosition (juce::int64 pos)
{
    if (recording) return;
    position = juce::jmax ((juce::int64) 0, pos);
}

bool AudioEngine::startRecording (int trackId)
{
    if (recording || project.findTrack (trackId) == nullptr)
        return false;

    const juce::ScopedLock sl (project.lock);
    auto* dev = deviceManager.getCurrentAudioDevice();
    const int activeIns = dev != nullptr ? dev->getActiveInputChannels().countNumberOfSetBits() : 0;
    if (activeIns == 0)
        return false;

    recordChannels = (recordStereo.load() && activeIns >= 2) ? 2 : 1;
    const juce::int64 start = position.load();
    const double samplesPerBeat = currentRate * 60.0 / project.bpm;
    const juce::int64 countIn = (juce::int64) (countInBars.load() * project.beatsPerBar * samplesPerBeat);

    recordStart = start;
    recordWritten = 0;
    recordOverflow = false;
    recordTrackId = trackId;
    position = start - countIn;
    loudness.reset();
    recording = true;
    playing = true;
    return true;
}

void AudioEngine::finishRecording()
{
    const juce::int64 n = recordWritten.load();
    const int trackId = recordTrackId.load();
    recordTrackId = -1;

    if (n > (juce::int64) (currentRate * 0.05))
    {
        juce::AudioBuffer<float> buf (recordChannels, (int) n);
        for (int ch = 0; ch < recordChannels; ++ch)
        {
            juce::int64 copied = 0;
            for (int k = 0; copied < n && k < chunksAllocated.load(); ++k)
            {
                const int len = (int) juce::jmin ((juce::int64) chunkSize, n - copied);
                buf.copyFrom (ch, (int) copied, chunks[ch][k].get(), len);
                copied += len;
            }
        }

        juce::int64 latency = 0;
        if (auto* dev = deviceManager.getCurrentAudioDevice())
            latency = dev->getInputLatencyInSamples() + dev->getOutputLatencyInSamples();
        latency = juce::jlimit ((juce::int64) 0, n / 2, latency);

        auto source = project.makeSource (std::move (buf), "Take", currentRate);
        if (onTakeFinished)
            onTakeFinished (trackId, recordStart.load(), source, latency);
    }
    recordWritten = 0;

    // release memory beyond the pre-allocated pool
    for (int k = 6; k < chunksAllocated.load(); ++k)
    {
        chunks[0][k].reset();
        chunks[1][k].reset();
    }
    chunksAllocated = juce::jmin (6, chunksAllocated.load());
}

void AudioEngine::timerCallback()
{
    // keep enough recording memory ahead of the write position
    const int needed = juce::jmin (maxChunks, (int) (recordWritten.load() / chunkSize) + 6);
    int have = chunksAllocated.load();
    while (have < needed)
    {
        chunks[0][have].reset (new float[(size_t) chunkSize]);
        chunks[1][have].reset (new float[(size_t) chunkSize]);
        ++have;
        chunksAllocated = have;
    }
}

void AudioEngine::getLivePeaks (std::vector<float>& out, int samplesPerPeak) const
{
    // Incremental: only complete blocks after the ones already in 'out' are appended.
    const juce::int64 n = recordWritten.load();
    samplesPerPeak = juce::jmax (1, samplesPerPeak);
    if ((juce::int64) out.size() * samplesPerPeak > n)
        out.clear();   // a new take started

    for (juce::int64 s = (juce::int64) out.size() * samplesPerPeak; s + samplesPerPeak <= n; s += samplesPerPeak)
    {
        float pk = 0.0f;
        for (juce::int64 i = s; i < s + samplesPerPeak; i += 2)
        {
            const int k = (int) (i / chunkSize), off = (int) (i % chunkSize);
            if (k >= chunksAllocated.load() || chunks[0][k] == nullptr) return;
            pk = juce::jmax (pk, std::abs (chunks[0][k][(size_t) off]));
        }
        out.push_back (pk);
    }
}

int AudioEngine::readAnalyser (float* dest, int maxSamples)
{
    const auto scope = analyserFifo.read (juce::jmin (maxSamples, analyserFifo.getNumReady()));
    if (scope.blockSize1 > 0) std::memcpy (dest, analyserData.data() + scope.startIndex1, sizeof (float) * (size_t) scope.blockSize1);
    if (scope.blockSize2 > 0) std::memcpy (dest + scope.blockSize1, analyserData.data() + scope.startIndex2, sizeof (float) * (size_t) scope.blockSize2);
    return scope.blockSize1 + scope.blockSize2;
}

//==============================================================================
namespace
{
    inline float fadeCurve (double x) noexcept { return (float) std::sin (juce::MathConstants<double>::halfPi * juce::jlimit (0.0, 1.0, x)); }

    void mixClip (const Clip& c, const std::vector<Clip>& all, juce::AudioBuffer<float>& dst, juce::int64 pos, int n)
    {
        if (c.source == nullptr) return;
        const juce::int64 s = juce::jmax (pos, c.start), e = juce::jmin (pos + n, c.end());
        if (s >= e) return;

        // automatic crossfades with overlapping neighbours
        juce::int64 fin = c.fadeIn, fout = c.fadeOut;
        for (auto& o : all)
        {
            if (o.id == c.id) continue;
            if (o.start <= c.start && o.end() > c.start && o.id != c.id)
                fin = juce::jmax (fin, juce::jmin (o.end(), c.end()) - c.start);
            else if (o.start > c.start && o.start < c.end())
                fout = juce::jmax (fout, c.end() - o.start);
        }

        const float g = c.gainDb <= -96.0f ? 0.0f : std::pow (10.0f, c.gainDb * 0.05f);
        const auto& src = c.source->buffer;
        const juce::int64 srcLen = src.getNumSamples();
        const float* sl = src.getReadPointer (0);
        const float* sr = src.getNumChannels() > 1 ? src.getReadPointer (1) : sl;
        float* dl = dst.getWritePointer (0);
        float* dr = dst.getWritePointer (1);

        for (juce::int64 t = s; t < e; ++t)
        {
            const juce::int64 rel = t - c.start;
            const juce::int64 idx = c.offset + rel;
            if (idx < 0) continue;
            if (idx >= srcLen) break;
            float f = g;
            if (rel < fin)                 f *= fadeCurve ((double) rel / (double) fin);
            if (c.length - rel < fout)     f *= fadeCurve ((double) (c.length - rel) / (double) fout);
            const int o = (int) (t - pos);
            dl[o] += sl[idx] * f;
            dr[o] += sr[idx] * f;
        }
    }

    inline float panLeft (float pan) noexcept  { return juce::jmin (1.0f, 1.0f - pan); }
    inline float panRight (float pan) noexcept { return juce::jmin (1.0f, 1.0f + pan); }
}

void AudioEngine::renderMix (juce::AudioBuffer<float>& out, juce::int64 pos, int n, const float* const* input, int numInputs, bool liveMonitoring)
{
    jassert (n <= trackBuffer.getNumSamples());
    out.clear (0, 0, n);
    out.clear (1, 0, n);
    const bool solo = project.anySolo();
    const bool includeClips = playing.load() || ! liveMonitoring;   // offline render always includes clips
    const bool recordingNow = recording.load();
    const int recTrack = recordTrackId.load();

    juce::AudioBuffer<float> tb (trackBuffer.getArrayOfWritePointers(), 2, n);

    for (auto& tp : project.tracks)
    {
        auto& t = *tp;
        tb.clear();

        if (includeClips)
            for (auto& c : t.clips)
            {
                // don't play back old material underneath the take being recorded
                if (recordingNow && t.id == recTrack && pos >= recordStart.load() && c.end() > recordStart.load())
                    continue;
                mixClip (c, t.clips, tb, pos, n);
            }

        if (liveMonitoring && input != nullptr && numInputs > 0 && inputMonitoring.load() && (t.armed || t.id == recTrack))
        {
            tb.addFrom (0, 0, input[0], n);
            tb.addFrom (1, 0, numInputs > 1 && recordStereo.load() ? input[1] : input[0], n);
        }

        t.fx->setHostBpm (project.bpm);
        t.fx->process (tb);

        float g0, g1, p0, p1;
        if (t.volumeAuto.isActive())
        {
            g0 = automationToGain (t.volumeAuto.valueAt (pos));
            g1 = automationToGain (t.volumeAuto.valueAt (pos + n));
        }
        else
            g0 = g1 = juce::Decibels::decibelsToGain (t.volumeDb, -96.0f);

        if (t.panAuto.isActive())
        {
            p0 = t.panAuto.valueAt (pos) * 2.0f - 1.0f;
            p1 = t.panAuto.valueAt (pos + n) * 2.0f - 1.0f;
        }
        else
            p0 = p1 = t.pan;

        if (t.mute || (solo && ! t.solo))
            g0 = g1 = 0.0f;

        out.addFromWithRamp (0, 0, tb.getReadPointer (0), n, g0 * panLeft (p0),  g1 * panLeft (p1));
        out.addFromWithRamp (1, 0, tb.getReadPointer (1), n, g0 * panRight (p0), g1 * panRight (p1));

        const float pkL = tb.getMagnitude (0, 0, n) * g1 * panLeft (p1);
        const float pkR = tb.getMagnitude (1, 0, n) * g1 * panRight (p1);
        if (pkL > t.meterL.load()) t.meterL = pkL;
        if (pkR > t.meterR.load()) t.meterR = pkR;
    }

    juce::AudioBuffer<float> ob (out.getArrayOfWritePointers(), 2, n);
    project.masterFx->setHostBpm (project.bpm);
    project.masterFx->process (ob);
    ob.applyGain (juce::Decibels::decibelsToGain (project.masterVolumeDb, -96.0f));
}

void AudioEngine::renderMetronome (float* const* out, int numOut, juce::int64 pos, int n)
{
    const bool counting = recording.load() && pos < recordStart.load();
    if (! counting && ! (metronomeEnabled.load() && playing.load()))
    {
        clickEnv = 0.0;
        return;
    }
    const double samplesPerBeat = currentRate * 60.0 / project.bpm;
    const double decay = std::exp (-1.0 / (0.025 * currentRate));
    const float level = metronomeLevel.load() * (counting ? 1.0f : 0.8f);
    const juce::int64 base = counting ? recordStart.load() : 0;   // count-in aligned to record start

    for (int i = 0; i < n; ++i)
    {
        const juce::int64 t = pos + i - base;
        const double beatPos = (double) t / samplesPerBeat;
        const juce::int64 beat = (juce::int64) std::floor (beatPos);
        const juce::int64 beatStart = (juce::int64) std::llround ((double) beat * samplesPerBeat);
        if (t == beatStart)
        {
            const int inBar = (int) (((beat % project.beatsPerBar) + project.beatsPerBar) % project.beatsPerBar);
            clickFreq = inBar == 0 ? 1600.0 : 1100.0;
            clickEnv = inBar == 0 ? 1.0 : 0.7;
            clickPhase = 0.0;
        }
        if (clickEnv > 1.0e-4)
        {
            const float s = (float) (std::sin (clickPhase) * clickEnv) * level * 0.5f;
            clickPhase += juce::MathConstants<double>::twoPi * clickFreq / currentRate;
            clickEnv *= decay;
            for (int ch = 0; ch < juce::jmin (2, numOut); ++ch)
                if (out[ch] != nullptr) out[ch][i] += s;
        }
    }
}

void AudioEngine::audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut,
                                                    int numSamples, const juce::AudioIODeviceCallbackContext&)
{
    juce::ScopedNoDenormals noDenormals;

    // input meter
    if (numIn > 0 && in[0] != nullptr)
    {
        float pk = 0.0f;
        for (int i = 0; i < numSamples; ++i) pk = juce::jmax (pk, std::abs (in[0][i]));
        if (pk > inputPeak.load()) inputPeak = pk;
    }

    const juce::ScopedTryLock sl (project.lock);
    if (! sl.isLocked())
    {
        for (int ch = 0; ch < numOut; ++ch)
            if (out[ch] != nullptr) juce::FloatVectorOperations::clear (out[ch], numSamples);
        return;
    }

    const int maxBlock = trackBuffer.getNumSamples();
    for (int done = 0; done < numSamples;)
    {
        int n = juce::jmin (maxBlock, numSamples - done);
        juce::int64 pos = position.load();

        // loop wrap (not while recording)
        const bool looping = project.loopEnabled && playing.load() && ! recording.load() && project.loopEnd > project.loopStart;
        if (looping)
        {
            if (pos >= project.loopEnd) pos = project.loopStart;
            n = (int) juce::jmin ((juce::int64) n, project.loopEnd - pos);
        }

        const float* inputs[2] = { nullptr, nullptr };
        const int usableIns = juce::jmin (2, numIn);
        for (int ch = 0; ch < usableIns; ++ch)
            inputs[ch] = in[ch] != nullptr ? in[ch] + done : nullptr;
        const bool haveInput = usableIns > 0 && inputs[0] != nullptr;

        juce::AudioBuffer<float> mix (mixBuffer.getArrayOfWritePointers(), 2, n);
        renderMix (mix, pos, n, haveInput ? inputs : nullptr, haveInput ? usableIns : 0, true);

        // capture
        if (recording.load() && haveInput && pos + n > recordStart.load())
        {
            juce::int64 w = recordWritten.load();
            const int first = (int) juce::jmax ((juce::int64) 0, recordStart.load() - pos);
            const int allocated = chunksAllocated.load();
            for (int i = first; i < n; ++i)
            {
                const int k = (int) (w / chunkSize), off = (int) (w % chunkSize);
                if (k >= allocated) { recordOverflow = true; break; }
                chunks[0][k][(size_t) off] = inputs[0][i];
                if (recordChannels > 1) chunks[1][k][(size_t) off] = inputs[1] != nullptr ? inputs[1][i] : inputs[0][i];
                ++w;
            }
            recordWritten = w;
        }

        // write device outputs
        float* outs[2] = { numOut > 0 ? out[0] + done : nullptr, numOut > 1 ? out[1] + done : nullptr };
        for (int ch = 0; ch < 2; ++ch)
            if (outs[ch] != nullptr)
                juce::FloatVectorOperations::copy (outs[ch], mix.getReadPointer (ch), n);

        // meters + analyser (before the click so they show the actual mix)
        const float pkL = mix.getMagnitude (0, 0, n), pkR = mix.getMagnitude (1, 0, n);
        if (pkL > masterPeakL.load()) masterPeakL = pkL;
        if (pkR > masterPeakR.load()) masterPeakR = pkR;
        if (playing.load())
            loudness.process (mix.getReadPointer (0), mix.getReadPointer (1), n);

        {
            const auto scope = analyserFifo.write (juce::jmin (n, analyserFifo.getFreeSpace()));
            const float* l = mix.getReadPointer (0);
            const float* r = mix.getReadPointer (1);
            for (int i = 0; i < scope.blockSize1; ++i) analyserData[(size_t) (scope.startIndex1 + i)] = 0.5f * (l[i] + r[i]);
            for (int i = 0; i < scope.blockSize2; ++i) analyserData[(size_t) (scope.startIndex2 + i)] = 0.5f * (l[scope.blockSize1 + i] + r[scope.blockSize1 + i]);
        }

        renderMetronome (outs, 2, pos, n);

        if (playing.load())
            position = pos + n;
        done += n;
    }

    for (int ch = 2; ch < numOut; ++ch)
        if (out[ch] != nullptr) juce::FloatVectorOperations::clear (out[ch], numSamples);
}

} // namespace ethereal

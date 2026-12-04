#include "Project.h"
#include "EffectChain.h"
#include "PluginHost.h"
#include "DSP/Resample.h"

namespace ethereal
{

//==============================================================================
void AudioSourceData::buildPeaks()
{
    const int n = buffer.getNumSamples();
    const int blocks = (n + peakBlock - 1) / peakBlock;
    peakMin.assign ((size_t) blocks, 0.0f);
    peakMax.assign ((size_t) blocks, 0.0f);
    const int chans = buffer.getNumChannels();
    for (int b = 0; b < blocks; ++b)
    {
        float mn = 0.0f, mx = 0.0f;
        const int start = b * peakBlock, end = juce::jmin (n, start + peakBlock);
        for (int ch = 0; ch < chans; ++ch)
        {
            const float* d = buffer.getReadPointer (ch);
            for (int i = start; i < end; ++i)
            {
                mn = juce::jmin (mn, d[i]);
                mx = juce::jmax (mx, d[i]);
            }
        }
        peakMin[(size_t) b] = mn;
        peakMax[(size_t) b] = mx;
    }
}

//==============================================================================
float AutomationLane::valueAt (juce::int64 t) const noexcept
{
    if (points.empty()) return 0.0f;
    if (t <= points.front().time) return points.front().value;
    if (t >= points.back().time)  return points.back().value;
    auto it = std::upper_bound (points.begin(), points.end(), t, [] (juce::int64 v, const AutomationPoint& p) { return v < p.time; });
    const auto& b = *it;
    const auto& a = *(it - 1);
    const double frac = (double) (t - a.time) / (double) juce::jmax ((juce::int64) 1, b.time - a.time);
    return (float) (a.value + (b.value - a.value) * frac);
}

void AutomationLane::sort()
{
    std::sort (points.begin(), points.end(), [] (const AutomationPoint& a, const AutomationPoint& b) { return a.time < b.time; });
}

//==============================================================================
Track::Track() : fx (std::make_unique<EffectChain>()) {}
Track::~Track() = default;

juce::int64 Track::getEnd() const
{
    juce::int64 e = 0;
    for (auto& c : clips) e = juce::jmax (e, c.end());
    return e;
}

//==============================================================================
namespace
{
    struct SnapshotAction : public juce::UndoableAction
    {
        SnapshotAction (Project& p, ProjectSnapshot b, ProjectSnapshot a) : project (p), before (std::move (b)), after (std::move (a)) {}
        bool perform() override { project.restore (after); return true; }
        bool undo() override    { project.restore (before); return true; }
        int getSizeInUnits() override { return 10; }
        Project& project;
        ProjectSnapshot before, after;
    };
}

Project::Project() : masterFx (std::make_unique<EffectChain>()) {}
Project::~Project()
{
    const juce::ScopedLock sl (lock);
    tracks.clear();
}

Track* Project::addTrack (const juce::String& name)
{
    auto t = std::make_unique<Track>();
    t->id = newId();
    t->colourIndex = (int) tracks.size();
    t->name = name.isNotEmpty() ? name : "Track " + juce::String ((int) tracks.size() + 1);
    t->fx->prepare (preparedRate, preparedBlock);
    auto* raw = t.get();
    {
        const juce::ScopedLock sl (lock);
        tracks.push_back (std::move (t));
    }
    changed();
    return raw;
}

void Project::removeTrack (int trackId)
{
    std::unique_ptr<Track> doomed;
    {
        const juce::ScopedLock sl (lock);
        for (auto it = tracks.begin(); it != tracks.end(); ++it)
            if ((*it)->id == trackId)
            {
                doomed = std::move (*it);
                tracks.erase (it);
                break;
            }
    }
    doomed.reset();   // destroy outside the lock (plug-ins can be slow to delete)
    undoManager.clearUndoHistory();
    changed();
}

void Project::moveTrack (int trackId, int newIndex)
{
    const juce::ScopedLock sl (lock);
    const int idx = indexOfTrack (trackId);
    if (idx < 0) return;
    newIndex = juce::jlimit (0, (int) tracks.size() - 1, newIndex);
    auto t = std::move (tracks[(size_t) idx]);
    tracks.erase (tracks.begin() + idx);
    tracks.insert (tracks.begin() + newIndex, std::move (t));
    changed();
}

Track* Project::findTrack (int trackId) const
{
    for (auto& t : tracks)
        if (t->id == trackId) return t.get();
    return nullptr;
}

int Project::indexOfTrack (int trackId) const
{
    for (size_t i = 0; i < tracks.size(); ++i)
        if (tracks[i]->id == trackId) return (int) i;
    return -1;
}

Clip* Project::findClip (int clipId, Track** owner) const
{
    for (auto& t : tracks)
        for (auto& c : t->clips)
            if (c.id == clipId)
            {
                if (owner) *owner = t.get();
                return &c;
            }
    return nullptr;
}

bool Project::anySolo() const
{
    for (auto& t : tracks) if (t->solo) return true;
    return false;
}

juce::int64 Project::getLength() const
{
    juce::int64 e = 0;
    for (auto& t : tracks) e = juce::jmax (e, t->getEnd());
    return e;
}

SourcePtr Project::makeSource (juce::AudioBuffer<float>&& buffer, const juce::String& name, double rate)
{
    auto s = std::make_shared<AudioSourceData>();
    s->id = newId();
    s->name = name;
    s->sampleRate = rate;
    s->buffer = std::move (buffer);
    s->buildPeaks();
    return s;
}

//==============================================================================
ProjectSnapshot Project::snapshot() const
{
    ProjectSnapshot s;
    for (auto& t : tracks)
        s.tracks.push_back ({ t->id, t->clips, t->volumeAuto, t->panAuto });
    return s;
}

void Project::restore (const ProjectSnapshot& s)
{
    {
        const juce::ScopedLock sl (lock);
        for (auto& ts : s.tracks)
            if (auto* t = findTrack (ts.trackId))
            {
                t->clips = ts.clips;
                t->volumeAuto = ts.volumeAuto;
                t->panAuto = ts.panAuto;
            }
    }
    changed();
}

void Project::commit (const ProjectSnapshot& before, const juce::String& actionName)
{
    undoManager.beginNewTransaction (actionName);
    undoManager.perform (new SnapshotAction (*this, before, snapshot()), actionName);
}

void Project::edit (const juce::String& actionName, const std::function<void()>& fn)
{
    auto before = snapshot();
    {
        const juce::ScopedLock sl (lock);
        fn();
    }
    commit (before, actionName);
}

void Project::changed()
{
    dirty = true;
    sendChangeMessage();
}

void Project::prepareAllChains (double sr, int block)
{
    const juce::ScopedLock sl (lock);
    preparedRate = sr;
    preparedBlock = block;
    for (auto& t : tracks) t->fx->prepare (sr, block);
    masterFx->prepare (sr, block);
}

void Project::clear()
{
    std::vector<std::unique_ptr<Track>> doomed;
    {
        const juce::ScopedLock sl (lock);
        doomed = std::move (tracks);
        tracks.clear();
        auto newMaster = std::make_unique<EffectChain>();
        newMaster->prepare (preparedRate, preparedBlock);
        std::swap (masterFx, newMaster);
        masterVolumeDb = 0.0f;
        bpm = 120.0; beatsPerBar = 4;
        loopStart = loopEnd = 0; loopEnabled = false;
        sampleRate = preparedRate;
        file = juce::File();
    }
    doomed.clear();
    undoManager.clearUndoHistory();
    dirty = false;
    sendChangeMessage();
}

void Project::convertSampleRate (double newRate)
{
    if (std::abs (newRate - sampleRate) < 0.5) return;
    const double ratio = newRate / sampleRate;
    std::map<int, SourcePtr> converted;
    const juce::ScopedLock sl (lock);
    auto scale = [ratio] (juce::int64 v) { return (juce::int64) std::llround ((double) v * ratio); };
    for (auto& t : tracks)
    {
        for (auto& c : t->clips)
        {
            if (c.source && converted.find (c.source->id) == converted.end())
            {
                auto buf = resampleBuffer (c.source->buffer, sampleRate, newRate);
                auto s = std::make_shared<AudioSourceData>();
                s->id = c.source->id; s->name = c.source->name; s->sampleRate = newRate;
                s->buffer = std::move (buf);
                s->buildPeaks();
                converted[c.source->id] = s;
            }
            if (c.source) c.source = converted[c.source->id];
            c.start = scale (c.start); c.offset = scale (c.offset); c.length = scale (c.length);
            c.fadeIn = scale (c.fadeIn); c.fadeOut = scale (c.fadeOut);
            if (c.source) c.length = juce::jmin (c.length, c.source->getLength() - c.offset);
        }
        for (auto* lane : { &t->volumeAuto, &t->panAuto })
            for (auto& p : lane->points) p.time = scale (p.time);
    }
    loopStart = scale (loopStart); loopEnd = scale (loopEnd);
    sampleRate = newRate;
    undoManager.clearUndoHistory();
    sendChangeMessage();
}

//==============================================================================
//  Persistence
//==============================================================================
static juce::ValueTree laneToTree (const juce::String& type, const AutomationLane& lane)
{
    juce::ValueTree t (type);
    for (auto& p : lane.points)
    {
        juce::ValueTree pt ("PT");
        pt.setProperty ("t", (juce::int64) p.time, nullptr);
        pt.setProperty ("v", p.value, nullptr);
        t.addChild (pt, -1, nullptr);
    }
    return t;
}

static void treeToLane (const juce::ValueTree& t, AutomationLane& lane)
{
    lane.points.clear();
    for (auto pt : t)
        lane.points.push_back ({ (juce::int64) pt["t"], (float) pt["v"] });
    lane.sort();
}

juce::ValueTree Project::createState (std::vector<SourcePtr>& sourcesOut) const
{
    juce::ValueTree root ("ETHEREAL_PROJECT");
    root.setProperty ("version", 1, nullptr);
    root.setProperty ("sampleRate", sampleRate, nullptr);
    root.setProperty ("bpm", bpm, nullptr);
    root.setProperty ("beatsPerBar", beatsPerBar, nullptr);
    root.setProperty ("loopStart", (juce::int64) loopStart, nullptr);
    root.setProperty ("loopEnd", (juce::int64) loopEnd, nullptr);
    root.setProperty ("loopEnabled", loopEnabled, nullptr);
    root.setProperty ("masterVolumeDb", masterVolumeDb, nullptr);
    root.setProperty ("nextId", nextId, nullptr);

    juce::ValueTree master ("MASTER");
    master.addChild (masterFx->toValueTree(), -1, nullptr);
    root.addChild (master, -1, nullptr);

    std::set<int> seen;
    for (auto& t : tracks)
    {
        juce::ValueTree tt ("TRACK");
        tt.setProperty ("id", t->id, nullptr);
        tt.setProperty ("name", t->name, nullptr);
        tt.setProperty ("colour", t->colourIndex, nullptr);
        tt.setProperty ("volumeDb", t->volumeDb, nullptr);
        tt.setProperty ("pan", t->pan, nullptr);
        tt.setProperty ("mute", t->mute, nullptr);
        tt.setProperty ("solo", t->solo, nullptr);
        tt.addChild (t->fx->toValueTree(), -1, nullptr);
        tt.addChild (laneToTree ("VOLAUTO", t->volumeAuto), -1, nullptr);
        tt.addChild (laneToTree ("PANAUTO", t->panAuto), -1, nullptr);

        juce::ValueTree clipsTree ("CLIPS");
        for (auto& c : t->clips)
        {
            if (c.source == nullptr) continue;
            juce::ValueTree ct ("CLIP");
            ct.setProperty ("id", c.id, nullptr);
            ct.setProperty ("source", c.source->id, nullptr);
            ct.setProperty ("name", c.name, nullptr);
            ct.setProperty ("start", (juce::int64) c.start, nullptr);
            ct.setProperty ("offset", (juce::int64) c.offset, nullptr);
            ct.setProperty ("length", (juce::int64) c.length, nullptr);
            ct.setProperty ("fadeIn", (juce::int64) c.fadeIn, nullptr);
            ct.setProperty ("fadeOut", (juce::int64) c.fadeOut, nullptr);
            ct.setProperty ("gainDb", c.gainDb, nullptr);
            clipsTree.addChild (ct, -1, nullptr);
            if (seen.insert (c.source->id).second)
                sourcesOut.push_back (c.source);
        }
        tt.addChild (clipsTree, -1, nullptr);
        root.addChild (tt, -1, nullptr);
    }
    return root;
}

bool Project::writeArchive (const juce::File& f, const juce::ValueTree& state, const std::vector<SourcePtr>& sources, juce::String& error)
{
    juce::ZipFile::Builder zip;
    auto xmlText = state.toXmlString();
    zip.addEntry (new juce::MemoryInputStream (xmlText.toRawUTF8(), xmlText.getNumBytesAsUTF8(), true), 6, "project.xml", juce::Time::getCurrentTime());

    juce::FlacAudioFormat flac;
    for (auto& s : sources)
    {
        juce::MemoryBlock data;
        {
            auto* mo = new juce::MemoryOutputStream (data, false);   // writes into 'data', owned by the writer
            std::unique_ptr<juce::AudioFormatWriter> writer (flac.createWriterFor (mo, s->sampleRate, (unsigned int) s->buffer.getNumChannels(), 24, {}, 5));
            if (writer == nullptr) { delete mo; error = "Could not encode audio"; return false; }
            writer->writeFromAudioSampleBuffer (s->buffer, 0, s->buffer.getNumSamples());
        }   // writer finalises the FLAC stream and deletes 'mo' here
        zip.addEntry (new juce::MemoryInputStream (data, true), 0, "audio/src_" + juce::String (s->id) + ".flac", juce::Time::getCurrentTime());
    }

    juce::TemporaryFile temp (f);
    {
        juce::FileOutputStream out (temp.getFile());
        if (! out.openedOk()) { error = "Cannot write to " + f.getFullPathName(); return false; }
        if (! zip.writeToStream (out, nullptr)) { error = "Failed to write project archive"; return false; }
        out.flush();
    }
    if (! temp.overwriteTargetFileWithTemporary()) { error = "Could not replace " + f.getFullPathName(); return false; }
    return true;
}

bool Project::save (const juce::File& f, juce::String& error)
{
    std::vector<SourcePtr> sources;
    auto state = createState (sources);
    if (! writeArchive (f, state, sources, error))
        return false;
    file = f;
    dirty = false;
    sendChangeMessage();
    return true;
}

bool Project::load (const juce::File& f, PluginHost& host, juce::String& error)
{
    juce::ZipFile zip (f);
    const auto* xmlEntry = zip.getEntry ("project.xml");
    if (xmlEntry == nullptr) { error = "Not an Ethereal project file."; return false; }

    std::unique_ptr<juce::InputStream> xmlStream (zip.createStreamForEntry (*xmlEntry));
    auto xml = juce::XmlDocument::parse (xmlStream->readEntireStreamAsString());
    if (xml == nullptr) { error = "Project data is damaged."; return false; }
    auto root = juce::ValueTree::fromXml (*xml);
    if (! root.hasType ("ETHEREAL_PROJECT")) { error = "Project data is damaged."; return false; }

    // ---- audio sources
    std::map<int, SourcePtr> sources;
    juce::FlacAudioFormat flac;
    for (int i = 0; i < zip.getNumEntries(); ++i)
    {
        const auto* e = zip.getEntry (i);
        if (! e->filename.startsWith ("audio/src_")) continue;
        const int id = e->filename.fromFirstOccurrenceOf ("src_", false, false).upToFirstOccurrenceOf (".", false, false).getIntValue();
        auto* stream = zip.createStreamForEntry (i);
        if (stream == nullptr) continue;
        // decode from memory (zip streams are not seekable enough for FLAC)
        juce::MemoryBlock mb;
        stream->readIntoMemoryBlock (mb);
        delete stream;
        std::unique_ptr<juce::AudioFormatReader> reader (flac.createReaderFor (new juce::MemoryInputStream (mb, true), true));
        if (reader == nullptr) continue;
        juce::AudioBuffer<float> buf ((int) reader->numChannels, (int) reader->lengthInSamples);
        reader->read (&buf, 0, (int) reader->lengthInSamples, 0, true, true);
        auto s = std::make_shared<AudioSourceData>();
        s->id = id; s->sampleRate = reader->sampleRate; s->buffer = std::move (buf);
        s->buildPeaks();
        sources[id] = s;
    }

    clear();
    const juce::ScopedLock sl (lock);
    sampleRate = (double) root.getProperty ("sampleRate", preparedRate);
    bpm = (double) root.getProperty ("bpm", 120.0);
    beatsPerBar = (int) root.getProperty ("beatsPerBar", 4);
    loopStart = (juce::int64) root["loopStart"];
    loopEnd = (juce::int64) root["loopEnd"];
    loopEnabled = (bool) root["loopEnabled"];
    masterVolumeDb = (float) root["masterVolumeDb"];
    nextId = juce::jmax (1, (int) root["nextId"]);

    masterFx->prepare (preparedRate, preparedBlock);
    masterFx->fromValueTree (root.getChildWithName ("MASTER").getChildWithName ("CHAIN"), &host);

    for (auto tt : root)
    {
        if (! tt.hasType ("TRACK")) continue;
        auto t = std::make_unique<Track>();
        t->id = (int) tt["id"];
        t->name = tt["name"].toString();
        t->colourIndex = (int) tt["colour"];
        t->volumeDb = (float) tt["volumeDb"];
        t->pan = (float) tt["pan"];
        t->mute = (bool) tt["mute"];
        t->solo = (bool) tt["solo"];
        t->fx->prepare (preparedRate, preparedBlock);
        t->fx->fromValueTree (tt.getChildWithName ("CHAIN"), &host);
        treeToLane (tt.getChildWithName ("VOLAUTO"), t->volumeAuto);
        treeToLane (tt.getChildWithName ("PANAUTO"), t->panAuto);
        for (auto ct : tt.getChildWithName ("CLIPS"))
        {
            Clip c;
            c.id = (int) ct["id"];
            auto it = sources.find ((int) ct["source"]);
            if (it == sources.end()) continue;
            c.source = it->second;
            c.name = ct["name"].toString();
            c.start = (juce::int64) ct["start"];
            c.offset = (juce::int64) ct["offset"];
            c.length = (juce::int64) ct["length"];
            c.fadeIn = (juce::int64) ct["fadeIn"];
            c.fadeOut = (juce::int64) ct["fadeOut"];
            c.gainDb = (float) ct["gainDb"];
            t->clips.push_back (c);
        }
        nextId = juce::jmax (nextId, t->id + 1);
        for (auto& c : t->clips) nextId = juce::jmax (nextId, c.id + 1);
        tracks.push_back (std::move (t));
    }
    for (auto& [id, s] : sources) nextId = juce::jmax (nextId, id + 1);

    file = f;
    if (std::abs (sampleRate - preparedRate) > 0.5)
        convertSampleRate (preparedRate);
    dirty = false;
    undoManager.clearUndoHistory();
    sendChangeMessage();
    return true;
}

} // namespace ethereal

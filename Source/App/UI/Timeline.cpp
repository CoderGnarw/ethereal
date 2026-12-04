#include "Timeline.h"
#include "App/EffectChain.h"
#include "App/Processing.h"

namespace ethereal
{

namespace
{
    constexpr float clipCorner = 5.0f;
    constexpr float nameBarHeight = 15.0f;
    constexpr float edgeGrab = 6.0f;
    constexpr juce::int64 minClipLength = 64;
}

Timeline::Timeline (Project& p, AudioEngine& e, EditorState& s) : project (p), engine (e), state (s)
{
    project.addChangeListener (this);
    state.addChangeListener (this);

    addTrackButton.getProperties().set ("flat", true);
    addTrackButton.setTooltip ("Add a new audio track (Ctrl+T)");
    addTrackButton.onClick = [this] { if (onAddTrack) onAddTrack(); };
    addAndMakeVisible (addTrackButton);

    for (auto* sb : { &hScroll, &vScroll })
    {
        sb->setAutoHide (false);
        sb->addListener (this);
        sb->setColour (juce::ScrollBar::thumbColourId, colours::bg4);
        addAndMakeVisible (sb);
    }

    rebuildHeaders();
    startTimerHz (40);
}

Timeline::~Timeline()
{
    project.removeChangeListener (this);
    state.removeChangeListener (this);
    stopTimer();
}

//==============================================================================
juce::Rectangle<int> Timeline::lanesArea() const
{
    return getLocalBounds().withTrimmedLeft (headerWidth).withTrimmedTop (rulerHeight)
                           .withTrimmedRight (scrollSize).withTrimmedBottom (scrollSize);
}

juce::Rectangle<int> Timeline::rulerArea() const
{
    return { headerWidth, 0, getWidth() - headerWidth - scrollSize, rulerHeight };
}

float Timeline::sampleToX (juce::int64 s) const
{
    return (float) headerWidth + (float) (((double) s / project.sampleRate - state.viewStartSeconds) * state.pixelsPerSecond);
}

juce::int64 Timeline::xToSample (float x) const
{
    const double secs = state.viewStartSeconds + (double) (x - (float) headerWidth) / state.pixelsPerSecond;
    return (juce::int64) std::llround (secs * project.sampleRate);
}

juce::Rectangle<int> Timeline::laneBounds (int index) const
{
    return { headerWidth, rulerHeight + index * state.trackHeight - state.scrollY, lanesArea().getWidth(), state.trackHeight };
}

int Timeline::trackIndexAtY (int y) const
{
    if (y < rulerHeight) return -1;
    const int idx = (y - rulerHeight + state.scrollY) / state.trackHeight;
    return idx >= 0 && idx < (int) project.tracks.size() ? idx : -1;
}

juce::Rectangle<float> Timeline::clipBounds (int trackIndex, const Clip& c) const
{
    auto lane = laneBounds (trackIndex).toFloat().reduced (0.0f, 4.0f);
    const float x0 = sampleToX (c.start), x1 = sampleToX (c.end());
    return { x0, lane.getY(), juce::jmax (2.0f, x1 - x0), lane.getHeight() };
}

double Timeline::gridSeconds() const
{
    const double beat = 60.0 / project.bpm;
    double grid = beat;
    while (grid * state.pixelsPerSecond < 14.0) grid *= 2.0;
    while (grid * state.pixelsPerSecond > 90.0 && grid > beat / 8.0) grid *= 0.5;
    return grid;
}

juce::int64 Timeline::snap (juce::int64 s, const juce::ModifierKeys& mods) const
{
    if (! state.snapToGrid || mods.isAltDown())
        return s;
    // snap to the playhead first if close
    const juce::int64 ph = engine.getPosition();
    if (std::abs (sampleToX (s) - sampleToX (ph)) < 7.0f)
        return ph;
    const double g = gridSeconds() * project.sampleRate;
    return (juce::int64) std::llround (std::round ((double) s / g) * g);
}

//==============================================================================
void Timeline::rebuildHeaders()
{
    std::vector<int> ids;
    for (auto& t : project.tracks) ids.push_back (t->id);
    bool same = (int) ids.size() == headers.size();
    for (int i = 0; same && i < headers.size(); ++i)
        same = headers[i]->getTrackId() == ids[(size_t) i];

    if (! same)
    {
        headers.clear();
        for (int id : ids)
        {
            auto* h = headers.add (new TrackHeader (project, engine, state, id));
            h->onFxClicked = [this] (int tid) { if (onTrackFx) onTrackFx (tid); };
            h->onArmClicked = [this] (int tid) { if (onArm) onArm (tid); };
            h->onDeleteRequested = [this] (int tid) { if (onDeleteTrack) onDeleteTrack (tid); };
            h->onAutomationToggled = [this] (int) { repaint(); };
            addAndMakeVisible (h);
        }
        resized();
    }
    else
        for (auto* h : headers) h->refresh();
}

void Timeline::changeListenerCallback (juce::ChangeBroadcaster*)
{
    rebuildHeaders();
    updateScrollBars();
    repaint();
}

void Timeline::resized()
{
    for (int i = 0; i < headers.size(); ++i)
        headers[i]->setBounds (0, rulerHeight + i * state.trackHeight - state.scrollY, headerWidth, state.trackHeight);

    const int addY = rulerHeight + headers.size() * state.trackHeight - state.scrollY + 8;
    addTrackButton.setBounds (12, addY, headerWidth - 24, 30);
    addTrackButton.setVisible (addY < getHeight() - scrollSize && project.tracks.size() < 16);

    hScroll.setBounds (headerWidth, getHeight() - scrollSize, getWidth() - headerWidth - scrollSize, scrollSize);
    vScroll.setBounds (getWidth() - scrollSize, rulerHeight, scrollSize, getHeight() - rulerHeight - scrollSize);
    updateScrollBars();
}

void Timeline::updateScrollBars()
{
    const double visibleSecs = lanesArea().getWidth() / state.pixelsPerSecond;
    const double contentSecs = juce::jmax ((double) project.getLength() / project.sampleRate + visibleSecs * 0.5,
                                           state.viewStartSeconds + visibleSecs, 120.0);
    hScroll.setRangeLimits (0.0, contentSecs, juce::dontSendNotification);
    hScroll.setCurrentRange (state.viewStartSeconds, visibleSecs, juce::dontSendNotification);

    const int contentH = (int) project.tracks.size() * state.trackHeight + 60;
    const int visibleH = lanesArea().getHeight();
    vScroll.setRangeLimits (0.0, juce::jmax (contentH, visibleH), juce::dontSendNotification);
    const int maxScroll = juce::jmax (0, contentH - visibleH);
    if (state.scrollY > maxScroll) { state.scrollY = maxScroll; }
    vScroll.setCurrentRange (state.scrollY, visibleH, juce::dontSendNotification);
}

void Timeline::scrollBarMoved (juce::ScrollBar* sb, double start)
{
    if (sb == &hScroll) { state.viewStartSeconds = juce::jmax (0.0, start); followPlayhead = false; }
    else                { state.scrollY = (int) start; resized(); }
    repaint();
}

void Timeline::zoomBy (double factor, float anchorX)
{
    if (anchorX < (float) headerWidth) anchorX = (float) lanesArea().getCentreX();
    const double anchorSecs = state.viewStartSeconds + (anchorX - (float) headerWidth) / state.pixelsPerSecond;
    state.pixelsPerSecond = juce::jlimit (2.0, 4000.0, state.pixelsPerSecond * factor);
    state.viewStartSeconds = juce::jmax (0.0, anchorSecs - (anchorX - (float) headerWidth) / state.pixelsPerSecond);
    updateScrollBars();
    repaint();
}

void Timeline::zoomToFit()
{
    const double len = juce::jmax (10.0, (double) project.getLength() / project.sampleRate * 1.05);
    state.pixelsPerSecond = juce::jlimit (2.0, 4000.0, lanesArea().getWidth() / len);
    state.viewStartSeconds = 0.0;
    updateScrollBars();
    repaint();
}

void Timeline::scrollToPlayheadIfNeeded()
{
    if (! followPlayhead || drag != Drag::None) return;
    const float x = sampleToX (engine.getPosition());
    auto lanes = lanesArea();
    if (x > (float) lanes.getRight() - 30.0f || x < (float) lanes.getX())
    {
        const double visible = lanes.getWidth() / state.pixelsPerSecond;
        state.viewStartSeconds = juce::jmax (0.0, (double) engine.getPosition() / project.sampleRate - visible * 0.1);
        updateScrollBars();
        repaint();
    }
}

void Timeline::timerCallback()
{
    const auto pos = engine.getPosition();
    if (engine.isPlaying())
    {
        if (pos != lastPlayhead) followPlayhead = followPlayhead || lastPlayhead < 0;
        scrollToPlayheadIfNeeded();
    }
    else
        followPlayhead = true;

    if (engine.isRecording())
    {
        engine.getLivePeaks (livePeaks, AudioSourceData::peakBlock);
        repaint (lanesArea());
    }
    else if (! livePeaks.empty() && ! engine.isRecording())
    {
        livePeaks.clear();
        repaint();
    }

    if (pos != lastPlayhead)
    {
        const float x0 = sampleToX (lastPlayhead), x1 = sampleToX (pos);
        const int left = (int) juce::jmin (x0, x1) - 8, right = (int) juce::jmax (x0, x1) + 8;
        repaint (juce::Rectangle<int> (left, 0, right - left, getHeight()).getIntersection (getLocalBounds().withTrimmedLeft (headerWidth)));
        lastPlayhead = pos;
    }
}

//==============================================================================
void Timeline::paint (juce::Graphics& g)
{
    g.fillAll (colours::bg0);

    // header column background (below the headers)
    g.setColour (colours::bg1);
    g.fillRect (0, rulerHeight, headerWidth, getHeight() - rulerHeight);
    g.setColour (colours::outline);
    g.fillRect (headerWidth - 1, 0, 1, getHeight());

    // top-left corner
    g.setColour (colours::bg1);
    g.fillRect (0, 0, headerWidth - 1, rulerHeight);
    g.setColour (colours::textFaint);
    g.setFont (uiFont (11.0f, true));
    g.drawText ("TRACKS", 14, 0, 100, rulerHeight, juce::Justification::centredLeft);
    g.setColour (colours::outline);
    g.fillRect (0, rulerHeight - 1, getWidth(), 1);

    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (lanesArea());

        // background grid
        const double grid = gridSeconds();
        const double beat = 60.0 / project.bpm;
        const double bar = beat * project.beatsPerBar;
        auto lanes = lanesArea();
        const double t0 = state.viewStartSeconds;
        const double t1 = t0 + lanes.getWidth() / state.pixelsPerSecond;
        for (double t = std::floor (t0 / grid) * grid; t <= t1; t += grid)
        {
            const float x = sampleToX ((juce::int64) (t * project.sampleRate));
            const bool isBar = std::abs (std::remainder (t, bar)) < 1.0e-6 * bar + 1.0e-9;
            g.setColour (isBar ? colours::outline.withAlpha (0.55f) : colours::outline.withAlpha (0.22f));
            g.fillRect (x, (float) lanes.getY(), 1.0f, (float) lanes.getHeight());
        }

        // loop range shading
        if (project.loopEnd > project.loopStart)
        {
            const float lx0 = sampleToX (project.loopStart), lx1 = sampleToX (project.loopEnd);
            g.setColour (colours::accent.withAlpha (project.loopEnabled ? 0.045f : 0.02f));
            g.fillRect (lx0, (float) lanes.getY(), lx1 - lx0, (float) lanes.getHeight());
        }

        for (int i = 0; i < (int) project.tracks.size(); ++i)
            drawLane (g, i, *project.tracks[(size_t) i]);

        drawLiveTake (g);

        if (dropPosition >= 0)
        {
            const float x = sampleToX (dropPosition);
            juce::Rectangle<float> r;
            if (dropTrackIndex >= 0) r = laneBounds (dropTrackIndex).toFloat().reduced (0, 4);
            else r = juce::Rectangle<float> (0.0f, (float) (rulerHeight + (int) project.tracks.size() * state.trackHeight - state.scrollY), (float) getWidth(), (float) state.trackHeight).reduced (0, 4);
            r = r.withLeft (x).withWidth (160.0f);
            g.setColour (colours::accent.withAlpha (0.12f));
            g.fillRoundedRectangle (r, clipCorner);
            g.setColour (colours::accent);
            g.drawRoundedRectangle (r, clipCorner, 1.2f);
            g.setFont (uiFont (12.0f, true));
            g.drawText (dropTrackIndex >= 0 ? "Drop to import" : "Drop to import on new track", r.reduced (8, 0), juce::Justification::centredLeft);
        }

        if (project.tracks.empty())
        {
            g.setColour (colours::textFaint);
            g.setFont (uiFont (15.0f));
            g.drawText ("Add a track, then press R to record - or drop an audio file here",
                        lanes, juce::Justification::centred);
        }
    }

    drawRuler (g);
}

void Timeline::paintOverChildren (juce::Graphics& g)
{
    // playhead over everything (incl. ruler)
    const float x = sampleToX (engine.getPosition());
    if (x >= (float) headerWidth && x <= (float) (getWidth() - scrollSize))
    {
        const auto c = engine.isRecording() && ! engine.isCountingIn() ? colours::record : colours::accent;
        g.setColour (c.withAlpha (0.18f));
        g.fillRect (x - 2.0f, (float) rulerHeight, 5.0f, (float) (getHeight() - rulerHeight - scrollSize));
        g.setColour (c);
        g.fillRect (x - 0.5f, (float) rulerHeight - 8.0f, 1.5f, (float) (getHeight() - rulerHeight - scrollSize + 8));
        juce::Path tri;
        tri.addTriangle (x - 6.0f, (float) rulerHeight - 11.0f, x + 6.0f, (float) rulerHeight - 11.0f, x, (float) rulerHeight - 3.0f);
        g.fillPath (tri);
    }
}

void Timeline::drawRuler (juce::Graphics& g)
{
    auto r = rulerArea();
    juce::Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (r);
    g.setColour (colours::bg1);
    g.fillRect (r);

    // loop strip
    auto loopStrip = r.removeFromBottom (9);
    g.setColour (colours::bg2);
    g.fillRect (loopStrip);
    if (project.loopEnd > project.loopStart)
    {
        const float lx0 = sampleToX (project.loopStart), lx1 = sampleToX (project.loopEnd);
        auto lr = juce::Rectangle<float> (lx0, (float) loopStrip.getY() + 1.0f, lx1 - lx0, (float) loopStrip.getHeight() - 2.0f);
        g.setColour (project.loopEnabled ? colours::accent.withAlpha (0.85f) : colours::textFaint.withAlpha (0.6f));
        g.fillRoundedRectangle (lr, 2.0f);
    }

    const double beat = 60.0 / project.bpm;
    const double barLen = beat * project.beatsPerBar;
    const double t0 = state.viewStartSeconds;
    const double t1 = t0 + r.getWidth() / state.pixelsPerSecond;

    g.setFont (uiFont (11.0f, true));
    if (state.showBarsBeats)
    {
        int barStep = 1;
        while (barLen * barStep * state.pixelsPerSecond < 48.0) barStep *= 2;
        const bool drawBeats = beat * state.pixelsPerSecond >= 10.0;
        for (int b = (int) std::floor (t0 / barLen); b * barLen <= t1; ++b)
        {
            const float x = sampleToX ((juce::int64) (b * barLen * project.sampleRate));
            if (b % barStep == 0)
            {
                g.setColour (colours::textFaint);
                g.fillRect (x, (float) r.getY() + 6.0f, 1.0f, (float) r.getHeight() - 6.0f);
                g.setColour (colours::textDim);
                g.drawText (juce::String (b + 1), (int) x + 4, r.getY() + 2, 40, 16, juce::Justification::left);
            }
            if (drawBeats)
                for (int k = 1; k < project.beatsPerBar; ++k)
                {
                    const float bx = sampleToX ((juce::int64) ((b * barLen + k * beat) * project.sampleRate));
                    g.setColour (colours::outline);
                    g.fillRect (bx, (float) r.getBottom() - 6.0f, 1.0f, 6.0f);
                }
        }
    }

    // seconds along the lower part
    double step = 1.0;
    for (double s : { 0.1, 0.25, 0.5, 1.0, 2.0, 5.0, 10.0, 15.0, 30.0, 60.0, 120.0, 300.0, 600.0 })
        if (s * state.pixelsPerSecond >= 70.0) { step = s; break; }
    g.setFont (uiFont (10.0f));
    for (double t = std::floor (t0 / step) * step; t <= t1; t += step)
    {
        const float x = sampleToX ((juce::int64) (t * project.sampleRate));
        g.setColour (colours::textFaint.withAlpha (0.8f));
        g.drawText (step < 1.0 ? juce::String (t, 2) + "s" : formatTime (t, false), (int) x + 4, r.getBottom() - 13, 60, 12, juce::Justification::left);
    }
}

void Timeline::drawLane (juce::Graphics& g, int index, Track& t)
{
    auto lane = laneBounds (index);
    if (! lane.intersects (lanesArea())) return;

    const bool selected = state.selectedTrackId == t.id && ! state.showMasterFx;
    if (selected)
    {
        g.setColour (colours::text.withAlpha (0.018f));
        g.fillRect (lane);
    }
    g.setColour (colours::outline.withAlpha (0.7f));
    g.fillRect (lane.removeFromBottom (1));
    lane = laneBounds (index);

    const auto colour = colours::trackColour (t.colourIndex);
    for (auto& c : t.clips)
    {
        auto cb = clipBounds (index, c);
        if (cb.getRight() < (float) headerWidth || cb.getX() > (float) getWidth()) continue;
        drawClip (g, cb, c, colour, c.id == state.selectedClipId, c.id == hoverClipId);
    }

    // crossfade regions between overlapping clips
    for (size_t a = 0; a < t.clips.size(); ++a)
        for (size_t b = 0; b < t.clips.size(); ++b)
        {
            if (a == b) continue;
            const auto& ca = t.clips[a];
            const auto& cbb = t.clips[b];
            if (cbb.start > ca.start && cbb.start < ca.end())
            {
                const float x0 = sampleToX (cbb.start), x1 = sampleToX (juce::jmin (ca.end(), cbb.end()));
                auto r = juce::Rectangle<float> (x0, (float) lane.getY() + 4.0f + nameBarHeight, x1 - x0, (float) lane.getHeight() - 8.0f - nameBarHeight);
                g.setColour (colours::bg0.withAlpha (0.35f));
                g.fillRect (r);
                g.setColour (colours::text.withAlpha (0.5f));
                g.drawLine (r.getX(), r.getBottom(), r.getRight(), r.getY(), 1.0f);
                g.drawLine (r.getX(), r.getY(), r.getRight(), r.getBottom(), 1.0f);
            }
        }

    if (t.showAutomation)
        drawAutomation (g, lane, t);

    if (t.armed)
    {
        g.setColour (colours::record.withAlpha (0.6f));
        g.fillRect (lane.getX(), lane.getY(), 2, lane.getHeight());
    }
}

void Timeline::drawClip (juce::Graphics& g, juce::Rectangle<float> r, const Clip& c, juce::Colour col, bool selected, bool hover)
{
    g.setColour (col.withAlpha (selected ? 0.22f : 0.13f));
    g.fillRoundedRectangle (r, clipCorner);

    // name bar
    auto bar = r.withHeight (nameBarHeight);
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (bar.toNearestInt());
        g.setColour (col.withAlpha (selected ? 0.55f : 0.32f));
        g.fillRoundedRectangle (r, clipCorner);
    }
    if (r.getWidth() > 30.0f)
    {
        g.setColour (selected ? colours::bg0 : colours::text.withAlpha (0.9f));
        g.setFont (uiFont (11.0f, true));
        juce::String label = c.name;
        if (std::abs (c.gainDb) > 0.05f) label << "  " << (c.gainDb > 0 ? "+" : "") << juce::String (c.gainDb, 1) << " dB";
        g.drawText (label, bar.reduced (6.0f, 0.0f).withTrimmedLeft (juce::jmax (0.0f, (float) headerWidth - bar.getX())).toNearestInt(),
                    juce::Justification::centredLeft, true);
    }

    drawWaveform (g, r.withTrimmedTop (nameBarHeight).reduced (0.0f, 2.0f), c, selected ? col.brighter (0.25f) : col);

    // fades
    const float fiW = (float) (c.fadeIn / project.sampleRate * state.pixelsPerSecond);
    const float foW = (float) (c.fadeOut / project.sampleRate * state.pixelsPerSecond);
    auto body = r.withTrimmedTop (nameBarHeight);
    g.setColour (colours::text.withAlpha (0.75f));
    if (fiW > 1.0f)
    {
        juce::Path p;
        p.startNewSubPath (body.getX(), body.getBottom());
        p.quadraticTo (body.getX() + fiW * 0.5f, body.getY(), body.getX() + fiW, body.getY());
        juce::Path shade (p);
        shade.lineTo (body.getX(), body.getY());
        shade.closeSubPath();
        g.setColour (colours::bg0.withAlpha (0.35f));
        g.fillPath (shade);
        g.setColour (colours::text.withAlpha (0.75f));
        g.strokePath (p, juce::PathStrokeType (1.2f));
    }
    if (foW > 1.0f)
    {
        juce::Path p;
        p.startNewSubPath (body.getRight() - foW, body.getY());
        p.quadraticTo (body.getRight() - foW * 0.5f, body.getY(), body.getRight(), body.getBottom());
        juce::Path shade (p);
        shade.lineTo (body.getRight(), body.getY());
        shade.closeSubPath();
        g.setColour (colours::bg0.withAlpha (0.35f));
        g.fillPath (shade);
        g.setColour (colours::text.withAlpha (0.75f));
        g.strokePath (p, juce::PathStrokeType (1.2f));
    }

    // fade handles (only on hover / selection)
    if ((hover || selected) && r.getWidth() > 24.0f)
    {
        auto handle = [&] (float x)
        {
            auto h = juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ x, body.getY() + 1.0f });
            g.setColour (colours::bg0);
            g.fillRect (h.expanded (1.0f));
            g.setColour (colours::accent);
            g.fillRect (h);
        };
        handle (juce::jlimit (body.getX() + 4.0f, body.getRight() - 4.0f, body.getX() + fiW));
        handle (juce::jlimit (body.getX() + 4.0f, body.getRight() - 4.0f, body.getRight() - foW));
    }

    // outline
    if (selected)
    {
        g.setColour (colours::accent.withAlpha (0.25f));
        g.drawRoundedRectangle (r.expanded (1.5f), clipCorner + 1.5f, 3.0f);
        g.setColour (colours::accent);
        g.drawRoundedRectangle (r.reduced (0.5f), clipCorner, 1.3f);
    }
    else
    {
        g.setColour (col.withAlpha (hover ? 0.9f : 0.55f));
        g.drawRoundedRectangle (r.reduced (0.5f), clipCorner, 1.0f);
    }
}

void Timeline::drawWaveform (juce::Graphics& g, juce::Rectangle<float> area, const Clip& c, juce::Colour col)
{
    if (c.source == nullptr || c.source->peakMax.empty() || area.getHeight() < 4.0f) return;

    const auto& src = *c.source;
    const double sr = project.sampleRate;
    const double samplesPerPixel = sr / state.pixelsPerSecond;
    const float centreY = area.getCentreY();
    const float halfH = area.getHeight() * 0.5f;
    const float gain = juce::Decibels::decibelsToGain (c.gainDb);

    const float visX0 = juce::jmax (area.getX(), (float) headerWidth);
    const float visX1 = juce::jmin (area.getRight(), (float) (getWidth() - scrollSize));
    if (visX1 <= visX0) return;

    juce::Path top, bottom;
    const int n = (int) src.peakMax.size();
    bool started = false;
    std::vector<juce::Point<float>> lower;
    lower.reserve ((size_t) (visX1 - visX0) + 2);

    for (float x = std::floor (visX0); x <= visX1; x += 1.0f)
    {
        const double rel0 = (x - area.getX()) * samplesPerPixel;
        const double rel1 = rel0 + samplesPerPixel;
        if (rel0 >= (double) c.length) break;
        const juce::int64 s0 = c.offset + (juce::int64) juce::jmax (0.0, rel0);
        const juce::int64 s1 = c.offset + (juce::int64) juce::jmin ((double) c.length, rel1);
        int b0 = (int) (s0 / AudioSourceData::peakBlock), b1 = (int) (s1 / AudioSourceData::peakBlock);
        b0 = juce::jlimit (0, n - 1, b0);
        b1 = juce::jlimit (b0, n - 1, b1);
        float mn = 0.0f, mx = 0.0f;
        for (int b = b0; b <= b1; ++b)
        {
            mn = juce::jmin (mn, src.peakMin[(size_t) b]);
            mx = juce::jmax (mx, src.peakMax[(size_t) b]);
        }

        // fade envelope
        const juce::int64 rel = (juce::int64) juce::jmax (0.0, rel0);
        float env = gain;
        if (c.fadeIn > 0 && rel < c.fadeIn) env *= (float) rel / (float) c.fadeIn;
        if (c.fadeOut > 0 && rel > c.length - c.fadeOut) env *= (float) (c.length - rel) / (float) c.fadeOut;

        const float yTop = centreY - juce::jlimit (0.0f, 1.0f, mx * env) * halfH;
        const float yBot = centreY - juce::jlimit (-1.0f, 0.0f, mn * env) * halfH;
        if (! started) { top.startNewSubPath (x, yTop); started = true; }
        else top.lineTo (x, yTop);
        lower.push_back ({ x, juce::jmax (yBot, yTop + 0.8f) });
    }
    if (! started) return;
    for (auto it = lower.rbegin(); it != lower.rend(); ++it)
        top.lineTo (*it);
    top.closeSubPath();

    g.setColour (col.withAlpha (0.85f));
    g.fillPath (top);
    g.setColour (col.withAlpha (0.25f));
    g.fillRect (visX0, centreY - 0.5f, visX1 - visX0, 1.0f);
}

void Timeline::drawLiveTake (juce::Graphics& g)
{
    if (! engine.isRecording() || engine.isCountingIn()) return;
    const int idx = project.indexOfTrack (engine.getRecordingTrackId());
    if (idx < 0) return;

    auto lane = laneBounds (idx).toFloat().reduced (0.0f, 4.0f);
    const float x0 = sampleToX (engine.getRecordStart());
    const float x1 = sampleToX (engine.getRecordStart() + engine.getRecordedLength());
    auto r = juce::Rectangle<float> (x0, lane.getY(), juce::jmax (2.0f, x1 - x0), lane.getHeight());

    g.setColour (colours::record.withAlpha (0.12f));
    g.fillRoundedRectangle (r, clipCorner);
    g.setColour (colours::record.withAlpha (0.45f));
    g.fillRect (r.withHeight (nameBarHeight));
    g.setColour (colours::text);
    g.setFont (uiFont (11.0f, true));
    g.drawText ("Recording...", r.withHeight (nameBarHeight).reduced (6.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, false);

    auto wave = r.withTrimmedTop (nameBarHeight).reduced (0.0f, 2.0f);
    const double pxPerPeak = AudioSourceData::peakBlock / project.sampleRate * state.pixelsPerSecond;
    g.setColour (colours::record.withAlpha (0.9f));
    const float cy = wave.getCentreY(), h = wave.getHeight() * 0.5f;
    const float visX0 = (float) headerWidth;
    int i0 = juce::jmax (0, (int) ((visX0 - x0) / pxPerPeak));
    const int step = juce::jmax (1, (int) (1.0 / pxPerPeak));
    for (int i = i0; i < (int) livePeaks.size(); i += step)
    {
        float pk = 0.0f;
        for (int k = i; k < juce::jmin ((int) livePeaks.size(), i + step); ++k) pk = juce::jmax (pk, livePeaks[(size_t) k]);
        const float x = x0 + (float) (i * pxPerPeak);
        if (x > (float) getWidth()) break;
        const float a = juce::jmin (1.0f, pk) * h;
        g.fillRect (x, cy - a, juce::jmax (1.0f, (float) pxPerPeak * step - 0.2f), juce::jmax (1.0f, a * 2.0f));
    }
    g.setColour (colours::record);
    g.drawRoundedRectangle (r.reduced (0.5f), clipCorner, 1.2f);
}

//==============================================================================
AutomationLane& Timeline::activeLane (Track& t) const
{
    return t.automationTarget == 0 ? t.volumeAuto : t.panAuto;
}

float Timeline::autoValueFromY (juce::Rectangle<int> lane, float y) const
{
    auto r = lane.toFloat().reduced (0.0f, 10.0f);
    return juce::jlimit (0.0f, 1.0f, 1.0f - (y - r.getY()) / r.getHeight());
}

float Timeline::autoYFromValue (juce::Rectangle<int> lane, float v) const
{
    auto r = lane.toFloat().reduced (0.0f, 10.0f);
    return r.getY() + (1.0f - v) * r.getHeight();
}

void Timeline::drawAutomation (juce::Graphics& g, juce::Rectangle<int> lane, Track& t)
{
    g.setColour (colours::bg0.withAlpha (0.5f));
    g.fillRect (lane.withTrimmedBottom (1));

    const bool isVol = t.automationTarget == 0;
    const auto col = isVol ? colours::accent : colours::cyan;
    auto& al = activeLane (t);

    // centre / unity reference
    const float refV = isVol ? gainToAutomation (1.0f) : 0.5f;
    g.setColour (colours::textFaint.withAlpha (0.35f));
    const float refY = autoYFromValue (lane, refV);
    for (float x = (float) lane.getX(); x < (float) lane.getRight(); x += 8.0f)
        g.fillRect (x, refY, 4.0f, 1.0f);

    juce::Path p;
    if (al.points.empty())
    {
        const float v = isVol ? gainToAutomation (juce::Decibels::decibelsToGain (t.volumeDb, -96.0f)) : (t.pan + 1.0f) * 0.5f;
        const float y = autoYFromValue (lane, v);
        g.setColour (col.withAlpha (0.5f));
        g.drawLine ((float) lane.getX(), y, (float) lane.getRight(), y, 1.2f);
        g.setFont (uiFont (11.5f));
        g.setColour (colours::textDim);
        g.drawText ("Click to add " + juce::String (isVol ? "volume" : "pan") + " points  -  double-click / right-click a point to delete",
                    lane.withTrimmedLeft (110).withTrimmedTop (4).withHeight (16), juce::Justification::left, true);
    }
    else
    {
        const float yFirst = autoYFromValue (lane, al.points.front().value);
        p.startNewSubPath ((float) lane.getX() - 2.0f, yFirst);
        for (auto& pt : al.points)
            p.lineTo (sampleToX (pt.time), autoYFromValue (lane, pt.value));
        p.lineTo ((float) lane.getRight() + 2.0f, autoYFromValue (lane, al.points.back().value));

        g.setColour (col.withAlpha (0.25f));
        g.strokePath (p, juce::PathStrokeType (4.0f));
        g.setColour (col);
        g.strokePath (p, juce::PathStrokeType (1.6f));

        for (int i = 0; i < (int) al.points.size(); ++i)
        {
            auto& pt = al.points[(size_t) i];
            const juce::Point<float> c (sampleToX (pt.time), autoYFromValue (lane, pt.value));
            if (c.x < (float) headerWidth - 6.0f || c.x > (float) getWidth()) continue;
            const bool active = drag == Drag::Automation && dragPointIndex == i && dragTrackId == t.id;
            g.setColour (colours::bg0);
            g.fillEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre (c));
            g.setColour (col);
            g.drawEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (c), 1.6f);
            if (active)
            {
                g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (c));
                juce::String txt = isVol ? (automationToGain (pt.value) <= 0.00002f ? juce::String ("-inf dB")
                                                                                    : juce::String (juce::Decibels::gainToDecibels (automationToGain (pt.value)), 1) + " dB")
                                         : (std::abs (pt.value - 0.5f) < 0.005f ? juce::String ("C") : (pt.value < 0.5f ? "L" : "R") + juce::String (juce::roundToInt (std::abs (pt.value * 2.0f - 1.0f) * 100.0f)));
                g.setFont (uiFont (11.0f, true));
                g.setColour (colours::text);
                g.drawText (txt, (int) c.x + 8, (int) c.y - 18, 80, 14, juce::Justification::left);
            }
        }
    }

    // target chip
    auto chip = juce::Rectangle<float> ((float) juce::jmax (lane.getX(), headerWidth) + 6.0f, (float) lane.getY() + 4.0f, 96.0f, 17.0f);
    g.setColour (colours::bg2);
    g.fillRoundedRectangle (chip, 8.5f);
    g.setColour (col);
    g.drawRoundedRectangle (chip.reduced (0.5f), 8.5f, 1.0f);
    g.setFont (uiFont (10.5f, true));
    g.drawText (isVol ? "VOLUME  |  pan" : "volume  |  PAN", chip.toNearestInt(), juce::Justification::centred);
}

//==============================================================================
Timeline::Zone Timeline::zoneAt (juce::Point<float> pos, int& clipIdOut, int& trackIndexOut) const
{
    clipIdOut = -1;
    trackIndexOut = trackIndexAtY ((int) pos.y);
    if (trackIndexOut < 0 || pos.x < (float) headerWidth) return Zone::None;
    auto& t = *project.tracks[(size_t) trackIndexOut];

    // later clips are drawn on top -> search backwards
    for (int i = (int) t.clips.size() - 1; i >= 0; --i)
    {
        const auto& c = t.clips[(size_t) i];
        auto r = clipBounds (trackIndexOut, c);
        if (! r.expanded (3.0f, 0.0f).contains (pos)) continue;
        clipIdOut = c.id;

        const float bodyTop = r.getY() + nameBarHeight;
        const float fiX = r.getX() + (float) (c.fadeIn / project.sampleRate * state.pixelsPerSecond);
        const float foX = r.getRight() - (float) (c.fadeOut / project.sampleRate * state.pixelsPerSecond);
        if (r.getWidth() > 24.0f && std::abs (pos.y - bodyTop) < 7.0f)
        {
            if (std::abs (pos.x - juce::jlimit (r.getX() + 4.0f, r.getRight() - 4.0f, fiX)) < 7.0f) return Zone::FadeIn;
            if (std::abs (pos.x - juce::jlimit (r.getX() + 4.0f, r.getRight() - 4.0f, foX)) < 7.0f) return Zone::FadeOut;
        }
        if (pos.x < r.getX() + edgeGrab) return Zone::TrimLeft;
        if (pos.x > r.getRight() - edgeGrab) return Zone::TrimRight;
        return Zone::Body;
    }
    return Zone::None;
}

void Timeline::mouseMove (const juce::MouseEvent& e)
{
    int clipId = -1, ti = -1;
    auto zone = zoneAt (e.position, clipId, ti);
    const bool autoShown = ti >= 0 && project.tracks[(size_t) ti]->showAutomation;
    if (autoShown) { zone = Zone::None; clipId = -1; }

    if (clipId != hoverClipId || zone != hoverZone)
    {
        hoverClipId = clipId;
        hoverZone = zone;
        repaint (lanesArea());
    }

    if (rulerArea().contains (e.getPosition()))
        setMouseCursor (juce::MouseCursor::IBeamCursor);
    else if (autoShown && e.position.x >= (float) headerWidth)
        setMouseCursor (juce::MouseCursor::CrosshairCursor);
    else switch (zone)
    {
        case Zone::TrimLeft: case Zone::TrimRight: setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); break;
        case Zone::FadeIn: case Zone::FadeOut:     setMouseCursor (juce::MouseCursor::PointingHandCursor); break;
        case Zone::Body:                           setMouseCursor (e.mods.isAltDown() ? juce::MouseCursor::IBeamCursor : juce::MouseCursor::DraggingHandCursor); break;
        default:                                   setMouseCursor (juce::MouseCursor::NormalCursor); break;
    }

    if (rulerArea().contains (e.getPosition()))
        setTooltip (e.y >= rulerHeight - 9 ? "Drag here to set the loop range" : "Click to move the playhead");
    else if (zone == Zone::FadeIn || zone == Zone::FadeOut)
        setTooltip ("Drag to adjust the fade");
    else if (zone == Zone::Body)
        setTooltip ("Drag to move  |  Alt+click to split  |  Right-click for clean-up & more");
    else
        setTooltip ({});
}

void Timeline::mouseDown (const juce::MouseEvent& e)
{
    dragChanged = false;
    dragStartPos = e.getPosition();
    drag = Drag::None;

    if (e.mods.isMiddleButtonDown())
    {
        drag = Drag::Pan;
        dragStartView = state.viewStartSeconds;
        return;
    }

    if (rulerArea().contains (e.getPosition()))
    {
        if (e.y >= rulerHeight - 9 || e.mods.isShiftDown())
        {
            drag = Drag::Loop;
            dragAnchor = snap (juce::jmax ((juce::int64) 0, xToSample (e.position.x)), e.mods);
        }
        else if (! engine.isRecording())
        {
            drag = Drag::Seek;
            engine.setPosition (juce::jmax ((juce::int64) 0, xToSample (e.position.x)));
        }
        return;
    }

    if (e.position.x < (float) headerWidth) return;

    int clipId = -1, ti = -1;
    auto zone = zoneAt (e.position, clipId, ti);
    if (ti < 0)
    {
        state.clearClipSelection();
        if (! engine.isRecording()) engine.setPosition (juce::jmax ((juce::int64) 0, snap (xToSample (e.position.x), e.mods)));
        return;
    }

    auto& track = *project.tracks[(size_t) ti];

    // ---- automation editing
    if (track.showAutomation)
    {
        auto lane = laneBounds (ti);
        auto chip = juce::Rectangle<float> ((float) juce::jmax (lane.getX(), headerWidth) + 6.0f, (float) lane.getY() + 4.0f, 96.0f, 17.0f);
        if (chip.contains (e.position))
        {
            track.automationTarget = 1 - track.automationTarget;
            repaint();
            return;
        }

        auto& al = activeLane (track);
        dragBefore = project.snapshot();
        dragTrackId = track.id;
        dragPointIndex = -1;
        for (int i = 0; i < (int) al.points.size(); ++i)
        {
            const juce::Point<float> c (sampleToX (al.points[(size_t) i].time), autoYFromValue (lane, al.points[(size_t) i].value));
            if (c.getDistanceFrom (e.position) < 7.0f) { dragPointIndex = i; break; }
        }

        if (dragPointIndex >= 0 && e.mods.isPopupMenu())
        {
            project.edit ("Delete Automation Point", [&] { al.points.erase (al.points.begin() + dragPointIndex); });
            dragPointIndex = -1;
            return;
        }
        if (e.mods.isPopupMenu()) return;

        if (dragPointIndex < 0)
        {
            AutomationPoint pt { juce::jmax ((juce::int64) 0, snap (xToSample (e.position.x), e.mods)), autoValueFromY (lane, e.position.y) };
            {
                const juce::ScopedLock sl (project.lock);
                al.points.push_back (pt);
                al.sort();
            }
            for (int i = 0; i < (int) al.points.size(); ++i)
                if (al.points[(size_t) i].time == pt.time && al.points[(size_t) i].value == pt.value) dragPointIndex = i;
            dragChanged = true;
        }
        drag = Drag::Automation;
        repaint();
        return;
    }

    // ---- clips
    if (clipId < 0)
    {
        state.selectTrack (track.id);
        state.clearClipSelection();
        if (! engine.isRecording()) engine.setPosition (juce::jmax ((juce::int64) 0, snap (xToSample (e.position.x), e.mods)));
        return;
    }

    state.selectClip (track.id, clipId);

    if (e.mods.isPopupMenu())
    {
        showClipMenu (clipId);
        return;
    }

    if (e.mods.isAltDown() && zone == Zone::Body)
    {
        processing::splitClip (project, clipId, snap (xToSample (e.position.x), e.mods.withoutFlags (juce::ModifierKeys::altModifier)));
        return;
    }

    if (engine.isRecording()) return;

    dragBefore = project.snapshot();
    dragOrig = *project.findClip (clipId);
    dragClipId = clipId;
    dragTrackId = track.id;
    dragZone = zone;
    drag = Drag::Clip;
}

void Timeline::mouseDrag (const juce::MouseEvent& e)
{
    switch (drag)
    {
        case Drag::None: return;

        case Drag::Pan:
            state.viewStartSeconds = juce::jmax (0.0, dragStartView - e.getDistanceFromDragStartX() / state.pixelsPerSecond);
            updateScrollBars();
            repaint();
            return;

        case Drag::Seek:
            engine.setPosition (juce::jmax ((juce::int64) 0, xToSample (e.position.x)));
            repaint();
            return;

        case Drag::Loop:
        {
            const auto s = snap (juce::jmax ((juce::int64) 0, xToSample (e.position.x)), e.mods);
            project.loopStart = juce::jmin (s, dragAnchor);
            project.loopEnd = juce::jmax (s, dragAnchor);
            if (project.loopEnd - project.loopStart > (juce::int64) (project.sampleRate * 0.05))
                project.loopEnabled = true;
            repaint();
            return;
        }

        case Drag::Automation:
        {
            auto* t = project.findTrack (dragTrackId);
            if (t == nullptr || dragPointIndex < 0) return;
            const int ti = project.indexOfTrack (dragTrackId);
            auto& al = activeLane (*t);
            if (dragPointIndex >= (int) al.points.size()) return;
            const juce::ScopedLock sl (project.lock);
            auto& pt = al.points[(size_t) dragPointIndex];
            juce::int64 tm = juce::jmax ((juce::int64) 0, snap (xToSample (e.position.x), e.mods));
            if (dragPointIndex > 0) tm = juce::jmax (tm, al.points[(size_t) dragPointIndex - 1].time + 1);
            if (dragPointIndex + 1 < (int) al.points.size()) tm = juce::jmin (tm, al.points[(size_t) dragPointIndex + 1].time - 1);
            pt.time = tm;
            pt.value = autoValueFromY (laneBounds (ti), e.position.y);
            if (t->automationTarget == 1 && std::abs (pt.value - 0.5f) < 0.02f) pt.value = 0.5f;
            if (t->automationTarget == 0 && std::abs (pt.value - gainToAutomation (1.0f)) < 0.01f) pt.value = gainToAutomation (1.0f);
            dragChanged = true;
            repaint();
            return;
        }

        case Drag::Clip:
        {
            if (! dragChanged && e.getDistanceFromDragStart() < 3) return;
            Track* owner = nullptr;
            auto* c = project.findClip (dragClipId, &owner);
            if (c == nullptr) return;

            const juce::int64 delta = (juce::int64) std::llround (e.getDistanceFromDragStartX() / state.pixelsPerSecond * project.sampleRate);
            const juce::int64 srcLen = c->source != nullptr ? c->source->getLength() : dragOrig.length;
            const juce::ScopedLock sl (project.lock);

            switch (dragZone)
            {
                case Zone::Body:
                {
                    c->start = juce::jmax ((juce::int64) 0, snap (dragOrig.start + delta, e.mods));
                    // move between tracks
                    const int ti = trackIndexAtY (e.y);
                    if (ti >= 0 && project.tracks[(size_t) ti].get() != owner && ! project.tracks[(size_t) ti]->showAutomation)
                    {
                        Clip moved = *c;
                        owner->clips.erase (std::remove_if (owner->clips.begin(), owner->clips.end(),
                                                            [this] (const Clip& x) { return x.id == dragClipId; }), owner->clips.end());
                        project.tracks[(size_t) ti]->clips.push_back (moved);
                        state.selectedTrackId = project.tracks[(size_t) ti]->id;
                    }
                    break;
                }
                case Zone::TrimLeft:
                {
                    juce::int64 newStart = snap (dragOrig.start + delta, e.mods);
                    newStart = juce::jlimit (dragOrig.start - dragOrig.offset, dragOrig.end() - minClipLength, newStart);
                    newStart = juce::jmax ((juce::int64) 0, newStart);
                    const juce::int64 d = newStart - dragOrig.start;
                    c->start = newStart;
                    c->offset = dragOrig.offset + d;
                    c->length = dragOrig.length - d;
                    c->fadeIn = juce::jmin (c->fadeIn, c->length - c->fadeOut);
                    break;
                }
                case Zone::TrimRight:
                {
                    juce::int64 newEnd = snap (dragOrig.end() + delta, e.mods);
                    c->length = juce::jlimit (minClipLength, srcLen - dragOrig.offset, newEnd - dragOrig.start);
                    c->fadeOut = juce::jmin (c->fadeOut, c->length - c->fadeIn);
                    break;
                }
                case Zone::FadeIn:
                    c->fadeIn = juce::jlimit ((juce::int64) 0, c->length - c->fadeOut, dragOrig.fadeIn + delta);
                    break;
                case Zone::FadeOut:
                    c->fadeOut = juce::jlimit ((juce::int64) 0, c->length - c->fadeIn, dragOrig.fadeOut - delta);
                    break;
                default: break;
            }
            dragChanged = true;
            repaint();
            return;
        }
    }
}

void Timeline::mouseUp (const juce::MouseEvent&)
{
    if (drag == Drag::Clip && dragChanged)
    {
        juce::String name = "Move Clip";
        if (dragZone == Zone::TrimLeft || dragZone == Zone::TrimRight) name = "Trim Clip";
        if (dragZone == Zone::FadeIn || dragZone == Zone::FadeOut) name = "Fade";
        project.commit (dragBefore, name);
        project.changed();
    }
    else if (drag == Drag::Automation && dragChanged)
    {
        project.commit (dragBefore, "Edit Automation");
        project.changed();
    }
    else if (drag == Drag::Loop)
    {
        if (project.loopEnd - project.loopStart <= (juce::int64) (project.sampleRate * 0.05))
        {
            project.loopEnabled = false;
            project.loopStart = project.loopEnd = 0;
        }
        project.changed();
    }
    drag = Drag::None;
    dragPointIndex = -1;
    dragChanged = false;
    repaint();
}

void Timeline::mouseDoubleClick (const juce::MouseEvent& e)
{
    int clipId = -1, ti = -1;
    zoneAt (e.position, clipId, ti);
    if (ti >= 0 && project.tracks[(size_t) ti]->showAutomation)
    {
        auto& t = *project.tracks[(size_t) ti];
        auto& al = activeLane (t);
        auto lane = laneBounds (ti);
        for (int i = 0; i < (int) al.points.size(); ++i)
        {
            const juce::Point<float> c (sampleToX (al.points[(size_t) i].time), autoYFromValue (lane, al.points[(size_t) i].value));
            if (c.getDistanceFrom (e.position) < 8.0f)
            {
                project.edit ("Delete Automation Point", [&al, i] { al.points.erase (al.points.begin() + i); });
                return;
            }
        }
        return;
    }
    if (ti < 0 && e.position.x >= (float) headerWidth && e.y > rulerHeight && onAddTrack)
        onAddTrack();
}

void Timeline::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        zoomBy (w.deltaY > 0 ? 1.18 : 1.0 / 1.18, e.position.x);
        return;
    }
    const bool horizontal = e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY);
    if (horizontal)
    {
        const float d = std::abs (w.deltaX) > 0.0f ? w.deltaX : w.deltaY;
        state.viewStartSeconds = juce::jmax (0.0, state.viewStartSeconds - d * 300.0 / state.pixelsPerSecond);
        followPlayhead = false;
    }
    else if (e.position.x < (float) headerWidth || vScroll.getMaximumRangeLimit() > lanesArea().getHeight() + 1)
    {
        state.scrollY = juce::jlimit (0, juce::jmax (0, (int) vScroll.getMaximumRangeLimit() - lanesArea().getHeight()),
                                      state.scrollY - (int) (w.deltaY * 220.0f));
        resized();
    }
    else
    {
        state.viewStartSeconds = juce::jmax (0.0, state.viewStartSeconds - w.deltaY * 300.0 / state.pixelsPerSecond);
        followPlayhead = false;
    }
    updateScrollBars();
    repaint();
}

void Timeline::mouseMagnify (const juce::MouseEvent& e, float scale)
{
    zoomBy (scale, e.position.x);
}

//==============================================================================
void Timeline::showClipMenu (int clipId)
{
    auto* c = project.findClip (clipId);
    if (c == nullptr) return;

    juce::PopupMenu m;
    m.addSectionHeader ("CLEAN-UP");
    m.addItem (menuAiDenoise, "AI Voice Clean-Up (one click)");
    m.addItem (menuSpectral, "Spectral Noise Reduction...");
    m.addItem (menuLearnNoise, "Learn Noise Profile From This Clip");
    m.addSectionHeader ("EDIT");
    m.addItem (menuSplit, "Split at Playhead", engine.getPosition() > c->start && engine.getPosition() < c->end());
    m.addItem (menuDuplicate, "Duplicate");
    m.addItem (menuNormalize, "Normalize (-1 dB peak)");
    m.addItem (menuGain, "Clip Gain...");
    m.addItem (menuReverse, "Reverse");
    m.addItem (menuResetFades, "Remove Fades", c->fadeIn > 0 || c->fadeOut > 0);
    m.addItem (menuRename, "Rename...");
    m.addSeparator();
    m.addItem (menuDelete, "Delete");

    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(),
                     [safe = juce::Component::SafePointer<Timeline> (this), clipId] (int r)
                     {
                         if (safe != nullptr && r != 0 && safe->onClipMenu)
                             safe->onClipMenu (clipId, r);
                     });
}

//==============================================================================
bool Timeline::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3;m4a;wma;ethereal"))
            return true;
    return false;
}

void Timeline::fileDragEnter (const juce::StringArray& f, int x, int y) { fileDragMove (f, x, y); }

void Timeline::fileDragMove (const juce::StringArray&, int x, int y)
{
    dropPosition = juce::jmax ((juce::int64) 0, x < headerWidth ? 0 : snap (xToSample ((float) x), {}));
    dropTrackIndex = trackIndexAtY (y);
    repaint();
}

void Timeline::fileDragExit (const juce::StringArray&)
{
    dropPosition = -1;
    repaint();
}

void Timeline::filesDropped (const juce::StringArray& files, int x, int y)
{
    const auto pos = juce::jmax ((juce::int64) 0, x < headerWidth ? 0 : snap (xToSample ((float) x), {}));
    const int ti = trackIndexAtY (y);
    dropPosition = -1;
    repaint();
    if (onFilesDropped)
        onFilesDropped (files, ti >= 0 ? project.tracks[(size_t) ti]->id : -1, pos);
}

} // namespace ethereal

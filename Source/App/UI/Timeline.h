#pragma once

#include "EditorState.h"
#include "TrackHeader.h"
#include "App/AudioEngine.h"

namespace ethereal
{

/** Ruler + track headers + clip lanes with waveform editing and automation. */
class Timeline : public juce::Component,
                 public juce::SettableTooltipClient,
                 public juce::FileDragAndDropTarget,
                 private juce::ChangeListener,
                 private juce::Timer,
                 private juce::ScrollBar::Listener
{
public:
    Timeline (Project&, AudioEngine&, EditorState&);
    ~Timeline() override;

    static constexpr int headerWidth = 236;
    static constexpr int rulerHeight = 34;
    static constexpr int scrollSize = 10;

    void rebuildHeaders();
    void zoomBy (double factor, float anchorX = -1.0f);
    void zoomToFit();
    void scrollToPlayheadIfNeeded();

    // callbacks into the main component
    std::function<void (int trackId)> onTrackFx, onArm, onDeleteTrack;
    std::function<void()> onAddTrack;
    std::function<void (int clipId, int menuResult)> onClipMenu;
    std::function<void (const juce::StringArray& files, int trackId, juce::int64 position)> onFilesDropped;

    // Component
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMagnify (const juce::MouseEvent&, float scale) override;

    // FileDragAndDropTarget
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragMove (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int x, int y) override;

    enum ClipMenuIds
    {
        menuSplit = 1, menuDelete, menuDuplicate, menuNormalize, menuAiDenoise, menuSpectral,
        menuReverse, menuGain, menuRename, menuResetFades, menuLearnNoise
    };

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void scrollBarMoved (juce::ScrollBar*, double) override;
    void updateScrollBars();

    // geometry
    juce::Rectangle<int> lanesArea() const;
    juce::Rectangle<int> rulerArea() const;
    float sampleToX (juce::int64 s) const;
    juce::int64 xToSample (float x) const;
    int trackIndexAtY (int y) const;
    juce::Rectangle<int> laneBounds (int index) const;
    juce::Rectangle<float> clipBounds (int trackIndex, const Clip&) const;
    double gridSeconds() const;
    juce::int64 snap (juce::int64 s, const juce::ModifierKeys&) const;

    void drawRuler (juce::Graphics&);
    void drawLane (juce::Graphics&, int index, Track&);
    void drawClip (juce::Graphics&, juce::Rectangle<float>, const Clip&, juce::Colour, bool selected, bool hover);
    void drawWaveform (juce::Graphics&, juce::Rectangle<float>, const Clip&, juce::Colour);
    void drawAutomation (juce::Graphics&, juce::Rectangle<int> lane, Track&);
    void drawLiveTake (juce::Graphics&);

    enum class Zone { None, Body, TrimLeft, TrimRight, FadeIn, FadeOut, Gain };
    Zone zoneAt (juce::Point<float>, int& clipIdOut, int& trackIndexOut) const;
    void showClipMenu (int clipId);

    // automation helpers
    float autoValueFromY (juce::Rectangle<int> lane, float y) const;
    float autoYFromValue (juce::Rectangle<int> lane, float v) const;
    AutomationLane& activeLane (Track&) const;

    Project& project;
    AudioEngine& engine;
    EditorState& state;

    juce::OwnedArray<TrackHeader> headers;
    juce::TextButton addTrackButton { "+  Add Track" };
    juce::ScrollBar hScroll { false }, vScroll { true };

    // drag state
    enum class Drag { None, Seek, Loop, Clip, Automation, Pan };
    Drag drag = Drag::None;
    Zone dragZone = Zone::None;
    ProjectSnapshot dragBefore;
    bool dragChanged = false;
    int dragClipId = -1, dragTrackId = -1, dragPointIndex = -1;
    Clip dragOrig;
    juce::int64 dragAnchor = 0;
    juce::Point<int> dragStartPos;
    double dragStartView = 0.0;

    int hoverClipId = -1;
    Zone hoverZone = Zone::None;
    juce::int64 dropPosition = -1;
    int dropTrackIndex = -1;

    std::vector<float> livePeaks;
    juce::int64 lastPlayhead = -1;
    bool followPlayhead = true;
};

} // namespace ethereal

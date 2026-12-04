#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Common/EtherealLookAndFeel.h"

namespace ethereal
{

/** UI-only state shared by the views (selection, zoom, scroll). */
struct EditorState : public juce::ChangeBroadcaster
{
    int selectedTrackId = -1;
    int selectedClipId = -1;
    bool showMasterFx = false;
    bool snapToGrid = true;
    bool showBarsBeats = true;

    double pixelsPerSecond = 60.0;
    double viewStartSeconds = 0.0;
    int scrollY = 0;
    int trackHeight = 108;

    void selectTrack (int id)          { selectedTrackId = id; showMasterFx = false; sendChangeMessage(); }
    void selectClip (int trackId, int clipId) { selectedTrackId = trackId; selectedClipId = clipId; showMasterFx = false; sendChangeMessage(); }
    void clearClipSelection()          { selectedClipId = -1; sendChangeMessage(); }
};

//==============================================================================
enum class Icon
{
    Play, Pause, Stop, Record, Home, Loop, Metronome, Monitor, Mic, Snap,
    Scissors, Trash, Undo, Redo, Sparkle, Wave, Plus, Import, Export, Save, Open,
    Settings, ZoomIn, ZoomOut, ZoomFit, Power, Close, Automation, Normalize, Spectral, Fx, Folder, Plugin
};

juce::Path makeIcon (Icon);

/** Flat icon button (optionally with text) styled by the Ethereal look-and-feel. */
class IconButton : public juce::Button
{
public:
    IconButton (const juce::String& name, Icon icon, const juce::String& text = {});
    void setIcon (Icon i)               { icon = i; repaint(); }
    void setOnColour (juce::Colour c)   { onColour = c; getProperties().set ("onColour", (juce::int64) c.getARGB()); repaint(); }
    void setIconColour (juce::Colour c) { iconColour = c; hasIconColour = true; repaint(); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
    int getIdealWidth (int height) const;
private:
    Icon icon;
    juce::String text;
    juce::Colour onColour { colours::accent }, iconColour;
    bool hasIconColour = false;
};

/** Formats a sample position as mm:ss.mmm */
juce::String formatTime (double seconds, bool withMillis = true);

} // namespace ethereal

#pragma once

#include "EditorState.h"
#include "TransportBar.h"
#include "Timeline.h"
#include "FxRack.h"
#include "MasterPanel.h"
#include "App/AudioEngine.h"
#include "App/PluginHost.h"
#include "DSP/NoiseReduction.h"

namespace ethereal
{

class MainComponent : public juce::Component,
                      public juce::ApplicationCommandTarget,
                      public juce::MenuBarModel,
                      private juce::ChangeListener,
                      private juce::Timer
{
public:
    explicit MainComponent (juce::ApplicationCommandManager&);
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Asks to save if needed; calls back with true when it is OK to quit. */
    void requestQuit (std::function<void (bool)> done);
    void openFileFromCommandLine (const juce::String& commandLine);
    /** Call once the window is visible (after the splash): runs crash-recovery checks etc. */
    void startupFinished();
    /** Where the user settings live (shared with the startup code in Main.cpp). */
    static juce::PropertiesFile::Options getSettingsOptions();
    void shutdownCleanly();

    // ApplicationCommandTarget
    juce::ApplicationCommandTarget* getNextCommandTarget() override { return nullptr; }
    void getAllCommands (juce::Array<juce::CommandID>&) override;
    void getCommandInfo (juce::CommandID, juce::ApplicationCommandInfo&) override;
    bool perform (const InvocationInfo&) override;

    // MenuBarModel
    juce::StringArray getMenuBarNames() override;
    juce::PopupMenu getMenuForIndex (int index, const juce::String& name) override;
    void menuItemSelected (int menuItemID, int topLevelMenuIndex) override;

    enum CommandIDs
    {
        cmdNew = 0x2000, cmdOpen, cmdSave, cmdSaveAs, cmdExport, cmdImport, cmdQuit,
        cmdUndo, cmdRedo, cmdSplit, cmdDelete, cmdDuplicate, cmdNormalize, cmdAiClean, cmdSpectral, cmdLearnNoise,
        cmdSelectAllTrack,
        cmdPlay, cmdRecord, cmdStop, cmdHome, cmdLoop, cmdMetronome, cmdMonitor, cmdSnap,
        cmdAddTrack, cmdDeleteTrack, cmdMasterFx,
        cmdZoomIn, cmdZoomOut, cmdZoomFit,
        cmdAudioSettings, cmdPluginManager, cmdAbout, cmdOpenPresetsFolder,
        cmdShowSplash, cmdStartupSound
    };

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    // actions
    void newProject (bool askSave = true);
    void openProject();
    void loadProjectFile (const juce::File&, bool fromRecovery = false);
    void saveProject (std::function<void (bool)> done = {});
    void saveProjectAs (std::function<void (bool)> done = {});
    void exportMix();
    void importAudio();
    void importFiles (const juce::StringArray& files, int trackId, juce::int64 position);
    void toggleRecord();
    void armTrack (int trackId);
    void addTrack();
    void deleteTrack (int trackId);
    void handleClipMenu (int clipId, int result);
    void aiCleanUp();
    void spectralCleanUp (int clipId);
    void learnNoise (int clipId);
    void splitAtPlayhead();
    void deleteSelected();
    void showAudioSettings();
    void ensureSelection();
    void onTakeFinished (int trackId, juce::int64 start, SourcePtr source, juce::int64 latency);
    void maybeSaveThen (std::function<void()> action);
    void updateTitle();
    void addRecent (const juce::File&);
    std::vector<int> targetClipIds() const;

    // autosave / crash recovery
    juce::File autosaveFolder() const;
    void checkForRecovery();
    void autosaveNow();

    juce::ApplicationCommandManager& commandManager;
    std::unique_ptr<juce::ApplicationProperties> appProperties;
    std::unique_ptr<PluginHost> pluginHost;
    Project project;
    AudioEngine engine { project };
    EditorState state;

    std::unique_ptr<TransportBar> transport;
    std::unique_ptr<Timeline> timeline;
    std::unique_ptr<FxRack> fxRack;
    std::unique_ptr<MasterPanel> masterPanel;
    juce::TooltipWindow tooltips { this, 600 };

    // toolbar
    IconButton importButton { "Import audio (Ctrl+I)", Icon::Import, "Import" };
    IconButton undoButton { "Undo (Ctrl+Z)", Icon::Undo }, redoButton { "Redo (Ctrl+Y)", Icon::Redo };
    IconButton splitButton { "Split at playhead (S)", Icon::Scissors }, deleteButton { "Delete clip (Del)", Icon::Trash };
    IconButton normalizeButton { "Normalize clip", Icon::Normalize };
    IconButton cleanButton { "One-click AI voice clean-up: removes background noise from the selected clip or track", Icon::Sparkle, "Clean Voice" };
    IconButton spectralButton { "Spectral noise reduction (learn a noise profile, then subtract)", Icon::Spectral, "Spectral NR" };
    IconButton zoomInButton { "Zoom in (+)", Icon::ZoomIn }, zoomOutButton { "Zoom out (-)", Icon::ZoomOut }, zoomFitButton { "Zoom to fit (F)", Icon::ZoomFit };
    IconButton exportButton { "Export mix (Ctrl+E)", Icon::Export, "Export" };

    class Splitter;
    std::unique_ptr<Splitter> splitter;
    int fxPanelHeight = 300;

    noise::NoiseProfile learnedProfile;
    juce::String learnedProfileSource;
    juce::RecentlyOpenedFilesList recentFiles;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::ThreadPool autosavePool { 1 };
    std::atomic<bool> autosaveBusy { false };
    juce::uint32 lastAutosave = 0;
    juce::String lastTitle;
};

} // namespace ethereal

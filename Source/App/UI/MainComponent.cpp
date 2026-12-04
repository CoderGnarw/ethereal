#include "MainComponent.h"
#include "Dialogs.h"
#include "App/EffectChain.h"
#include "App/Processing.h"
#include "App/Exporter.h"
#include "Common/EffectPresets.h"

namespace ethereal
{

//==============================================================================
/** Horizontal drag bar between timeline and FX rack. */
class MainComponent::Splitter : public juce::Component
{
public:
    explicit Splitter (MainComponent& o) : owner (o) { setMouseCursor (juce::MouseCursor::UpDownResizeCursor); }
    void paint (juce::Graphics& g) override
    {
        g.setColour (isMouseOverOrDragging() ? colours::accent.withAlpha (0.5f) : colours::outline);
        g.fillRect (getLocalBounds().withSizeKeepingCentre (getWidth(), 1));
        g.setColour (colours::textFaint);
        g.fillRoundedRectangle (getLocalBounds().toFloat().withSizeKeepingCentre (36.0f, 3.0f), 1.5f);
    }
    void mouseDown (const juce::MouseEvent&) override { startHeight = owner.fxPanelHeight; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        owner.fxPanelHeight = juce::jlimit (0, juce::jmax (120, owner.getHeight() - 300), startHeight - e.getDistanceFromDragStartY());
        owner.resized();
    }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        owner.fxPanelHeight = owner.fxPanelHeight < 60 ? 300 : 0;
        owner.resized();
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
private:
    MainComponent& owner;
    int startHeight = 0;
};

//==============================================================================
MainComponent::MainComponent (juce::ApplicationCommandManager& cm) : commandManager (cm)
{
    appProperties = std::make_unique<juce::ApplicationProperties>();
    appProperties->setStorageParameters (getSettingsOptions());
    auto& settings = *appProperties->getUserSettings();

    pluginHost = std::make_unique<PluginHost> (settings);
    recentFiles.setMaxNumberOfItems (10);
    recentFiles.restoreFromString (settings.getValue ("recentFiles"));
    engine.metronomeLevel = (float) settings.getDoubleValue ("metronomeLevel", 0.5);
    engine.recordStereo = settings.getBoolValue ("recordStereo", false);
    engine.countInBars = settings.getIntValue ("countInBars", 0);
    fxPanelHeight = settings.getIntValue ("fxPanelHeight", 340);

    auto deviceXml = settings.getXmlValue ("audioDevice");
    engine.initialise (deviceXml.get());
    engine.onTakeFinished = [this] (int trackId, juce::int64 start, SourcePtr src, juce::int64 latency)
    {
        onTakeFinished (trackId, start, src, latency);
    };

    transport = std::make_unique<TransportBar> (project, engine, state);
    timeline = std::make_unique<Timeline> (project, engine, state);
    fxRack = std::make_unique<FxRack> (project, engine, state, *pluginHost);
    masterPanel = std::make_unique<MasterPanel> (project, engine);
    splitter = std::make_unique<Splitter> (*this);
    for (auto* c : { (juce::Component*) transport.get(), (juce::Component*) timeline.get(), (juce::Component*) fxRack.get(),
                     (juce::Component*) masterPanel.get(), (juce::Component*) splitter.get() })
        addAndMakeVisible (c);

    transport->onRecord = [this] { toggleRecord(); };
    transport->onSettings = [this] { showAudioSettings(); };
    timeline->onAddTrack = [this] { addTrack(); };
    timeline->onArm = [this] (int id) { armTrack (id); };
    timeline->onDeleteTrack = [this] (int id) { deleteTrack (id); };
    timeline->onTrackFx = [this] (int id)
    {
        state.selectTrack (id);
        if (fxPanelHeight < 120) { fxPanelHeight = 300; resized(); }
    };
    timeline->onClipMenu = [this] (int clipId, int r) { handleClipMenu (clipId, r); };
    timeline->onFilesDropped = [this] (const juce::StringArray& f, int tid, juce::int64 pos) { importFiles (f, tid, pos); };
    masterPanel->onMasterFx = [this]
    {
        state.showMasterFx = true;
        state.sendChangeMessage();
        if (fxPanelHeight < 120) { fxPanelHeight = 300; resized(); }
    };

    // toolbar
    importButton.onClick = [this] { importAudio(); };
    undoButton.onClick = [this] { project.undoManager.undo(); };
    redoButton.onClick = [this] { project.undoManager.redo(); };
    splitButton.onClick = [this] { splitAtPlayhead(); };
    deleteButton.onClick = [this] { deleteSelected(); };
    normalizeButton.onClick = [this] { for (int id : targetClipIds()) processing::normalizeClip (project, id); };
    cleanButton.onClick = [this] { aiCleanUp(); };
    spectralButton.onClick = [this]
    {
        auto ids = targetClipIds();
        if (ids.empty()) { juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Spectral NR", "Select a clip first."); return; }
        spectralCleanUp (ids.front());
    };
    zoomInButton.onClick = [this] { timeline->zoomBy (1.5); };
    zoomOutButton.onClick = [this] { timeline->zoomBy (1.0 / 1.5); };
    zoomFitButton.onClick = [this] { timeline->zoomToFit(); };
    exportButton.onClick = [this] { exportMix(); };
    exportButton.getProperties().set ("primary", true);
    cleanButton.setIconColour (colours::accent);

    for (auto* b : { &importButton, &undoButton, &redoButton, &splitButton, &deleteButton, &normalizeButton,
                     &cleanButton, &spectralButton, &zoomInButton, &zoomOutButton, &zoomFitButton, &exportButton })
    {
        b->getProperties().set ("corner", 6.0);
        addAndMakeVisible (b);
    }

    project.addChangeListener (this);
    state.addChangeListener (this);
    project.undoManager.addChangeListener (this);

    commandManager.registerAllCommandsForTarget (this);
    addKeyListener (commandManager.getKeyMappings());
    setWantsKeyboardFocus (true);

    newProject (false);
    setSize (1440, 900);
    startTimer (500);
}

juce::PropertiesFile::Options MainComponent::getSettingsOptions()
{
    juce::PropertiesFile::Options opts;
    opts.applicationName = "Ethereal";
   #if JUCE_LINUX
    opts.folderName = ".config/Ethereal";   // JUCE puts Linux settings in ~/<folderName>
   #else
    opts.folderName = "Ethereal";           // %APPDATA%\Ethereal on Windows
   #endif
    opts.filenameSuffix = ".settings";
    opts.osxLibrarySubFolder = "Application Support";
    return opts;
}

void MainComponent::startupFinished()
{
    grabKeyboardFocus();
    checkForRecovery();
}

MainComponent::~MainComponent()
{
    shutdownCleanly();
}

void MainComponent::shutdownCleanly()
{
    if (appProperties == nullptr) return;
    stopTimer();
    autosavePool.removeAllJobs (false, 15000);

    auto& settings = *appProperties->getUserSettings();
    if (auto xml = engine.deviceManager.createStateXml())
        settings.setValue ("audioDevice", xml.get());
    settings.setValue ("recentFiles", recentFiles.toString());
    settings.setValue ("metronomeLevel", (double) engine.metronomeLevel.load());
    settings.setValue ("recordStereo", engine.recordStereo.load());
    settings.setValue ("countInBars", engine.countInBars.load());
    settings.setValue ("fxPanelHeight", fxPanelHeight);
    settings.saveIfNeeded();

    project.removeChangeListener (this);
    state.removeChangeListener (this);
    project.undoManager.removeChangeListener (this);

    fxRack->closeAllPluginWindows();
    engine.stop();
    engine.shutdown();

    // clean exit -> remove crash-recovery marker
    autosaveFolder().getChildFile ("session.lock").deleteFile();
    autosaveFolder().getChildFile ("autosave.ethereal").deleteFile();

    fxRack.reset();
    timeline.reset();
    masterPanel.reset();
    transport.reset();
    project.clear();
    pluginHost.reset();
    appProperties.reset();
}

//==============================================================================
void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (colours::bg0);
    auto bar = getLocalBounds().withTrimmedTop (transport->getBottom()).withHeight (44);
    g.setColour (colours::bg0);
    g.fillRect (bar);
    g.setColour (colours::outline);
    g.fillRect (bar.removeFromBottom (1));

    // group separators
    g.setColour (colours::outline);
    for (auto* b : { &undoButton, &splitButton, &cleanButton, &zoomInButton })
        g.fillRect (b->getX() - 7, bar.getY() + 10, 1, bar.getHeight() - 20);
}

void MainComponent::resized()
{
    auto r = getLocalBounds();
    transport->setBounds (r.removeFromTop (68));

    auto bar = r.removeFromTop (44).reduced (14, 6);
    auto place = [&] (IconButton& b, int gapAfter = 4)
    {
        b.setBounds (bar.removeFromLeft (b.getIdealWidth (bar.getHeight())));
        bar.removeFromLeft (gapAfter);
    };
    place (importButton, 14);
    place (undoButton); place (redoButton, 14);
    place (splitButton); place (deleteButton); place (normalizeButton, 14);
    place (cleanButton, 6); place (spectralButton, 14);
    place (zoomInButton); place (zoomOutButton); place (zoomFitButton);
    exportButton.setBounds (bar.removeFromRight (exportButton.getIdealWidth (bar.getHeight()) + 10));

    masterPanel->setBounds (r.removeFromRight (284));
    const int fxH = juce::jlimit (0, juce::jmax (0, r.getHeight() - 220), fxPanelHeight);
    fxRack->setBounds (r.removeFromBottom (fxH));
    fxRack->setVisible (fxH > 40);
    splitter->setBounds (r.removeFromBottom (7));
    timeline->setBounds (r);
}

//==============================================================================
void MainComponent::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source == &project.undoManager || source == &project)
    {
        undoButton.setEnabled (project.undoManager.canUndo());
        redoButton.setEnabled (project.undoManager.canRedo());
        undoButton.setTooltip (project.undoManager.canUndo() ? "Undo " + project.undoManager.getUndoDescription() + " (Ctrl+Z)" : "Nothing to undo");
        redoButton.setTooltip (project.undoManager.canRedo() ? "Redo " + project.undoManager.getRedoDescription() + " (Ctrl+Y)" : "Nothing to redo");
        masterPanel->refresh();
        transport->refresh();
    }
    if (source == &state)
    {
        const bool hasClip = project.findClip (state.selectedClipId) != nullptr;
        deleteButton.setEnabled (hasClip);
        normalizeButton.setEnabled (hasClip);
    }
    ensureSelection();
    updateTitle();
    commandManager.commandStatusChanged();
}

void MainComponent::timerCallback()
{
    updateTitle();
    const auto now = juce::Time::getMillisecondCounter();
    if (project.isDirty() && ! engine.isRecording() && now - lastAutosave > 60000)
    {
        lastAutosave = now;
        autosaveNow();
    }
}

void MainComponent::ensureSelection()
{
    if (project.findTrack (state.selectedTrackId) == nullptr && ! project.tracks.empty())
    {
        state.selectedTrackId = project.tracks.front()->id;
        state.sendChangeMessage();
    }
    if (state.selectedClipId >= 0 && project.findClip (state.selectedClipId) == nullptr)
    {
        state.selectedClipId = -1;
        state.sendChangeMessage();
    }
}

void MainComponent::updateTitle()
{
    juce::String title = project.file.existsAsFile() ? project.file.getFileNameWithoutExtension() : juce::String ("Untitled");
    if (project.isDirty()) title << " *";
    title << "  -  Ethereal";
    if (title != lastTitle)
    {
        lastTitle = title;
        if (auto* w = findParentComponentOfClass<juce::DocumentWindow>())
            w->setName (title);
    }
}

std::vector<int> MainComponent::targetClipIds() const
{
    if (project.findClip (state.selectedClipId) != nullptr)
        return { state.selectedClipId };
    std::vector<int> ids;
    if (auto* t = project.findTrack (state.selectedTrackId))
        for (auto& c : t->clips) ids.push_back (c.id);
    return ids;
}

//==============================================================================
//  Commands
//==============================================================================
void MainComponent::getAllCommands (juce::Array<juce::CommandID>& c)
{
    c.addArray ({ cmdNew, cmdOpen, cmdSave, cmdSaveAs, cmdExport, cmdImport, cmdQuit,
                  cmdUndo, cmdRedo, cmdSplit, cmdDelete, cmdDuplicate, cmdNormalize, cmdAiClean, cmdSpectral, cmdLearnNoise,
                  cmdPlay, cmdRecord, cmdStop, cmdHome, cmdLoop, cmdMetronome, cmdMonitor, cmdSnap,
                  cmdAddTrack, cmdDeleteTrack, cmdMasterFx, cmdZoomIn, cmdZoomOut, cmdZoomFit,
                  cmdAudioSettings, cmdPluginManager, cmdAbout, cmdOpenPresetsFolder,
                  cmdShowSplash, cmdStartupSound });
}

void MainComponent::getCommandInfo (juce::CommandID id, juce::ApplicationCommandInfo& info)
{
    using KP = juce::KeyPress;
    const auto cmd = juce::ModifierKeys::commandModifier;
    const auto shift = juce::ModifierKeys::shiftModifier;
    const bool hasClip = project.findClip (state.selectedClipId) != nullptr;
    const bool busy = engine.isRecording();

    switch (id)
    {
        case cmdNew:      info.setInfo ("New Project", "", "File", 0); info.addDefaultKeypress ('n', cmd); break;
        case cmdOpen:     info.setInfo ("Open Project...", "", "File", 0); info.addDefaultKeypress ('o', cmd); break;
        case cmdSave:     info.setInfo ("Save", "", "File", 0); info.addDefaultKeypress ('s', cmd); break;
        case cmdSaveAs:   info.setInfo ("Save As...", "", "File", 0); info.addDefaultKeypress ('s', cmd | shift); break;
        case cmdExport:   info.setInfo ("Export Mix...", "", "File", 0); info.addDefaultKeypress ('e', cmd); break;
        case cmdImport:   info.setInfo ("Import Audio...", "", "File", 0); info.addDefaultKeypress ('i', cmd); break;
        case cmdQuit:     info.setInfo ("Exit", "", "File", 0); info.addDefaultKeypress (KP::F4Key, juce::ModifierKeys::altModifier); break;

        case cmdUndo:
            info.setInfo (project.undoManager.canUndo() ? "Undo " + project.undoManager.getUndoDescription() : juce::String ("Undo"), "", "Edit", 0);
            info.addDefaultKeypress ('z', cmd);
            info.setActive (project.undoManager.canUndo() && ! busy);
            break;
        case cmdRedo:
            info.setInfo (project.undoManager.canRedo() ? "Redo " + project.undoManager.getRedoDescription() : juce::String ("Redo"), "", "Edit", 0);
            info.addDefaultKeypress ('y', cmd);
            info.addDefaultKeypress ('z', cmd | shift);
            info.setActive (project.undoManager.canRedo() && ! busy);
            break;
        case cmdSplit:     info.setInfo ("Split at Playhead", "", "Edit", 0); info.addDefaultKeypress ('s', 0); info.setActive (! busy); break;
        case cmdDelete:    info.setInfo ("Delete Clip", "", "Edit", 0); info.addDefaultKeypress (KP::deleteKey, 0); info.addDefaultKeypress (KP::backspaceKey, 0); info.setActive (hasClip && ! busy); break;
        case cmdDuplicate: info.setInfo ("Duplicate Clip", "", "Edit", 0); info.addDefaultKeypress ('d', cmd); info.setActive (hasClip && ! busy); break;
        case cmdNormalize: info.setInfo ("Normalize", "", "Edit", 0); info.setActive (! busy); break;
        case cmdAiClean:   info.setInfo ("AI Voice Clean-Up", "", "Clean-Up", 0); info.addDefaultKeypress ('k', cmd); info.setActive (! busy); break;
        case cmdSpectral:  info.setInfo ("Spectral Noise Reduction...", "", "Clean-Up", 0); info.setActive (hasClip && ! busy); break;
        case cmdLearnNoise:info.setInfo ("Learn Noise Profile From Clip", "", "Clean-Up", 0); info.setActive (hasClip); break;

        case cmdPlay:      info.setInfo ("Play / Pause", "", "Transport", 0); info.addDefaultKeypress (KP::spaceKey, 0); break;
        case cmdRecord:    info.setInfo (engine.isRecording() ? "Stop Recording" : "Record", "", "Transport", 0); info.addDefaultKeypress ('r', 0); break;
        case cmdStop:      info.setInfo ("Stop", "", "Transport", 0); info.addDefaultKeypress (KP::escapeKey, 0); break;
        case cmdHome:      info.setInfo ("Go to Start", "", "Transport", 0); info.addDefaultKeypress (KP::homeKey, 0); info.addDefaultKeypress (KP::returnKey, 0); break;
        case cmdLoop:      info.setInfo ("Loop", "", "Transport", 0); info.addDefaultKeypress ('l', 0); info.setTicked (project.loopEnabled); break;
        case cmdMetronome: info.setInfo ("Metronome", "", "Transport", 0); info.addDefaultKeypress ('m', 0); info.setTicked (engine.metronomeEnabled.load()); break;
        case cmdMonitor:   info.setInfo ("Input Monitoring (with effects)", "", "Transport", 0); info.addDefaultKeypress ('i', 0); info.setTicked (engine.inputMonitoring.load()); break;
        case cmdSnap:      info.setInfo ("Snap to Grid", "", "Transport", 0); info.addDefaultKeypress ('g', 0); info.setTicked (state.snapToGrid); break;

        case cmdAddTrack:    info.setInfo ("Add Track", "", "Track", 0); info.addDefaultKeypress ('t', cmd); info.setActive (project.tracks.size() < 16 && ! busy); break;
        case cmdDeleteTrack: info.setInfo ("Delete Track", "", "Track", 0); info.setActive (project.findTrack (state.selectedTrackId) != nullptr && ! busy); break;
        case cmdMasterFx:    info.setInfo ("Master Effects", "", "Track", 0); info.setTicked (state.showMasterFx); break;

        case cmdZoomIn:   info.setInfo ("Zoom In", "", "View", 0); info.addDefaultKeypress ('+', 0); info.addDefaultKeypress ('=', 0); break;
        case cmdZoomOut:  info.setInfo ("Zoom Out", "", "View", 0); info.addDefaultKeypress ('-', 0); break;
        case cmdZoomFit:  info.setInfo ("Zoom to Fit", "", "View", 0); info.addDefaultKeypress ('f', 0); break;

        case cmdAudioSettings:    info.setInfo ("Audio Settings...", "", "Settings", 0); info.addDefaultKeypress (',', cmd); break;
        case cmdPluginManager:    info.setInfo ("Manage VST3 Plug-ins...", "", "Settings", 0); break;
        case cmdOpenPresetsFolder:info.setInfo ("Open Presets Folder", "", "Settings", 0); break;
        case cmdShowSplash:       info.setInfo ("Show Splash Screen on Startup", "", "Settings", 0);
                                  info.setTicked (appProperties->getUserSettings()->getBoolValue ("showSplash", true)); break;
        case cmdStartupSound:     info.setInfo ("Play Startup Sound", "", "Settings", 0);
                                  info.setTicked (appProperties->getUserSettings()->getBoolValue ("startupSound", true));
                                  info.setActive (appProperties->getUserSettings()->getBoolValue ("showSplash", true)); break;
        case cmdAbout:            info.setInfo ("About Ethereal", "", "Help", 0); break;
        default: break;
    }
}

bool MainComponent::perform (const InvocationInfo& info)
{
    switch (info.commandID)
    {
        case cmdNew:       newProject(); break;
        case cmdOpen:      openProject(); break;
        case cmdSave:      saveProject(); break;
        case cmdSaveAs:    saveProjectAs(); break;
        case cmdExport:    exportMix(); break;
        case cmdImport:    importAudio(); break;
        case cmdQuit:      juce::JUCEApplication::getInstance()->systemRequestedQuit(); break;
        case cmdUndo:      if (! engine.isRecording()) project.undoManager.undo(); break;
        case cmdRedo:      if (! engine.isRecording()) project.undoManager.redo(); break;
        case cmdSplit:     splitAtPlayhead(); break;
        case cmdDelete:    deleteSelected(); break;
        case cmdDuplicate: if (project.findClip (state.selectedClipId)) processing::duplicateClip (project, state.selectedClipId); break;
        case cmdNormalize: for (int id : targetClipIds()) processing::normalizeClip (project, id); break;
        case cmdAiClean:   aiCleanUp(); break;
        case cmdSpectral:  spectralCleanUp (state.selectedClipId); break;
        case cmdLearnNoise:learnNoise (state.selectedClipId); break;
        case cmdPlay:      if (! engine.isRecording()) engine.togglePlay(); else toggleRecord(); break;
        case cmdRecord:    toggleRecord(); break;
        case cmdStop:      engine.stop(); break;
        case cmdHome:      engine.setPosition (0); break;
        case cmdLoop:
            project.loopEnabled = ! project.loopEnabled && project.loopEnd > project.loopStart;
            if (project.loopEnd <= project.loopStart)
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Loop", "Drag in the lower strip of the ruler to set a loop range.");
            project.sendChangeMessage();
            break;
        case cmdMetronome: engine.metronomeEnabled = ! engine.metronomeEnabled.load(); break;
        case cmdMonitor:   engine.inputMonitoring = ! engine.inputMonitoring.load(); break;
        case cmdSnap:      state.snapToGrid = ! state.snapToGrid; state.sendChangeMessage(); break;
        case cmdAddTrack:  addTrack(); break;
        case cmdDeleteTrack: deleteTrack (state.selectedTrackId); break;
        case cmdMasterFx:  state.showMasterFx = ! state.showMasterFx; state.sendChangeMessage(); break;
        case cmdZoomIn:    timeline->zoomBy (1.5); break;
        case cmdZoomOut:   timeline->zoomBy (1.0 / 1.5); break;
        case cmdZoomFit:   timeline->zoomToFit(); break;
        case cmdAudioSettings: showAudioSettings(); break;
        case cmdPluginManager: pluginHost->showPluginManager(); break;
        case cmdOpenPresetsFolder: EffectPresets::getRootFolder().createDirectory(); EffectPresets::getRootFolder().startAsProcess(); break;
        case cmdShowSplash:
        case cmdStartupSound:
        {
            auto* settings = appProperties->getUserSettings();
            const char* key = info.commandID == cmdShowSplash ? "showSplash" : "startupSound";
            settings->setValue (key, ! settings->getBoolValue (key, true));
            settings->saveIfNeeded();
            break;
        }
        case cmdAbout:     dialogs::show ("About Ethereal", std::make_unique<AboutPanel>(), this); break;
        default: return false;
    }
    transport->refresh();
    commandManager.commandStatusChanged();
    return true;
}

//==============================================================================
juce::StringArray MainComponent::getMenuBarNames()
{
    return { "File", "Edit", "Clean-Up", "Track", "Transport", "View", "Settings", "Help" };
}

juce::PopupMenu MainComponent::getMenuForIndex (int index, const juce::String&)
{
    juce::PopupMenu m;
    auto* cm = &commandManager;
    switch (index)
    {
        case 0:
        {
            m.addCommandItem (cm, cmdNew);
            m.addCommandItem (cm, cmdOpen);
            juce::PopupMenu recent;
            recentFiles.createPopupMenuItems (recent, 5000, true, true);
            m.addSubMenu ("Open Recent", recent, recent.getNumItems() > 0);
            m.addSeparator();
            m.addCommandItem (cm, cmdSave);
            m.addCommandItem (cm, cmdSaveAs);
            m.addSeparator();
            m.addCommandItem (cm, cmdImport);
            m.addCommandItem (cm, cmdExport);
            m.addSeparator();
            m.addCommandItem (cm, cmdQuit);
            break;
        }
        case 1:
            m.addCommandItem (cm, cmdUndo);
            m.addCommandItem (cm, cmdRedo);
            m.addSeparator();
            m.addCommandItem (cm, cmdSplit);
            m.addCommandItem (cm, cmdDuplicate);
            m.addCommandItem (cm, cmdDelete);
            m.addCommandItem (cm, cmdNormalize);
            break;
        case 2:
            m.addCommandItem (cm, cmdAiClean);
            m.addSeparator();
            m.addCommandItem (cm, cmdLearnNoise);
            m.addCommandItem (cm, cmdSpectral);
            break;
        case 3:
            m.addCommandItem (cm, cmdAddTrack);
            m.addCommandItem (cm, cmdDeleteTrack);
            m.addSeparator();
            m.addCommandItem (cm, cmdMasterFx);
            break;
        case 4:
            m.addCommandItem (cm, cmdPlay);
            m.addCommandItem (cm, cmdRecord);
            m.addCommandItem (cm, cmdStop);
            m.addCommandItem (cm, cmdHome);
            m.addSeparator();
            m.addCommandItem (cm, cmdLoop);
            m.addCommandItem (cm, cmdMetronome);
            m.addCommandItem (cm, cmdMonitor);
            m.addCommandItem (cm, cmdSnap);
            break;
        case 5:
            m.addCommandItem (cm, cmdZoomIn);
            m.addCommandItem (cm, cmdZoomOut);
            m.addCommandItem (cm, cmdZoomFit);
            break;
        case 6:
            m.addCommandItem (cm, cmdAudioSettings);
            m.addCommandItem (cm, cmdPluginManager);
            m.addCommandItem (cm, cmdOpenPresetsFolder);
            m.addSeparator();
            m.addCommandItem (cm, cmdShowSplash);
            m.addCommandItem (cm, cmdStartupSound);
            break;
        case 7:
            m.addItem (7001, "Keyboard Shortcuts");
            m.addCommandItem (cm, cmdAbout);
            break;
        default: break;
    }
    return m;
}

void MainComponent::menuItemSelected (int id, int)
{
    if (id >= 5000 && id < 5100)
    {
        const auto f = recentFiles.getFile (id - 5000);
        maybeSaveThen ([this, f] { loadProjectFile (f); });
    }
    else if (id == 7001)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::NoIcon, "Keyboard Shortcuts",
            "Space        Play / Pause\n"
            "R            Record / stop recording\n"
            "Esc          Stop\n"
            "Home         Go to start\n"
            "S            Split at playhead\n"
            "Del          Delete clip\n"
            "Ctrl+D       Duplicate clip\n"
            "Ctrl+K       AI voice clean-up\n"
            "L / M / I    Loop / Metronome / Input monitoring\n"
            "G            Snap to grid\n"
            "+ / - / F    Zoom in / out / fit\n"
            "Ctrl+Z / Y   Undo / Redo\n"
            "Ctrl+T       Add track\n"
            "Ctrl+E       Export\n\n"
            "Mouse: Alt+click a clip to split, drag clip edges to trim,\n"
            "drag the small squares to fade, Ctrl+wheel to zoom,\n"
            "drag in the lower ruler strip to set a loop.");
    }
}

//==============================================================================
//  Project actions
//==============================================================================
void MainComponent::maybeSaveThen (std::function<void()> action)
{
    if (! project.isDirty() || project.getLength() == 0)
    {
        action();
        return;
    }
    juce::AlertWindow::showYesNoCancelBox (juce::MessageBoxIconType::QuestionIcon, "Unsaved changes",
        "Do you want to save the changes to this project?", "Save", "Don't Save", "Cancel", this,
        juce::ModalCallbackFunction::create ([this, action] (int r)
        {
            if (r == 1) saveProject ([action] (bool ok) { if (ok) action(); });
            else if (r == 2) action();
        }));
}

void MainComponent::newProject (bool askSave)
{
    auto doNew = [this]
    {
        engine.stop();
        fxRack->closeAllPluginWindows();
        project.clear();
        project.prepareAllChains (engine.getSampleRate(), engine.getBlockSize());
        if (engine.getSampleRate() > 0) project.sampleRate = engine.getSampleRate();
        auto* t = project.addTrack ("Voice");
        t->armed = true;
        project.undoManager.clearUndoHistory();
        project.setDirty (false);
        state.selectedTrackId = t->id;
        state.selectedClipId = -1;
        state.showMasterFx = false;
        state.pixelsPerSecond = 40.0;
        state.viewStartSeconds = 0.0;
        engine.setPosition (0);
        project.sendChangeMessage();
        state.sendChangeMessage();
        fxRack->refresh (true);
    };
    if (askSave) maybeSaveThen (doNew);
    else doNew();
}

void MainComponent::openProject()
{
    maybeSaveThen ([this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Open Ethereal Project",
                    project.file.existsAsFile() ? project.file.getParentDirectory() : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                    "*.ethereal");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
        {
            if (fc.getResult().existsAsFile())
                loadProjectFile (fc.getResult());
        });
    });
}

void MainComponent::loadProjectFile (const juce::File& f, bool fromRecovery)
{
    engine.stop();
    fxRack->closeAllPluginWindows();
    juce::String err;
    juce::MouseCursor::showWaitCursor();
    const bool ok = project.load (f, *pluginHost, err);
    juce::MouseCursor::hideWaitCursor();
    if (! ok)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Could not open project", err);
        newProject (false);
        return;
    }
    project.prepareAllChains (engine.getSampleRate(), engine.getBlockSize());
    if (fromRecovery)
    {
        project.file = juce::File();
        project.setDirty (true);
    }
    else
        addRecent (f);

    project.undoManager.clearUndoHistory();
    state.selectedTrackId = project.tracks.empty() ? -1 : project.tracks.front()->id;
    state.selectedClipId = -1;
    state.showMasterFx = false;
    engine.setPosition (0);
    project.sendChangeMessage();
    state.sendChangeMessage();
    fxRack->refresh (true);
    masterPanel->refresh();
    timeline->zoomToFit();
    if (! err.isEmpty())
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Project opened with warnings", err);
}

void MainComponent::saveProject (std::function<void (bool)> done)
{
    if (! project.file.getFullPathName().endsWithIgnoreCase (".ethereal") || ! project.file.getParentDirectory().isDirectory())
    {
        saveProjectAs (done);
        return;
    }
    juce::String err;
    juce::MouseCursor::showWaitCursor();
    const bool ok = project.save (project.file, err);
    juce::MouseCursor::hideWaitCursor();
    if (! ok)
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Save failed", err);
    else
        addRecent (project.file);
    updateTitle();
    if (done) done (ok);
}

void MainComponent::saveProjectAs (std::function<void (bool)> done)
{
    auto start = project.file.existsAsFile() ? project.file
                                             : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("My Recording.ethereal");
    chooser = std::make_unique<juce::FileChooser> ("Save Ethereal Project", start, "*.ethereal");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting | juce::FileBrowserComponent::canSelectFiles,
                          [this, done] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f == juce::File()) { if (done) done (false); return; }
        project.file = f.withFileExtension (".ethereal");
        saveProject (done);
    });
}

void MainComponent::addRecent (const juce::File& f)
{
    recentFiles.addFile (f);
    appProperties->getUserSettings()->setValue ("recentFiles", recentFiles.toString());
}

void MainComponent::requestQuit (std::function<void (bool)> done)
{
    if (engine.isRecording()) engine.stop();
    if (! project.isDirty() || project.getLength() == 0) { done (true); return; }
    juce::AlertWindow::showYesNoCancelBox (juce::MessageBoxIconType::QuestionIcon, "Quit Ethereal",
        "Save changes before quitting?", "Save", "Don't Save", "Cancel", this,
        juce::ModalCallbackFunction::create ([this, done] (int r)
        {
            if (r == 1) saveProject ([done] (bool ok) { done (ok); });
            else done (r == 2);
        }));
}

void MainComponent::openFileFromCommandLine (const juce::String& commandLine)
{
    auto path = commandLine.unquoted().trim();
    juce::File f (path);
    if (path.isNotEmpty() && juce::File::isAbsolutePath (path) && f.existsAsFile())
    {
        if (f.hasFileExtension ("ethereal"))
            maybeSaveThen ([this, f] { loadProjectFile (f); });
        else
            importFiles ({ f.getFullPathName() }, -1, 0);
    }
}

//==============================================================================
void MainComponent::exportMix()
{
    if (project.getLength() == 0)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Export", "There is nothing to export yet - record or import some audio first.");
        return;
    }
    dialogs::show ("Export", std::make_unique<ExportPanel> (project, [this] (ExportSettings s)
    {
        auto base = project.file.existsAsFile() ? project.file.getSiblingFile (project.file.getFileNameWithoutExtension())
                                                : juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Ethereal Mix");
        const auto ext = ExportSettings::extensionFor (s.format);
        chooser = std::make_unique<juce::FileChooser> ("Export Mix", base.withFileExtension (ext), "*" + ext);
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting | juce::FileBrowserComponent::canSelectFiles,
                              [this, s, ext] (const juce::FileChooser& fc) mutable
        {
            if (fc.getResult() == juce::File()) return;
            s.file = fc.getResult().withFileExtension (ext);
            engine.stop();
            const auto res = exporter::exportProject (project, engine, s);
            if (res.ok)
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Export complete",
                    s.file.getFileName() + "\n\nLength: " + formatTime (res.seconds) +
                    "\nIntegrated loudness: " + juce::String (res.integratedLufs, 1) + " LUFS" +
                    "\nPeak: " + juce::String (res.peakDb, 1) + " dBFS");
            else
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Export failed", res.error);
        });
    }), this);
}

void MainComponent::importAudio()
{
    chooser = std::make_unique<juce::FileChooser> ("Import Audio", juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                   processing::getImportWildcard());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                          [this] (const juce::FileChooser& fc)
    {
        juce::StringArray files;
        for (auto& f : fc.getResults()) files.add (f.getFullPathName());
        if (! files.isEmpty()) importFiles (files, -1, engine.getPosition());
    });
}

void MainComponent::importFiles (const juce::StringArray& files, int trackId, juce::int64 position)
{
    if (engine.isRecording()) return;
    for (auto& path : files)
    {
        juce::File f (path);
        if (f.hasFileExtension ("ethereal"))
        {
            maybeSaveThen ([this, f] { loadProjectFile (f); });
            return;
        }
    }

    juce::StringArray errors;
    for (auto& path : files)
    {
        juce::File f (path);
        int tid = trackId;
        auto* existing = project.findTrack (tid);
        if (existing == nullptr)
        {
            // reuse an empty selected track, otherwise create one named after the file
            auto* sel = project.findTrack (state.selectedTrackId);
            if (sel != nullptr && sel->clips.empty() && files.size() == 1) tid = sel->id;
            else
            {
                if (project.tracks.size() >= 16) { errors.add ("Track limit reached (16)."); break; }
                tid = project.addTrack (f.getFileNameWithoutExtension())->id;
            }
        }
        juce::String err;
        juce::MouseCursor::showWaitCursor();
        const int clipId = processing::importAudioFile (project, f, tid, position, err);
        juce::MouseCursor::hideWaitCursor();
        if (clipId < 0) errors.add (err);
        else state.selectClip (tid, clipId);
    }
    project.changed();
    if (project.getLength() > 0 && project.tracks.size() > 0)
        timeline->repaint();
    if (! errors.isEmpty())
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Import", errors.joinIntoString ("\n"));
}

//==============================================================================
void MainComponent::armTrack (int trackId)
{
    if (engine.isRecording()) return;
    auto* t = project.findTrack (trackId);
    if (t == nullptr) return;
    const bool newState = ! t->armed;
    for (auto& tr : project.tracks) tr->armed = false;
    t->armed = newState;
    state.selectTrack (trackId);
    project.sendChangeMessage();
}

void MainComponent::toggleRecord()
{
    if (engine.isRecording())
    {
        engine.stop();
        transport->refresh();
        return;
    }

    Track* target = nullptr;
    for (auto& t : project.tracks) if (t->armed) target = t.get();
    if (target == nullptr) target = project.findTrack (state.selectedTrackId);
    if (target == nullptr)
    {
        if (project.tracks.size() >= 16) return;
        target = project.addTrack ("Voice");
    }
    for (auto& t : project.tracks) t->armed = (t.get() == target);
    project.sendChangeMessage();

    if (! engine.startRecording (target->id))
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, "No microphone input",
            "Ethereal could not find an active audio input.\nOpen the audio settings to choose your microphone / interface?",
            "Audio Settings", "Cancel", this,
            juce::ModalCallbackFunction::create ([this] (int r) { if (r == 1) showAudioSettings(); }));
    }
    transport->refresh();
}

void MainComponent::onTakeFinished (int trackId, juce::int64 start, SourcePtr source, juce::int64 latency)
{
    if (source == nullptr) return;
    auto* t = project.findTrack (trackId);
    if (t == nullptr) t = project.addTrack ("Recovered Take");

    int takeNumber = 1;
    for (auto& tr : project.tracks)
        for (auto& c : tr->clips)
            if (c.name.startsWith ("Take ")) takeNumber = juce::jmax (takeNumber, c.name.fromFirstOccurrenceOf ("Take ", false, false).getIntValue() + 1);

    int newClipId = -1;
    const int tid = t->id;
    project.edit ("Record", [&]
    {
        auto* track = project.findTrack (tid);
        Clip c;
        c.id = newClipId = project.newId();
        c.source = source;
        c.name = "Take " + juce::String (takeNumber);
        c.start = start;
        c.offset = latency;   // latency compensation: skip the late part
        c.length = source->getLength() - latency;
        c.fadeIn = c.fadeOut = (juce::int64) (project.sampleRate * 0.004);
        track->clips.push_back (c);
    });
    state.selectClip (tid, newClipId);
    transport->refresh();
}

void MainComponent::addTrack()
{
    if (project.tracks.size() >= 16 || engine.isRecording()) return;
    auto* t = project.addTrack();
    state.selectTrack (t->id);
    project.changed();
}

void MainComponent::deleteTrack (int trackId)
{
    auto* t = project.findTrack (trackId);
    if (t == nullptr || engine.isRecording()) return;
    auto doDelete = [this, trackId]
    {
        fxRack->closeAllPluginWindows();
        project.removeTrack (trackId);
        project.undoManager.clearUndoHistory();   // track structure is not part of undo snapshots
        state.selectedClipId = -1;
        state.selectedTrackId = project.tracks.empty() ? -1 : project.tracks.front()->id;
        project.changed();
        state.sendChangeMessage();
        fxRack->refresh (true);
    };
    if (t->clips.empty()) { doDelete(); return; }
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Delete Track",
        "Delete \"" + t->name + "\" and all its clips?\nThis cannot be undone.", "Delete", "Cancel", this,
        juce::ModalCallbackFunction::create ([doDelete] (int r) { if (r == 1) doDelete(); }));
}

void MainComponent::splitAtPlayhead()
{
    if (engine.isRecording()) return;
    const auto pos = engine.getPosition();
    if (auto* c = project.findClip (state.selectedClipId); c != nullptr && pos > c->start && pos < c->end())
        processing::splitClip (project, state.selectedClipId, pos);
    else
        processing::splitAllAt (project, pos, state.selectedTrackId);
}

void MainComponent::deleteSelected()
{
    if (engine.isRecording()) return;
    if (project.findClip (state.selectedClipId) != nullptr)
    {
        processing::deleteClip (project, state.selectedClipId);
        state.clearClipSelection();
    }
}

void MainComponent::handleClipMenu (int clipId, int r)
{
    auto* c = project.findClip (clipId);
    if (c == nullptr) return;
    using T = Timeline;
    switch (r)
    {
        case T::menuSplit:     processing::splitClip (project, clipId, engine.getPosition()); break;
        case T::menuDelete:    processing::deleteClip (project, clipId); break;
        case T::menuDuplicate: processing::duplicateClip (project, clipId); break;
        case T::menuNormalize: processing::normalizeClip (project, clipId); break;
        case T::menuAiDenoise: processing::aiDenoiseClip (project, clipId); break;
        case T::menuSpectral:  spectralCleanUp (clipId); break;
        case T::menuLearnNoise:learnNoise (clipId); break;
        case T::menuReverse:   processing::reverseClip (project, clipId); break;
        case T::menuResetFades:project.edit ("Remove Fades", [this, clipId] { if (auto* cc = project.findClip (clipId)) cc->fadeIn = cc->fadeOut = 0; }); break;
        case T::menuGain:
        case T::menuRename:
        {
            const bool gain = r == T::menuGain;
            auto* aw = new juce::AlertWindow (gain ? "Clip Gain" : "Rename Clip", gain ? "Gain in dB (-60 to +24):" : "Clip name:", juce::MessageBoxIconType::NoIcon, this);
            aw->addTextEditor ("v", gain ? juce::String (c->gainDb, 1) : c->name);
            aw->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
            aw->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            aw->enterModalState (true, juce::ModalCallbackFunction::create ([this, aw, clipId, gain] (int res)
            {
                if (res != 1) return;
                const auto txt = aw->getTextEditorContents ("v");
                if (gain) processing::setClipGain (project, clipId, txt.getFloatValue());
                else if (txt.trim().isNotEmpty()) project.edit ("Rename Clip", [this, clipId, txt] { if (auto* cc = project.findClip (clipId)) cc->name = txt.trim(); });
            }), true);
            break;
        }
        default: break;
    }
}

void MainComponent::aiCleanUp()
{
    auto ids = targetClipIds();
    if (ids.empty())
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Clean Voice",
                                                "Select a clip (or a track with recordings) first.");
        return;
    }
    engine.stop();
    for (int id : ids)
        if (! processing::aiDenoiseClip (project, id))
            break;
}

void MainComponent::learnNoise (int clipId)
{
    auto* c = project.findClip (clipId);
    if (c == nullptr || c->source == nullptr) return;
    juce::AudioBuffer<float> mono (1, (int) c->length);
    mono.clear();
    const auto& src = c->source->buffer;
    for (int ch = 0; ch < src.getNumChannels(); ++ch)
        mono.addFrom (0, 0, src, ch, (int) c->offset, (int) juce::jmin (c->length, (juce::int64) src.getNumSamples() - c->offset), 1.0f / (float) src.getNumChannels());
    learnedProfile = noise::learnProfile (mono);
    learnedProfileSource = "\"" + c->name + "\" (" + juce::String ((double) c->length / project.sampleRate, 1) + " s)";
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Noise profile learned",
        "Profile learned from " + learnedProfileSource + ".\nNow select a clip and choose Spectral Noise Reduction.");
}

void MainComponent::spectralCleanUp (int clipId)
{
    if (project.findClip (clipId) == nullptr) return;
    dialogs::show ("Spectral Noise Reduction",
        std::make_unique<SpectralDenoisePanel> (! learnedProfile.empty(), learnedProfileSource,
            [this, clipId] (noise::SpectralSettings s, bool useLearned)
            {
                engine.stop();
                processing::spectralDenoiseClip (project, clipId, useLearned ? learnedProfile : noise::NoiseProfile {}, s);
            }), this);
}

void MainComponent::showAudioSettings()
{
    dialogs::show ("Audio Settings", std::make_unique<AudioSettingsPanel> (engine), this, true);
}

//==============================================================================
//  Autosave + crash recovery
//==============================================================================
juce::File MainComponent::autosaveFolder() const
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Ethereal").getChildFile ("Autosave");
}

void MainComponent::checkForRecovery()
{
    auto folder = autosaveFolder();
    folder.createDirectory();
    auto lock = folder.getChildFile ("session.lock");
    auto autosave = folder.getChildFile ("autosave.ethereal");
    const bool crashed = lock.existsAsFile() && autosave.existsAsFile();

    if (crashed)
    {
        const auto when = autosave.getLastModificationTime().toString (true, true, false);
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Recover session?",
            "Ethereal did not shut down properly last time.\nAn autosave from " + when + " is available. Recover it?",
            "Recover", "Discard", this,
            juce::ModalCallbackFunction::create ([this, autosave] (int r)
            {
                if (r == 1)
                {
                    auto copy = autosaveFolder().getChildFile ("recovered.ethereal");
                    autosave.copyFileTo (copy);
                    loadProjectFile (copy, true);
                }
                else
                    autosave.deleteFile();
            }));
    }
    lock.replaceWithText (juce::Time::getCurrentTime().toISO8601 (true));
}

void MainComponent::autosaveNow()
{
    if (autosaveBusy.load() || project.getLength() == 0) return;
    autosaveBusy = true;

    auto sources = std::make_shared<std::vector<SourcePtr>>();
    juce::ValueTree st;
    {
        const juce::ScopedLock sl (project.lock);
        st = project.createState (*sources);
    }
    auto xml = std::make_shared<juce::String> (st.toXmlString());
    auto target = autosaveFolder().getChildFile ("autosave.ethereal");

    autosavePool.addJob ([this, xml, sources, target]
    {
        juce::String err;
        if (auto parsed = juce::XmlDocument::parse (*xml))
            Project::writeArchive (target, juce::ValueTree::fromXml (*parsed), *sources, err);
        autosaveBusy = false;
    });
}

} // namespace ethereal

#include "Dialogs.h"
#include "Common/Logo.h"

namespace ethereal
{

namespace dialogs
{
    void show (const juce::String& title, std::unique_ptr<juce::Component> content, juce::Component* parent, bool resizable)
    {
        juce::DialogWindow::LaunchOptions o;
        o.dialogTitle = title;
        o.content.setOwned (content.release());
        o.componentToCentreAround = parent;
        o.dialogBackgroundColour = colours::bg1;
        o.escapeKeyTriggersCloseButton = true;
        o.useNativeTitleBar = true;
        o.resizable = resizable;
        o.launchAsync();
    }

    void closeParentDialog (juce::Component* content)
    {
        if (auto* dw = content->findParentComponentOfClass<juce::DialogWindow>())
            dw->exitModalState (0);
        if (auto* dw = content->findParentComponentOfClass<juce::DialogWindow>())
            juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<juce::DialogWindow> (dw)] { delete sp.getComponent(); });
    }
}

static juce::Label* makeLabel (juce::OwnedArray<juce::Label>& arr, juce::Component& parent, const juce::String& text)
{
    auto* l = arr.add (new juce::Label ({}, text));
    l->setFont (uiFont (12.5f, true));
    l->setColour (juce::Label::textColourId, colours::textDim);
    parent.addAndMakeVisible (l);
    return l;
}

//==============================================================================
ExportPanel::ExportPanel (const Project& p, std::function<void (ExportSettings)> cb) : project (p), onExport (std::move (cb))
{
    format.addItemList ({ "WAV (uncompressed)", "FLAC (lossless)", "MP3", "OGG Vorbis" }, 1);
    format.setSelectedId (1);
    bitDepth.addItemList ({ "16-bit", "24-bit", "32-bit float" }, 1);
    bitDepth.setSelectedId (2);
    mp3Rate.addItemList ({ "128 kbps", "192 kbps", "256 kbps", "320 kbps" }, 1);
    mp3Rate.setSelectedId (3);
    sampleRate.addItem ("Project rate (" + juce::String (project.sampleRate / 1000.0, 1) + " kHz)", 1);
    sampleRate.addItem ("44.1 kHz", 2);
    sampleRate.addItem ("48 kHz", 3);
    sampleRate.addItem ("96 kHz", 4);
    sampleRate.setSelectedId (1);
    normalize.addItemList ({ "Off", "Peak (-1 dBFS)", "Podcast  -16 LUFS", "Streaming  -14 LUFS (Spotify / YouTube)", "Broadcast  -23 LUFS (EBU R128)" }, 1);
    normalize.setSelectedId (3);
    range.addItem ("Whole project", 1);
    range.addItem ("Loop range only", 2);
    range.setItemEnabled (2, project.loopEnd > project.loopStart);
    range.setSelectedId (1);

    oggQuality.setSliderStyle (juce::Slider::LinearHorizontal);
    oggQuality.setRange (0, 10, 1);
    oggQuality.setValue (7);
    oggQuality.setTextBoxStyle (juce::Slider::TextBoxRight, false, 40, 22);

    for (auto* c : { (juce::Component*) &format, (juce::Component*) &bitDepth, (juce::Component*) &mp3Rate, (juce::Component*) &sampleRate,
                     (juce::Component*) &normalize, (juce::Component*) &range, (juce::Component*) &oggQuality })
        addAndMakeVisible (c);

    for (auto t : { "Format", "Bit depth", "MP3 bitrate", "OGG quality", "Sample rate", "Loudness", "Range" })
        makeLabel (labels, *this, t);

    format.onChange = [this] { updateVisibility(); };
    exportButton.getProperties().set ("primary", true);
    exportButton.onClick = [this]
    {
        auto s = currentSettings();
        auto callback = onExport;
        dialogs::closeParentDialog (this);
        if (callback) callback (s);
    };
    cancelButton.onClick = [this] { dialogs::closeParentDialog (this); };
    addAndMakeVisible (exportButton);
    addAndMakeVisible (cancelButton);

    updateVisibility();
    setSize (500, 400);
}

ExportSettings ExportPanel::currentSettings() const
{
    ExportSettings s;
    s.format = (ExportSettings::Format) (format.getSelectedId() - 1);
    s.bitDepth = bitDepth.getSelectedId() == 1 ? 16 : (bitDepth.getSelectedId() == 2 ? 24 : 32);
    s.mp3Kbps = std::array<int, 4> { 128, 192, 256, 320 } [(size_t) juce::jlimit (0, 3, mp3Rate.getSelectedId() - 1)];
    s.oggQuality = (int) oggQuality.getValue();
    s.sampleRate = std::array<double, 4> { 0.0, 44100.0, 48000.0, 96000.0 } [(size_t) juce::jlimit (0, 3, sampleRate.getSelectedId() - 1)];
    s.normalize = (ExportSettings::Normalize) (normalize.getSelectedId() - 1);
    s.loopRangeOnly = range.getSelectedId() == 2;
    return s;
}

void ExportPanel::updateVisibility()
{
    const int f = format.getSelectedId();
    bitDepth.setVisible (f == 1 || f == 2);
    bitDepth.setItemEnabled (3, f == 1);
    if (f == 2 && bitDepth.getSelectedId() == 3) bitDepth.setSelectedId (2);
    mp3Rate.setVisible (f == 3);
    oggQuality.setVisible (f == 4);
    sampleRate.setItemEnabled (4, f != 3);
    if (f == 3 && sampleRate.getSelectedId() == 4) sampleRate.setSelectedId (3);
    labels[1]->setVisible (bitDepth.isVisible());
    labels[2]->setVisible (mp3Rate.isVisible());
    labels[3]->setVisible (oggQuality.isVisible());
    resized();
}

void ExportPanel::resized()
{
    auto r = getLocalBounds().reduced (24, 20);
    r.removeFromTop (34);
    auto row = [&] (juce::Label* l, juce::Component& c)
    {
        if (! c.isVisible()) return;
        auto rr = r.removeFromTop (30);
        l->setBounds (rr.removeFromLeft (120));
        c.setBounds (rr);
        r.removeFromTop (10);
    };
    row (labels[0], format);
    row (labels[1], bitDepth);
    row (labels[2], mp3Rate);
    row (labels[3], oggQuality);
    row (labels[4], sampleRate);
    row (labels[5], normalize);
    row (labels[6], range);

    auto buttons = getLocalBounds().reduced (24, 20).removeFromBottom (34);
    exportButton.setBounds (buttons.removeFromRight (130));
    buttons.removeFromRight (8);
    cancelButton.setBounds (buttons.removeFromRight (100));
}

void ExportPanel::paint (juce::Graphics& g)
{
    g.fillAll (colours::bg1);
    g.setColour (colours::text);
    g.setFont (uiFont (17.0f, true));
    g.drawText ("Export Mix", getLocalBounds().reduced (24, 18).removeFromTop (26), juce::Justification::centredLeft);
    g.setColour (colours::textFaint);
    g.setFont (uiFont (11.5f));
    g.drawFittedText ("All tracks, effects and automation are rendered. A peak-safe limiter keeps loudness targets clean.",
                      getLocalBounds().reduced (24, 18).removeFromBottom (78).removeFromTop (34), juce::Justification::centredLeft, 2);
}

//==============================================================================
SpectralDenoisePanel::SpectralDenoisePanel (bool hasLearnedProfile, const juce::String& src,
                                            std::function<void (noise::SpectralSettings, bool)> cb)
    : onApply (std::move (cb)), profileText (src), hasProfile (hasLearnedProfile)
{
    auto setup = [this] (juce::Slider& s, double lo, double hi, double step, double v, const juce::String& suffix)
    {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setRange (lo, hi, step);
        s.setValue (v);
        s.setTextValueSuffix (suffix);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 22);
        addAndMakeVisible (s);
    };
    noise::SpectralSettings d;
    setup (reduction, 3.0, 40.0, 0.5, d.reductionDb, " dB");
    setup (sensitivity, 0.5, 4.0, 0.05, d.sensitivity, "x");
    setup (smoothing, 0.0, 1.0, 0.01, d.smoothing, "");

    useLearned.setToggleState (hasProfile, juce::dontSendNotification);
    useLearned.setEnabled (hasProfile);
    addAndMakeVisible (useLearned);

    applyButton.getProperties().set ("primary", true);
    applyButton.onClick = [this]
    {
        noise::SpectralSettings s;
        s.reductionDb = (float) reduction.getValue();
        s.sensitivity = (float) sensitivity.getValue();
        s.smoothing = (float) smoothing.getValue();
        const bool learned = useLearned.getToggleState();
        auto cbk = onApply;
        dialogs::closeParentDialog (this);
        if (cbk) cbk (s, learned);
    };
    cancelButton.onClick = [this] { dialogs::closeParentDialog (this); };
    addAndMakeVisible (applyButton);
    addAndMakeVisible (cancelButton);
    setSize (480, 330);
}

void SpectralDenoisePanel::resized()
{
    auto r = getLocalBounds().reduced (24, 20);
    r.removeFromTop (78);
    for (auto* s : { &reduction, &sensitivity, &smoothing })
    {
        auto row = r.removeFromTop (30);
        row.removeFromLeft (120);
        s->setBounds (row);
        r.removeFromTop (10);
    }
    useLearned.setBounds (r.removeFromTop (26).withTrimmedLeft (116));
    auto buttons = getLocalBounds().reduced (24, 20).removeFromBottom (34);
    applyButton.setBounds (buttons.removeFromRight (120));
    buttons.removeFromRight (8);
    cancelButton.setBounds (buttons.removeFromRight (100));
}

void SpectralDenoisePanel::paint (juce::Graphics& g)
{
    g.fillAll (colours::bg1);
    auto r = getLocalBounds().reduced (24, 18);
    g.setColour (colours::text);
    g.setFont (uiFont (17.0f, true));
    g.drawText ("Spectral Noise Reduction", r.removeFromTop (26), juce::Justification::centredLeft);
    g.setColour (colours::textDim);
    g.setFont (uiFont (12.0f));
    g.drawFittedText (hasProfile ? "Learned profile: " + profileText
                                 : "No profile learned - the quietest parts of the clip are used. Tip: right-click a clip of pure room noise and choose 'Learn Noise Profile'.",
                      r.removeFromTop (44), juce::Justification::centredLeft, 3);
    r.removeFromTop (8);
    g.setFont (uiFont (12.5f, true));
    for (auto t : { "Reduction", "Sensitivity", "Smoothing" })
    {
        g.drawText (t, r.removeFromTop (30), juce::Justification::centredLeft);
        r.removeFromTop (10);
    }
}

//==============================================================================
AudioSettingsPanel::AudioSettingsPanel (AudioEngine& e)
    : engine (e), selector (e.deviceManager, 1, 2, 2, 2, false, false, false, false)
{
    addAndMakeVisible (selector);
    stereo.setToggleState (engine.recordStereo.load(), juce::dontSendNotification);
    stereo.onClick = [this] { engine.recordStereo = stereo.getToggleState(); };
    addAndMakeVisible (stereo);

    clickLevel.setSliderStyle (juce::Slider::LinearHorizontal);
    clickLevel.setRange (0.0, 1.0, 0.01);
    clickLevel.setValue (engine.metronomeLevel.load());
    clickLevel.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    clickLevel.onValueChange = [this] { engine.metronomeLevel = (float) clickLevel.getValue(); };
    addAndMakeVisible (clickLevel);
    setSize (560, 520);
}

void AudioSettingsPanel::resized()
{
    auto r = getLocalBounds().reduced (16);
    auto bottom = r.removeFromBottom (70);
    selector.setBounds (r);
    stereo.setBounds (bottom.removeFromTop (28).withTrimmedLeft (8));
    bottom.removeFromTop (8);
    auto row = bottom.removeFromTop (26);
    row.removeFromLeft (140);
    clickLevel.setBounds (row);
}

void AudioSettingsPanel::paint (juce::Graphics& g)
{
    g.fillAll (colours::bg1);
    auto r = getLocalBounds().reduced (16).removeFromBottom (70);
    r.removeFromTop (36);
    g.setColour (colours::textDim);
    g.setFont (uiFont (12.5f, true));
    g.drawText ("Metronome volume", r.removeFromTop (26).withTrimmedLeft (8), juce::Justification::centredLeft);
}

//==============================================================================
AboutPanel::AboutPanel() { setSize (460, 300); }

void AboutPanel::paint (juce::Graphics& g)
{
    g.fillAll (colours::bg0);
    auto r = getLocalBounds().reduced (30);
    Logo::drawLockup (g, r.removeFromTop (60).toFloat().withSizeKeepingCentre (280.0f, 52.0f), colours::text);
    r.removeFromTop (16);
    g.setColour (colours::textDim);
    g.setFont (uiFont (13.0f));
    g.drawText ("Version " + juce::String (JUCE_APPLICATION_VERSION_STRING), r.removeFromTop (20), juce::Justification::centred);
    r.removeFromTop (14);
    g.setColour (colours::textFaint);
    g.setFont (uiFont (12.0f));
    g.drawFittedText ("Voice recording studio.\nOpen source under the GNU AGPLv3.\n\n"
                      "Built with JUCE, RNNoise (Xiph / Mozilla, BSD) and Shine MP3 (LGPL).\nVST is a trademark of Steinberg Media Technologies GmbH.",
                      r, juce::Justification::centredTop, 8);
}

} // namespace ethereal

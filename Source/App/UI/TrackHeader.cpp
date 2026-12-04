#include "TrackHeader.h"
#include "App/EffectChain.h"

namespace ethereal
{

TrackHeader::TrackHeader (Project& p, AudioEngine& e, EditorState& s, int id)
    : project (p), engine (e), state (s), trackId (id)
{
    nameLabel.setFont (uiFont (14.0f, true));
    nameLabel.setColour (juce::Label::textColourId, colours::text);
    nameLabel.setEditable (false, true, false);
    nameLabel.setTooltip ("Double-click to rename");
    nameLabel.onTextChange = [this]
    {
        if (auto* t = track())
        {
            t->name = nameLabel.getText().trim().isNotEmpty() ? nameLabel.getText().trim() : t->name;
            project.changed();
        }
    };
    nameLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (nameLabel);

    armButton.getProperties().set ("record", true);
    armButton.setOnColour (colours::record);
    armButton.onClick = [this] { if (onArmClicked) onArmClicked (trackId); };

    for (auto* b : { &muteButton, &soloButton, &fxButton })
    {
        b->getProperties().set ("corner", 4.0);
        addAndMakeVisible (b);
    }
    muteButton.setTooltip ("Mute");
    soloButton.setTooltip ("Solo");
    fxButton.setTooltip ("Show this track's effects");
    muteButton.getProperties().set ("onColour", (juce::int64) colours::warning.getARGB());
    soloButton.getProperties().set ("onColour", (juce::int64) colours::cyan.getARGB());
    muteButton.onClick = [this] { if (auto* t = track()) { t->mute = ! t->mute; project.changed(); refresh(); } };
    soloButton.onClick = [this] { if (auto* t = track()) { t->solo = ! t->solo; project.changed(); refresh(); } };
    fxButton.onClick = [this] { if (onFxClicked) onFxClicked (trackId); };

    autoButton.setOnColour (colours::cyan);
    autoButton.onClick = [this]
    {
        if (auto* t = track())
        {
            t->showAutomation = ! t->showAutomation;
            if (onAutomationToggled) onAutomationToggled (trackId);
            refresh();
        }
    };
    for (auto* b : { (juce::Button*) &armButton, (juce::Button*) &autoButton })
    {
        b->getProperties().set ("corner", 4.0);
        addAndMakeVisible (b);
    }

    volume.setSliderStyle (juce::Slider::LinearHorizontal);
    volume.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    volume.setRange (-60.0, 6.0, 0.1);
    volume.setSkewFactorFromMidPoint (-12.0);
    volume.setDoubleClickReturnValue (true, 0.0);
    volume.onValueChange = [this]
    {
        if (auto* t = track()) { t->volumeDb = volume.getValue() <= -59.9 ? -96.0f : (float) volume.getValue(); project.setDirty (true); }
        volume.setTooltip ("Volume: " + (volume.getValue() <= -59.9 ? juce::String ("-inf") : juce::String (volume.getValue(), 1)) + " dB");
        repaint();
    };
    addAndMakeVisible (volume);

    pan.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    pan.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    pan.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    pan.setRange (-1.0, 1.0, 0.01);
    pan.setDoubleClickReturnValue (true, 0.0);
    pan.getProperties().set ("bipolar", true);
    pan.setColour (juce::Slider::rotarySliderFillColourId, colours::cyan);
    pan.onValueChange = [this]
    {
        if (auto* t = track()) { t->pan = (float) pan.getValue(); project.setDirty (true); }
        const int v = juce::roundToInt (pan.getValue() * 100.0);
        pan.setTooltip ("Pan: " + (v == 0 ? juce::String ("Centre") : (v < 0 ? "L " + juce::String (-v) : "R " + juce::String (v))));
    };
    addAndMakeVisible (pan);

    refresh();
    startTimerHz (30);
}

TrackHeader::~TrackHeader() { stopTimer(); }

void TrackHeader::refresh()
{
    auto* t = track();
    if (t == nullptr) return;
    nameLabel.setText (t->name, juce::dontSendNotification);
    armButton.setToggleState (t->armed, juce::dontSendNotification);
    muteButton.setToggleState (t->mute, juce::dontSendNotification);
    soloButton.setToggleState (t->solo, juce::dontSendNotification);
    autoButton.setToggleState (t->showAutomation, juce::dontSendNotification);
    const int numFx = (int) t->fx->slots.size();
    fxButton.setButtonText (numFx > 0 ? "FX " + juce::String (numFx) : "FX");
    fxButton.setToggleState (state.selectedTrackId == trackId && ! state.showMasterFx, juce::dontSendNotification);
    if (! volume.isMouseButtonDown()) volume.setValue (juce::jmax (-60.0f, t->volumeDb), juce::dontSendNotification);
    if (! pan.isMouseButtonDown())    pan.setValue (t->pan, juce::dontSendNotification);
    volume.setEnabled (! t->volumeAuto.isActive());
    pan.setEnabled (! t->panAuto.isActive());
    repaint();
}

void TrackHeader::timerCallback()
{
    if (auto* t = track())
    {
        const float l = t->meterL.exchange (0.0f), r = t->meterR.exchange (0.0f);
        levelL = l > levelL ? l : levelL * 0.86f;
        levelR = r > levelR ? r : levelR * 0.86f;
        if (l > holdL || r > holdR) { holdL = juce::jmax (holdL, l); holdR = juce::jmax (holdR, r); holdCounter = 40; }
        else if (--holdCounter < 0) { holdL *= 0.95f; holdR *= 0.95f; }
        repaint (getLocalBounds().removeFromRight (16));
    }
}

void TrackHeader::resized()
{
    auto r = getLocalBounds().withTrimmedLeft (10).withTrimmedRight (20).reduced (0, 8);
    auto top = r.removeFromTop (24);
    armButton.setBounds (top.removeFromLeft (24));
    top.removeFromLeft (6);
    nameLabel.setBounds (top);

    r.removeFromTop (6);
    auto row = r.removeFromTop (24);
    muteButton.setBounds (row.removeFromLeft (26)); row.removeFromLeft (4);
    soloButton.setBounds (row.removeFromLeft (26)); row.removeFromLeft (4);
    autoButton.setBounds (row.removeFromLeft (26)); row.removeFromLeft (4);
    fxButton.setBounds (row.removeFromLeft (52));
    pan.setBounds (row.removeFromRight (30).expanded (0, 3));

    r.removeFromTop (6);
    if (r.getHeight() >= 16)
        volume.setBounds (r.removeFromTop (20));
}

void TrackHeader::paint (juce::Graphics& g)
{
    auto* t = track();
    if (t == nullptr) return;
    const bool selected = state.selectedTrackId == trackId && ! state.showMasterFx;
    auto r = getLocalBounds();

    g.setColour (selected ? colours::bg2.brighter (0.03f) : colours::bg1);
    g.fillRect (r);
    g.setColour (colours::outline);
    g.fillRect (r.removeFromBottom (1));
    g.fillRect (getLocalBounds().removeFromRight (1));

    const auto tc = colours::trackColour (t->colourIndex);
    g.setColour (selected ? tc : tc.withAlpha (0.55f));
    g.fillRect (getLocalBounds().removeFromLeft (3).reduced (0, 6));

    // meter
    auto meter = getLocalBounds().removeFromRight (16).reduced (4, 10).toFloat();
    auto drawBar = [&] (juce::Rectangle<float> b, float level, float hold)
    {
        g.setColour (colours::bg3);
        g.fillRoundedRectangle (b, 1.5f);
        const float db = juce::Decibels::gainToDecibels (level, -60.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f);
        auto fill = b.withTop (b.getBottom() - b.getHeight() * frac);
        g.setGradientFill (juce::ColourGradient (colours::record, 0, b.getY(), colours::accent, 0, b.getY() + b.getHeight() * 0.35f, false));
        g.fillRoundedRectangle (fill, 1.5f);
        const float hdb = juce::Decibels::gainToDecibels (hold, -60.0f);
        if (hdb > -59.0f)
        {
            const float hy = b.getBottom() - b.getHeight() * juce::jlimit (0.0f, 1.0f, (hdb + 60.0f) / 66.0f);
            g.setColour (hdb > -0.1f ? colours::record : colours::text.withAlpha (0.7f));
            g.fillRect (b.getX(), hy, b.getWidth(), 1.5f);
        }
    };
    drawBar (meter.removeFromLeft (3.5f), levelL, holdL);
    meter.removeFromLeft (1.0f);
    drawBar (meter.removeFromLeft (3.5f), levelR, holdR);

    // volume readout
    if (volume.isVisible() && volume.getHeight() > 0)
    {
        g.setColour (colours::textFaint);
        g.setFont (uiFont (10.5f));
        const auto vr = volume.getBounds().translated (0, 15).withHeight (12);
        if (vr.getBottom() < getHeight())
        {
            juce::String txt = t->volumeAuto.isActive() ? "Automated" : (t->volumeDb <= -59.9f ? "-inf dB" : juce::String (t->volumeDb, 1) + " dB");
            g.drawText (txt, vr, juce::Justification::left);
        }
    }
}

void TrackHeader::mouseDown (const juce::MouseEvent& e)
{
    state.selectTrack (trackId);
    if (e.mods.isPopupMenu())
        showMenu();
    else if (e.getNumberOfClicks() == 2)
        nameLabel.showEditor();
}

void TrackHeader::showMenu()
{
    juce::PopupMenu m;
    m.addItem (1, "Rename");
    juce::PopupMenu colourMenu;
    for (int i = 0; i < 8; ++i)
    {
        juce::PopupMenu::Item item ("Colour " + juce::String (i + 1));
        item.itemID = 100 + i;
        item.colour = colours::trackColour (i);
        colourMenu.addItem (item);
    }
    m.addSubMenu ("Colour", colourMenu);
    m.addSeparator();
    m.addItem (2, "Clear volume automation", track() != nullptr && track()->volumeAuto.isActive());
    m.addItem (3, "Clear pan automation", track() != nullptr && track()->panAuto.isActive());
    m.addSeparator();
    m.addItem (4, "Move up");
    m.addItem (5, "Move down");
    m.addSeparator();
    m.addItem (9, "Delete track");

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe = juce::Component::SafePointer<TrackHeader> (this)] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto* self = safe.getComponent();
        auto* t = self->track();
        if (t == nullptr) return;
        if (r == 1) self->nameLabel.showEditor();
        else if (r >= 100) { t->colourIndex = r - 100; self->project.changed(); }
        else if (r == 2) self->project.edit ("Clear Automation", [t] { t->volumeAuto.points.clear(); });
        else if (r == 3) self->project.edit ("Clear Automation", [t] { t->panAuto.points.clear(); });
        else if (r == 4) self->project.moveTrack (self->trackId, self->project.indexOfTrack (self->trackId) - 1);
        else if (r == 5) self->project.moveTrack (self->trackId, self->project.indexOfTrack (self->trackId) + 1);
        else if (r == 9 && self->onDeleteRequested) self->onDeleteRequested (self->trackId);
    });
}

} // namespace ethereal

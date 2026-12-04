#include "FxRack.h"
#include "App/ChainPresets.h"
#include "DSP/EffectFactory.h"

namespace ethereal
{

//==============================================================================
/** Vertical list of slots with bypass, remove and drag-to-reorder. */
class FxRack::SlotList : public juce::Component
{
public:
    explicit SlotList (FxRack& o) : owner (o) {}

    static constexpr int rowH = 36;

    void paint (juce::Graphics& g) override
    {
        auto* chain = owner.currentChain();
        g.setColour (colours::bg1);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
        if (chain == nullptr) return;

        const auto& slots = chain->slots;
        for (int i = 0; i < (int) slots.size(); ++i)
        {
            auto r = rowBounds (i).toFloat();
            if (dragIndex == i) r = r.withY ((float) dragY - rowH * 0.5f);
            const auto& s = *slots[(size_t) i];
            const bool sel = s.id == owner.selectedSlotId;
            const bool byp = s.bypassed.load();

            g.setColour (sel ? colours::bg3 : colours::bg2);
            g.fillRoundedRectangle (r, 6.0f);
            if (sel)
            {
                g.setColour (colours::accent.withAlpha (0.8f));
                g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.2f);
            }

            // index
            g.setColour (colours::textFaint);
            g.setFont (monoFont (11.0f));
            g.drawText (juce::String (i + 1), r.withWidth (22.0f).translated (4.0f, 0.0f), juce::Justification::centred);

            // power
            auto pw = powerBounds (r);
            auto icon = makeIcon (Icon::Power);
            icon.applyTransform (juce::AffineTransform::scale (pw.getWidth() / 24.0f).translated (pw.getX(), pw.getY()));
            g.setColour (byp ? colours::textFaint : colours::accent);
            g.strokePath (icon, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            // name
            g.setColour (byp ? colours::textFaint : colours::text);
            g.setFont (uiFont (13.0f, true));
            auto nameR = r.withTrimmedLeft (52.0f).withTrimmedRight (26.0f);
            g.drawText (s.getName(), nameR, juce::Justification::centredLeft, true);
            if (! s.isBuiltin())
            {
                g.setColour (colours::cyan.withAlpha (0.8f));
                g.setFont (uiFont (9.5f, true));
                g.drawText ("VST3", r.withTrimmedRight (26.0f), juce::Justification::centredRight);
            }

            // remove
            auto x = closeBounds (r);
            auto cp = makeIcon (Icon::Close);
            cp.applyTransform (juce::AffineTransform::scale (x.getWidth() / 24.0f).translated (x.getX(), x.getY()));
            g.setColour (colours::textFaint.withAlpha (hoverRow == i ? 1.0f : 0.5f));
            g.strokePath (cp, juce::PathStrokeType (1.5f));
        }

        if (slots.empty())
        {
            g.setColour (colours::textFaint);
            g.setFont (uiFont (12.5f));
            g.drawFittedText ("No effects yet.\nPick a Chain Preset\nor add an effect.", getLocalBounds().reduced (12), juce::Justification::centred, 4);
        }
    }

    juce::Rectangle<int> rowBounds (int i) const { return { 6, 6 + i * (rowH + 4), getWidth() - 12, rowH }; }
    static juce::Rectangle<float> powerBounds (juce::Rectangle<float> r) { return { r.getX() + 26.0f, r.getCentreY() - 9.0f, 18.0f, 18.0f }; }
    static juce::Rectangle<float> closeBounds (juce::Rectangle<float> r) { return { r.getRight() - 22.0f, r.getCentreY() - 8.0f, 16.0f, 16.0f }; }

    int rowAt (int y) const
    {
        auto* chain = owner.currentChain();
        if (chain == nullptr) return -1;
        const int i = (y - 6) / (rowH + 4);
        return i >= 0 && i < (int) chain->slots.size() && y >= 6 ? i : -1;
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int r = rowAt (e.y);
        if (r != hoverRow) { hoverRow = r; repaint(); }
    }
    void mouseExit (const juce::MouseEvent&) override { hoverRow = -1; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        auto* chain = owner.currentChain();
        const int i = rowAt (e.y);
        pressIndex = i;
        dragIndex = -1;
        if (chain == nullptr || i < 0) return;
        auto& s = *chain->slots[(size_t) i];
        auto r = rowBounds (i).toFloat();

        if (powerBounds (r).expanded (4.0f).contains (e.position)) { owner.setBypass (s.id, ! s.bypassed.load()); pressIndex = -1; return; }
        if (closeBounds (r).expanded (4.0f).contains (e.position)) { owner.removeSlot (s.id); pressIndex = -1; return; }

        owner.selectSlot (s.id);
        if (e.mods.isPopupMenu())
        {
            juce::PopupMenu m;
            m.addItem (1, s.bypassed.load() ? "Enable" : "Bypass");
            if (! s.isBuiltin()) m.addItem (2, "Open Plug-in Window");
            m.addSeparator();
            m.addItem (3, "Move Up", i > 0);
            m.addItem (4, "Move Down", i + 1 < (int) chain->slots.size());
            m.addSeparator();
            m.addItem (5, "Remove");
            const int id = s.id;
            m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [this, id, i] (int res)
            {
                auto* ch = owner.currentChain();
                if (ch == nullptr || res == 0) return;
                for (auto& sl : ch->slots)
                    if (sl->id == id)
                    {
                        if (res == 1) owner.setBypass (id, ! sl->bypassed.load());
                        if (res == 2) owner.openPluginWindow (id);
                        if (res == 3) owner.moveSlot (id, i - 1);
                        if (res == 4) owner.moveSlot (id, i + 1);
                        if (res == 5) owner.removeSlot (id);
                        break;
                    }
            });
            pressIndex = -1;
        }
        else if (e.getNumberOfClicks() == 2 && ! s.isBuiltin())
            owner.openPluginWindow (s.id);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (pressIndex < 0 || e.getDistanceFromDragStartY() == 0) return;
        if (std::abs (e.getDistanceFromDragStartY()) > 4) dragIndex = pressIndex;
        dragY = e.y;
        repaint();
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        auto* chain = owner.currentChain();
        if (dragIndex >= 0 && chain != nullptr)
        {
            const int target = juce::jlimit (0, (int) chain->slots.size() - 1, (e.y - 6) / (rowH + 4));
            if (target != dragIndex)
                owner.moveSlot (chain->slots[(size_t) dragIndex]->id, target);
        }
        dragIndex = pressIndex = -1;
        repaint();
    }

private:
    FxRack& owner;
    int hoverRow = -1, pressIndex = -1, dragIndex = -1, dragY = 0;
};

//==============================================================================
FxRack::FxRack (Project& p, AudioEngine& e, EditorState& s, PluginHost& h)
    : project (p), engine (e), state (s), host (h)
{
    slotList = std::make_unique<SlotList> (*this);
    addAndMakeVisible (*slotList);

    addButton.getProperties().set ("primary", true);
    addButton.onClick = [this] { showAddMenu(); };
    presetButton.onClick = [this] { showChainPresetMenu(); };
    saveButton.onClick = [this] { saveChainDialog(); };
    presetButton.setTooltip ("One-click effect chains: Podcast Voice, Radio Host, Warm Vocal...");
    saveButton.setTooltip ("Save this chain as your own preset");
    masterButton.setClickingTogglesState (false);
    masterButton.onClick = [this]
    {
        state.showMasterFx = ! state.showMasterFx;
        state.sendChangeMessage();
    };
    for (auto* b : { (juce::Component*) &addButton, (juce::Component*) &presetButton, (juce::Component*) &saveButton, (juce::Component*) &masterButton })
        addAndMakeVisible (b);

    editorViewport.setScrollBarsShown (true, false);
    editorViewport.setScrollBarThickness (8);
    addAndMakeVisible (editorViewport);

    openPluginButton.onClick = [this] { openPluginWindow (selectedSlotId); };
    addChildComponent (openPluginButton);

    state.addChangeListener (this);
    project.addChangeListener (this);
    refresh (true);
}

FxRack::~FxRack()
{
    state.removeChangeListener (this);
    project.removeChangeListener (this);
    closeAllPluginWindows();
    editorViewport.setViewedComponent (nullptr, false);
    editor.reset();
}

void FxRack::closeAllPluginWindows() { pluginWindows.clear(); }

void FxRack::changeListenerCallback (juce::ChangeBroadcaster*) { refresh(); }

EffectChain* FxRack::currentChain() const
{
    if (state.showMasterFx) return project.masterFx.get();
    if (auto* t = project.findTrack (state.selectedTrackId)) return t->fx.get();
    return nullptr;
}

juce::String FxRack::currentTitle() const
{
    if (state.showMasterFx) return "MASTER BUS";
    if (auto* t = project.findTrack (state.selectedTrackId)) return t->name.toUpperCase();
    return "NO TRACK SELECTED";
}

void FxRack::refresh (bool force)
{
    auto* chain = currentChain();
    masterButton.setToggleState (state.showMasterFx, juce::dontSendNotification);
    addButton.setEnabled (chain != nullptr);
    presetButton.setEnabled (chain != nullptr);
    saveButton.setEnabled (chain != nullptr && ! chain->slots.empty());

    // validate the selected slot
    FxSlot* sel = nullptr;
    if (chain != nullptr)
    {
        for (auto& s : chain->slots) if (s->id == selectedSlotId) sel = s.get();
        if (sel == nullptr && ! chain->slots.empty()) { sel = chain->slots.front().get(); selectedSlotId = sel->id; }
    }
    if (sel == nullptr) selectedSlotId = -1;

    // close plugin windows whose slots no longer exist anywhere
    for (auto it = pluginWindows.begin(); it != pluginWindows.end();)
    {
        bool exists = false;
        auto check = [&] (EffectChain& c) { for (auto& s : c.slots) if (s->id == it->first) exists = true; };
        check (*project.masterFx);
        for (auto& t : project.tracks) check (*t->fx);
        it = exists ? std::next (it) : pluginWindows.erase (it);
    }

    if (force || chain != shownChain || selectedSlotId != shownSlotId)
    {
        shownChain = chain;
        shownSlotId = selectedSlotId;
        editorViewport.setViewedComponent (nullptr, false);
        editor.reset();
        controller.reset();
        openPluginButton.setVisible (false);
        emptyText = {};

        if (sel != nullptr && sel->isBuiltin())
        {
            controller = std::make_unique<DirectParamController> (*sel->builtin);
            controller->onChange = [this] { project.setDirty (true); };
            editor = std::make_unique<EffectEditor> (*sel->builtin, *controller, true);
            editor->onPresetLoaded = [this] { project.setDirty (true); };
            editorViewport.setViewedComponent (editor.get(), false);
        }
        else if (sel != nullptr)
        {
            openPluginButton.setVisible (true);
            emptyText = sel->getName() + "  -  third-party VST3 plug-in";
        }
        else if (chain == nullptr)
            emptyText = "Select a track to edit its effects.";
        else
            emptyText = "Add an effect or choose a one-click Chain Preset to shape this sound.";
        resized();
    }
    slotList->repaint();
    repaint();
}

void FxRack::resized()
{
    auto r = getLocalBounds().reduced (12, 8);
    auto header = r.removeFromTop (32);
    masterButton.setBounds (header.removeFromRight (masterButton.getIdealWidth (30)).reduced (0, 1));
    header.removeFromRight (8);
    saveButton.setBounds (header.removeFromRight (96).reduced (0, 1));
    header.removeFromRight (6);
    presetButton.setBounds (header.removeFromRight (124).reduced (0, 1));
    header.removeFromRight (6);
    addButton.setBounds (header.removeFromRight (124).reduced (0, 1));

    r.removeFromTop (8);
    slotList->setBounds (r.removeFromLeft (230));
    r.removeFromLeft (12);
    editorViewport.setBounds (r);
    if (editor != nullptr)
    {
        const int w = r.getWidth() - (editor->getIdealHeight (r.getWidth()) > r.getHeight() ? 10 : 0);
        editor->setSize (w, juce::jmax (r.getHeight(), editor->getIdealHeight (w)));
    }
    openPluginButton.setBounds (r.withSizeKeepingCentre (220, 36).translated (0, 20));
}

void FxRack::paint (juce::Graphics& g)
{
    g.fillAll (colours::bg0);
    g.setColour (colours::outline);
    g.fillRect (getLocalBounds().removeFromTop (1));

    auto r = getLocalBounds().reduced (12, 8);
    auto header = r.removeFromTop (32);
    g.setColour (colours::accent);
    g.setFont (uiFont (11.0f, true));
    g.drawText ("EFFECTS", header.removeFromLeft (64), juce::Justification::centredLeft);
    g.setColour (colours::text);
    g.setFont (uiFont (14.0f, true));
    g.drawText (currentTitle(), header.withTrimmedRight (420), juce::Justification::centredLeft, true);

    if (emptyText.isNotEmpty())
    {
        r.removeFromTop (8);
        r.removeFromLeft (242);
        g.setColour (colours::bg1);
        g.fillRoundedRectangle (r.toFloat(), 8.0f);
        g.setColour (colours::textDim);
        g.setFont (uiFont (14.0f));
        g.drawText (emptyText, r.translated (0, openPluginButton.isVisible() ? -20 : 0), juce::Justification::centred, true);
    }
}

//==============================================================================
void FxRack::selectSlot (int slotId)
{
    selectedSlotId = slotId;
    refresh();
}

void FxRack::showAddMenu()
{
    auto* chain = currentChain();
    if (chain == nullptr) return;

    juce::PopupMenu m;
    std::map<juce::String, juce::PopupMenu> byCategory;
    juce::StringArray order;
    const auto& all = EffectFactory::getAll();
    for (int i = 0; i < (int) all.size(); ++i)
    {
        if (! order.contains (all[(size_t) i].category)) order.add (all[(size_t) i].category);
        byCategory[all[(size_t) i].category].addItem (1 + i, all[(size_t) i].name);
    }
    m.addSectionHeader ("ETHEREAL EFFECTS");
    for (auto& cat : order)
        m.addSubMenu (cat, byCategory[cat]);

    m.addSectionHeader ("VST3 PLUG-INS");
    const auto plugins = host.getEffectPlugins();
    juce::PopupMenu pm;
    std::map<juce::String, juce::PopupMenu> byVendor;
    for (int i = 0; i < plugins.size(); ++i)
        byVendor[plugins[i].manufacturerName.isNotEmpty() ? plugins[i].manufacturerName : juce::String ("Unknown")].addItem (1000 + i, plugins[i].name);
    for (auto& [vendor, menu] : byVendor)
        pm.addSubMenu (vendor, menu);
    if (plugins.isEmpty())
        pm.addItem (-1, "No plug-ins found yet", false);
    m.addSubMenu ("Installed Plug-ins", pm, true);
    m.addItem (999, "Scan / Manage Plug-ins...");

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&addButton), [this, plugins] (int r)
    {
        const auto& effects = EffectFactory::getAll();
        if (r >= 1 && r <= (int) effects.size()) addBuiltin (effects[(size_t) r - 1].id);
        else if (r == 999) host.showPluginManager();
        else if (r >= 1000 && r - 1000 < plugins.size()) addPlugin (plugins[r - 1000]);
    });
}

void FxRack::addBuiltin (const juce::String& effectId)
{
    auto* chain = currentChain();
    if (chain == nullptr || chain->slots.size() >= 16) return;
    auto slot = chain->createBuiltinSlot (effectId);
    if (slot == nullptr) return;
    const int id = slot->id;
    {
        const juce::ScopedLock sl (project.lock);
        chain->slots.push_back (std::move (slot));
    }
    selectedSlotId = id;
    project.changed();
}

void FxRack::addPlugin (const juce::PluginDescription& desc)
{
    auto* chain = currentChain();
    if (chain == nullptr || chain->slots.size() >= 16) return;
    juce::String err;
    auto inst = host.createInstance (desc, chain->getSampleRate(), chain->getBlockSize(), err);
    if (inst == nullptr)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Plug-in failed to load",
                                                desc.name + "\n\n" + err);
        return;
    }
    auto slot = chain->createPluginSlot (std::move (inst));
    const int id = slot->id;
    {
        const juce::ScopedLock sl (project.lock);
        chain->slots.push_back (std::move (slot));
    }
    selectedSlotId = id;
    project.changed();
    openPluginWindow (id);
}

void FxRack::removeSlot (int slotId)
{
    auto* chain = currentChain();
    if (chain == nullptr) return;
    pluginWindows.erase (slotId);
    if (shownSlotId == slotId)
    {
        editorViewport.setViewedComponent (nullptr, false);
        editor.reset();
        controller.reset();
        shownSlotId = -1;
    }
    std::unique_ptr<FxSlot> removed;
    {
        const juce::ScopedLock sl (project.lock);
        for (auto it = chain->slots.begin(); it != chain->slots.end(); ++it)
            if ((*it)->id == slotId) { removed = std::move (*it); chain->slots.erase (it); break; }
    }
    removed.reset();
    project.changed();
}

void FxRack::moveSlot (int slotId, int newIndex)
{
    auto* chain = currentChain();
    if (chain == nullptr) return;
    {
        const juce::ScopedLock sl (project.lock);
        auto& v = chain->slots;
        auto it = std::find_if (v.begin(), v.end(), [slotId] (auto& s) { return s->id == slotId; });
        if (it == v.end()) return;
        auto slot = std::move (*it);
        v.erase (it);
        newIndex = juce::jlimit (0, (int) v.size(), newIndex);
        v.insert (v.begin() + newIndex, std::move (slot));
    }
    project.changed();
}

void FxRack::setBypass (int slotId, bool bypassed)
{
    if (auto* chain = currentChain())
        for (auto& s : chain->slots)
            if (s->id == slotId) s->bypassed = bypassed;
    project.setDirty (true);
    slotList->repaint();
}

void FxRack::openPluginWindow (int slotId)
{
    auto* chain = currentChain();
    if (chain == nullptr) return;
    for (auto& s : chain->slots)
        if (s->id == slotId && s->plugin != nullptr)
        {
            if (auto existing = pluginWindows.find (slotId); existing != pluginWindows.end())
            {
                existing->second->toFront (true);
                return;
            }
            pluginWindows[slotId] = std::make_unique<PluginEditorWindow> (*s->plugin, [this, slotId]
            {
                juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<FxRack> (this), slotId]
                {
                    if (safe != nullptr) safe->pluginWindows.erase (slotId);
                });
            });
            return;
        }
}

void FxRack::showChainPresetMenu()
{
    auto* chain = currentChain();
    if (chain == nullptr) return;

    juce::PopupMenu m;
    m.addSectionHeader ("ONE-CLICK CHAINS");
    const auto& presets = chainpresets::factory();
    for (int i = 0; i < (int) presets.size(); ++i)
    {
        juce::PopupMenu::Item item (presets[(size_t) i].name);
        item.itemID = 1 + i;
        item.shortcutKeyDescription = presets[(size_t) i].description;
        m.addItem (item);
    }
    const auto user = chainpresets::listUser();
    if (! user.isEmpty())
    {
        m.addSectionHeader ("MY CHAINS");
        for (int i = 0; i < user.size(); ++i)
            m.addItem (500 + i, user[i].getFileNameWithoutExtension());
    }
    m.addSeparator();
    m.addItem (900, "Clear Chain", ! chain->slots.empty());
    m.addItem (901, "Open Chain Folder");

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetButton), [this, user] (int r)
    {
        auto* ch = currentChain();
        if (ch == nullptr || r == 0) return;
        const auto& pr = chainpresets::factory();
        if (r >= 1 && r <= (int) pr.size())
        {
            pluginWindows.clear();
            editorViewport.setViewedComponent (nullptr, false);
            editor.reset(); controller.reset(); shownSlotId = -1;
            chainpresets::apply (pr[(size_t) r - 1], *ch, project);
            selectedSlotId = -1;
            refresh (true);
        }
        else if (r >= 500 && r - 500 < user.size())
        {
            pluginWindows.clear();
            editorViewport.setViewedComponent (nullptr, false);
            editor.reset(); controller.reset(); shownSlotId = -1;
            chainpresets::applyState (chainpresets::loadUser (user[r - 500]), *ch, project, &host);
            selectedSlotId = -1;
            refresh (true);
        }
        else if (r == 900)
        {
            pluginWindows.clear();
            editorViewport.setViewedComponent (nullptr, false);
            editor.reset(); controller.reset(); shownSlotId = -1;
            chainpresets::apply ({}, *ch, project);
            refresh (true);
        }
        else if (r == 901)
        {
            chainpresets::userFolder().createDirectory();
            chainpresets::userFolder().startAsProcess();
        }
    });
}

void FxRack::saveChainDialog()
{
    auto* chain = currentChain();
    if (chain == nullptr) return;
    saveWindow = std::make_unique<juce::AlertWindow> ("Save Chain", "Name for this effect chain:", juce::MessageBoxIconType::NoIcon, this);
    saveWindow->addTextEditor ("name", "My Chain");
    saveWindow->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    saveWindow->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    saveWindow->enterModalState (true, juce::ModalCallbackFunction::create ([this] (int r)
    {
        if (r == 1 && saveWindow != nullptr)
            if (auto* ch = currentChain())
                if (! chainpresets::saveUser (*ch, saveWindow->getTextEditorContents ("name")))
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Save Chain", "Could not save the chain.");
        saveWindow.reset();
    }), false);
}

} // namespace ethereal

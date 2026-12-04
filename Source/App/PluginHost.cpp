#include "PluginHost.h"
#include "Common/EtherealLookAndFeel.h"

namespace ethereal
{

PluginHost::PluginHost (juce::PropertiesFile& s) : settings (s)
{
    formatManager.addDefaultFormats();
    if (auto xml = settings.getXmlValue ("knownPlugins"))
        knownPlugins.recreateFromXml (*xml);
    knownPlugins.addChangeListener (this);
}

PluginHost::~PluginHost()
{
    knownPlugins.removeChangeListener (this);
    if (managerWindow != nullptr) delete managerWindow.getComponent();
}

void PluginHost::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (auto xml = knownPlugins.createXml())
    {
        settings.setValue ("knownPlugins", xml.get());
        settings.saveIfNeeded();
    }
}

juce::File PluginHost::getDeadMansPedalFile() const
{
    return settings.getFile().getSiblingFile ("PluginScanRecovery.txt");
}

std::unique_ptr<juce::AudioPluginInstance> PluginHost::createInstance (const juce::PluginDescription& desc, double sr,
                                                                       int block, juce::String& error)
{
    return formatManager.createPluginInstance (desc, sr, block, error);
}

juce::Array<juce::PluginDescription> PluginHost::getEffectPlugins() const
{
    juce::Array<juce::PluginDescription> result;
    for (auto& d : knownPlugins.getTypes())
        if (! d.isInstrument)
            result.add (d);
    std::sort (result.begin(), result.end(), [] (const juce::PluginDescription& a, const juce::PluginDescription& b)
    {
        const int m = a.manufacturerName.compareIgnoreCase (b.manufacturerName);
        return m != 0 ? m < 0 : a.name.compareIgnoreCase (b.name) < 0;
    });
    return result;
}

void PluginHost::showPluginManager()
{
    if (managerWindow != nullptr)
    {
        managerWindow->toFront (true);
        return;
    }

    struct ManagerWindow : public juce::DocumentWindow
    {
        ManagerWindow (PluginHost& h)
            : DocumentWindow ("Plug-in Manager", colours::bg1, DocumentWindow::closeButton)
        {
            setUsingNativeTitleBar (false);
            setTitleBarHeight (32);
            auto* list = new juce::PluginListComponent (h.formatManager, h.knownPlugins, h.getDeadMansPedalFile(), &h.settings, true);
            list->setSize (760, 520);
            setContentOwned (list, true);
            setResizable (true, false);
            centreWithSize (760, 560);
            setVisible (true);
        }
        void closeButtonPressed() override { delete this; }
    };

    managerWindow = new ManagerWindow (*this);
}

//==============================================================================
PluginEditorWindow::PluginEditorWindow (juce::AudioPluginInstance& plugin, std::function<void()> onClose)
    : DocumentWindow (plugin.getName(), colours::bg1, DocumentWindow::closeButton | DocumentWindow::minimiseButton),
      onCloseCallback (std::move (onClose))
{
    setUsingNativeTitleBar (false);
    setTitleBarHeight (30);
    juce::AudioProcessorEditor* ed = plugin.hasEditor() ? plugin.createEditorIfNeeded() : nullptr;
    if (ed == nullptr)
        ed = new juce::GenericAudioProcessorEditor (plugin);
    setContentOwned (ed, true);
    setResizable (ed->isResizable(), false);
    setAlwaysOnTop (true);
    centreWithSize (getWidth(), getHeight());
    setVisible (true);
}

PluginEditorWindow::~PluginEditorWindow()
{
    clearContentComponent();
}

void PluginEditorWindow::closeButtonPressed()
{
    if (onCloseCallback) onCloseCallback();   // owner deletes us
}

} // namespace ethereal

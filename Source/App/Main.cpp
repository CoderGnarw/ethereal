#include <juce_gui_basics/juce_gui_basics.h>
#include "UI/MainComponent.h"
#include "Common/EtherealLookAndFeel.h"
#include "EtherealAssets.h"

namespace ethereal
{

class MainWindow : public juce::DocumentWindow
{
public:
    MainWindow (juce::ApplicationCommandManager& cm)
        : DocumentWindow ("Ethereal", colours::bg0, DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar (false);
        setTitleBarHeight (30);
        auto icon = juce::ImageCache::getFromMemory (EtherealAssets::ethereal_icon_1024_png, EtherealAssets::ethereal_icon_1024_pngSize);
        if (icon.isValid()) setIcon (icon);

        content = new MainComponent (cm);
        setContentOwned (content, true);
        setMenuBar (content, 26);
        setResizable (true, false);
        setResizeLimits (1100, 700, 10000, 10000);

        auto area = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
        centreWithSize (juce::jmin (1600, area.getWidth() - 60), juce::jmin (980, area.getHeight() - 60));
        setVisible (true);
        if (area.getWidth() < 1500) setFullScreen (true);
    }

    ~MainWindow() override { setMenuBar (nullptr); }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

    MainComponent* content = nullptr;
};

//==============================================================================
class EtherealApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return "Ethereal"; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override          { return false; }

    void initialise (const juce::String& commandLine) override
    {
        juce::LookAndFeel::setDefaultLookAndFeel (&lnf);
        window = std::make_unique<MainWindow> (commandManager);
        if (commandLine.trim().isNotEmpty())
            window->content->openFileFromCommandLine (commandLine);
    }

    void shutdown() override
    {
        if (window != nullptr)
        {
            window->content->shutdownCleanly();
            window.reset();
        }
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

    void systemRequestedQuit() override
    {
        if (window == nullptr || quitting) { quit(); return; }
        quitting = true;
        window->content->requestQuit ([this] (bool ok)
        {
            quitting = false;
            if (ok) quit();
        });
    }

    void anotherInstanceStarted (const juce::String& commandLine) override
    {
        if (window != nullptr)
        {
            window->toFront (true);
            window->content->openFileFromCommandLine (commandLine);
        }
    }

private:
    EtherealLookAndFeel lnf;
    juce::ApplicationCommandManager commandManager;
    std::unique_ptr<MainWindow> window;
    bool quitting = false;
};

} // namespace ethereal

START_JUCE_APPLICATION (ethereal::EtherealApplication)

#include <juce_gui_basics/juce_gui_basics.h>
#include "UI/MainComponent.h"
#include "UI/SplashScreen.h"
#include "StartupSound.h"
#include "Common/EtherealLookAndFeel.h"
#include "EtherealAssets.h"

namespace ethereal
{

class MainWindow : public juce::DocumentWindow
{
public:
    MainWindow (juce::ApplicationCommandManager& cm, bool showNow)
        : DocumentWindow ("Ethereal", colours::bg0, DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar (false);
        setTitleBarHeight (30);
        auto icon = juce::ImageCache::getFromMemory (EtherealAssets::ethereal_icon_1024_png, EtherealAssets::ethereal_icon_1024_pngSize);
        if (icon.isValid()) setIcon (icon);
        iconImage = icon;

        content = new MainComponent (cm);
        setContentOwned (content, true);
        setMenuBar (content, 26);
        setResizable (true, false);
        setResizeLimits (1100, 700, 10000, 10000);

        auto area = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
        centreWithSize (juce::jmin (1600, area.getWidth() - 60), juce::jmin (980, area.getHeight() - 60));
        smallScreen = area.getWidth() < 1500;
        if (showNow)
            reveal();
        else
            removeFromDesktop();   // no OS window yet: some platforms map a desktop window even while "hidden"
    }

    void reveal()
    {
        if (! isOnDesktop())
        {
            addToDesktop();
            if (iconImage.isValid()) setIcon (iconImage);
        }
        setVisible (true);
        if (smallScreen) setFullScreen (true);
        toFront (true);
    }

    ~MainWindow() override { setMenuBar (nullptr); }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

    MainComponent* content = nullptr;
    bool smallScreen = false;
    juce::Image iconImage;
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
        pendingCommandLine = commandLine;

        bool showSplash = true, playSound = true;
        {
            juce::PropertiesFile prefs (MainComponent::getSettingsOptions());
            showSplash = prefs.getBoolValue ("showSplash", true);
            playSound  = prefs.getBoolValue ("startupSound", true);
            // The startup sound uses the shared system mixer, which would block a
            // WASAPI exclusive-mode device from opening -> stay silent in that case.
            if (auto xml = prefs.getXmlValue ("audioDevice"))
                if (xml->getStringAttribute ("deviceType").containsIgnoreCase ("exclusive"))
                    playSound = false;
        }
        if (pendingCommandLine.contains ("--no-splash"))
        {
            showSplash = false;
            pendingCommandLine = pendingCommandLine.replace ("--no-splash", "").trim();
        }

        if (! showSplash)
        {
            createMainWindow (true);
            finishStartup();
            return;
        }

        splash = std::make_unique<SplashScreen>();
        if (playSound) startup_sound::play();

        splash->onLoad = [this]
        {
            createMainWindow (false);      // built hidden behind the splash
            splash->loaded();
        };
        splash->onReveal = [this]
        {
            if (window != nullptr) window->reveal();
        };
        splash->onFinished = [this]
        {
            juce::MessageManager::callAsync ([this]
            {
                splash.reset();
                if (window != nullptr)
                {
                    window->toFront (true);
                    finishStartup();
                }
            });
        };
    }

    void shutdown() override
    {
        startup_sound::stop();
        splash.reset();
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
        if (window == nullptr || splash != nullptr)
        {
            // still starting up: open it once the main window is ready
            pendingCommandLine = commandLine;
            return;
        }
        window->toFront (true);
        window->content->openFileFromCommandLine (commandLine);
    }

private:
    void createMainWindow (bool show)
    {
        window = std::make_unique<MainWindow> (commandManager, show);
    }

    void finishStartup()
    {
        if (pendingCommandLine.trim().isNotEmpty())
            window->content->openFileFromCommandLine (pendingCommandLine);
        pendingCommandLine = {};

        // crash recovery etc. only once the user can actually see the main window
        juce::MessageManager::callAsync ([this] { if (window != nullptr) window->content->startupFinished(); });
    }

    EtherealLookAndFeel lnf;
    juce::ApplicationCommandManager commandManager;
    std::unique_ptr<MainWindow> window;
    std::unique_ptr<SplashScreen> splash;
    juce::String pendingCommandLine;
    bool quitting = false;
};

} // namespace ethereal

START_JUCE_APPLICATION (ethereal::EtherealApplication)

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace ethereal
{

/**
    Borderless startup splash: the Ethereal mark draws itself in the centre of the
    screen (synced to the startup sound), the wordmark fades in, then the app loads
    behind it and the splash fades away over the main window.

    Sequence:
      0.00 s  window appears, sound starts, aura ring draws in
      0.80 s  voice line completes -> glow "bloom" (chime in the sound)
      0.95 s  wordmark fades in
      ~1.7 s  onLoad() is called -> the app builds its main window (may block briefly)
      >=2.6 s once loaded() has been called: onReveal(), then a 0.4 s fade-out, then onFinished()

    Click or press Esc/Space/Enter to skip ahead.
*/
class SplashScreen : public juce::Component, private juce::Timer
{
public:
    SplashScreen();
    ~SplashScreen() override;

    /** Called once when the splash wants the app to do its (blocking) loading work. */
    std::function<void()> onLoad;
    /** Called when the fade-out starts: show the main window now (it ends up underneath). */
    std::function<void()> onReveal;
    /** Called when the splash has fully faded out; delete it from here (asynchronously). */
    std::function<void()> onFinished;

    /** Tell the splash that loading has completed. */
    void loaded();

    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    enum class Phase { Intro, AboutToLoad, Loading, Loaded, FadingOut, Done };

    void timerCallback() override;
    double elapsed() const;
    void skip();
    void startFadeOut();

    double startMs = 0.0, loadedAt = -1.0, fadeStart = -1.0;
    Phase phase = Phase::Intro;
    bool skipRequested = false;
    juce::String status { "Starting" };

    static constexpr int shadow = 28;           // transparent margin for the drop shadow
    static constexpr double loadAt = 1.7;       // seconds: start loading once the logo has settled
    static constexpr double minShow = 2.6;      // seconds: minimum time on screen
    static constexpr double fadeTime = 0.4;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SplashScreen)
};

} // namespace ethereal

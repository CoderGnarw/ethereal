#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace ethereal
{

/** Vector logo rendering (mark + monoline wordmark), shared by app and plug-ins. */
struct Logo
{
    /** The "e" aura mark, fitted into area. */
    static void drawMark (juce::Graphics& g, juce::Rectangle<float> area, bool glow = true, float strokeScale = 1.0f);

    /** The ETHEREAL wordmark, fitted into area (keeps aspect ratio, left aligned). */
    static void drawWordmark (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour, float strokeWidth = -1.0f);

    /** Animated mark for the splash screen.
        ringProgress / waveProgress: 0..1 how much of each stroke is drawn,
        bloom: 0..1+ extra glow intensity. */
    static void drawMarkAnimated (juce::Graphics& g, juce::Rectangle<float> area,
                                  float ringProgress, float waveProgress, float bloom);

    /** Mark + wordmark lockup. */
    static void drawLockup (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour textColour);
};

class LogoComponent : public juce::Component
{
public:
    enum class Style { Mark, Lockup };
    explicit LogoComponent (Style s = Style::Lockup) : style (s) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override;
private:
    Style style;
};

} // namespace ethereal

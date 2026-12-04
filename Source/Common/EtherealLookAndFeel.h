#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace ethereal
{

namespace colours
{
    const juce::Colour bg0        { 0xff08090b };   // window background
    const juce::Colour bg1        { 0xff0e1014 };   // panels
    const juce::Colour bg2        { 0xff14171c };   // raised panels
    const juce::Colour bg3        { 0xff1b1f26 };   // controls
    const juce::Colour bg4        { 0xff242932 };   // hover
    const juce::Colour outline    { 0xff252a33 };
    const juce::Colour outlineHi  { 0xff353b47 };
    const juce::Colour text       { 0xffe8ebef };
    const juce::Colour textDim    { 0xff8b94a3 };
    const juce::Colour textFaint  { 0xff5a6270 };
    const juce::Colour accent     { 0xffc2ff3d };   // acid neon green
    const juce::Colour accentDeep { 0xff7fb51f };
    const juce::Colour record     { 0xffff3d5a };
    const juce::Colour warning    { 0xffffb020 };
    const juce::Colour cyan       { 0xff3de0ff };   // secondary (automation / pan)

    /** Track colour palette (all neon-ish but subdued so the accent stays king). */
    juce::Colour trackColour (int index);
}

/** UI font helper (Segoe UI on Windows, system sans elsewhere). */
juce::Font uiFont (float height, bool bold = false);
juce::Font monoFont (float height);

/** Draws a stroked path with a soft neon glow. */
void strokeWithGlow (juce::Graphics& g, const juce::Path& p, juce::Colour c, float thickness, float glowAmount = 1.0f);

class EtherealLookAndFeel : public juce::LookAndFeel_V4
{
public:
    EtherealLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float sliderPos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& bg, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;

    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                            bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                            const juce::String& shortcutKeyText, const juce::Drawable* icon, const juce::Colour* textColour) override;
    void drawPopupMenuSectionHeader (juce::Graphics&, const juce::Rectangle<int>&, const juce::String&) override;
    juce::Font getPopupMenuFont() override;

    void drawMenuBarBackground (juce::Graphics&, int w, int h, bool isMouseOverBar, juce::MenuBarComponent&) override;
    void drawMenuBarItem (juce::Graphics&, int w, int h, int itemIndex, const juce::String& itemText,
                          bool isMouseOverItem, bool isMenuOpen, bool isMouseOverBar, juce::MenuBarComponent&) override;
    juce::Font getMenuBarFont (juce::MenuBarComponent&, int itemIndex, const juce::String& itemText) override;

    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                        int thumbStart, int thumbSize, bool over, bool down) override;
    int getDefaultScrollbarWidth() override { return 10; }

    void drawDocumentWindowTitleBar (juce::DocumentWindow&, juce::Graphics&, int w, int h,
                                     int titleSpaceX, int titleSpaceW, const juce::Image* icon, bool drawTitleTextOnLeft) override;
    juce::Button* createDocumentWindowButton (int buttonType) override;
    void positionDocumentWindowButtons (juce::DocumentWindow&, int titleBarX, int titleBarY, int titleBarW, int titleBarH,
                                        juce::Button* minimise, juce::Button* maximise, juce::Button* close,
                                        bool positionTitleBarButtonsOnLeft) override;

    void drawTooltip (juce::Graphics&, const juce::String& text, int width, int height) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override;

    void drawProgressBar (juce::Graphics&, juce::ProgressBar&, int width, int height, double progress, const juce::String& textToShow) override;
    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawGroupComponentOutline (juce::Graphics&, int w, int h, const juce::String& text,
                                    const juce::Justification&, juce::GroupComponent&) override;
    void drawAlertBox (juce::Graphics&, juce::AlertWindow&, const juce::Rectangle<int>& textArea, juce::TextLayout&) override;
    juce::Font getAlertWindowTitleFont() override   { return uiFont (17.0f, true); }
    juce::Font getAlertWindowMessageFont() override { return uiFont (14.0f); }
    juce::Font getAlertWindowFont() override        { return uiFont (13.0f); }
    juce::Font getLabelFont (juce::Label&) override;
};

} // namespace ethereal

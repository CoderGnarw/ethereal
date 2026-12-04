#include "EtherealLookAndFeel.h"
#include "Logo.h"

namespace ethereal
{

juce::Colour colours::trackColour (int index)
{
    static const juce::uint32 palette[] = {
        0xffc2ff3d, // acid
        0xff3de0ff, // cyan
        0xffb57bff, // violet
        0xffff7ac8, // pink
        0xffffc23d, // amber
        0xff3dffb4, // mint
        0xffff8a3d, // orange
        0xff7aa8ff, // periwinkle
    };
    return juce::Colour (palette[(size_t) ((index % 8 + 8) % 8)]);
}

juce::Font uiFont (float height, bool bold)
{
   #if JUCE_WINDOWS
    return juce::Font (juce::FontOptions (bold ? "Segoe UI Semibold" : "Segoe UI", height, juce::Font::plain));
   #else
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
   #endif
}

juce::Font monoFont (float height)
{
   #if JUCE_WINDOWS
    return juce::Font (juce::FontOptions ("Consolas", height, juce::Font::plain));
   #else
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), height, juce::Font::plain));
   #endif
}

void strokeWithGlow (juce::Graphics& g, const juce::Path& p, juce::Colour c, float thickness, float glowAmount)
{
    if (glowAmount > 0.0f)
    {
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (c.withMultipliedAlpha (0.06f * glowAmount * (4 - i)));
            g.strokePath (p, juce::PathStrokeType (thickness + (float) i * 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

//==============================================================================
EtherealLookAndFeel::EtherealLookAndFeel()
{
    using namespace colours;
    setColourScheme ({ bg1, bg0, bg1, outline, text, bg3, juce::Colours::black, accent, text });

   #if JUCE_WINDOWS
    setDefaultSansSerifTypefaceName ("Segoe UI");
   #endif

    setColour (juce::ResizableWindow::backgroundColourId, bg0);
    setColour (juce::DocumentWindow::textColourId, text);
    setColour (juce::Label::textColourId, text);
    setColour (juce::Slider::rotarySliderFillColourId, accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, bg3);
    setColour (juce::Slider::trackColourId, accent);
    setColour (juce::Slider::backgroundColourId, bg3);
    setColour (juce::Slider::thumbColourId, text);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, bg3);
    setColour (juce::TextButton::buttonColourId, bg3);
    setColour (juce::TextButton::buttonOnColourId, accent);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, accent);
    setColour (juce::ComboBox::backgroundColourId, bg3);
    setColour (juce::ComboBox::outlineColourId, outline);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::arrowColourId, textDim);
    setColour (juce::PopupMenu::backgroundColourId, bg2);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.14f));
    setColour (juce::PopupMenu::highlightedTextColourId, accent);
    setColour (juce::TextEditor::backgroundColourId, bg3);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.3f));
    setColour (juce::TextEditor::outlineColourId, outline);
    setColour (juce::TextEditor::focusedOutlineColourId, accent.withAlpha (0.6f));
    setColour (juce::CaretComponent::caretColourId, accent);
    setColour (juce::ListBox::backgroundColourId, bg1);
    setColour (juce::ListBox::outlineColourId, outline);
    setColour (juce::ScrollBar::thumbColourId, outlineHi);
    setColour (juce::AlertWindow::backgroundColourId, bg2);
    setColour (juce::AlertWindow::textColourId, text);
    setColour (juce::AlertWindow::outlineColourId, outline);
    setColour (juce::ToggleButton::textColourId, text);
    setColour (juce::ToggleButton::tickColourId, accent);
    setColour (juce::ProgressBar::foregroundColourId, accent);
    setColour (juce::ProgressBar::backgroundColourId, bg3);
    setColour (juce::TooltipWindow::backgroundColourId, bg2);
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::TooltipWindow::outlineColourId, outlineHi);
    setColour (juce::GroupComponent::outlineColourId, outline);
    setColour (juce::GroupComponent::textColourId, textDim);
    setColour (juce::TableHeaderComponent::backgroundColourId, bg2);
    setColour (juce::TableHeaderComponent::textColourId, textDim);
    setColour (juce::TableHeaderComponent::outlineColourId, outline);
    setColour (juce::TableHeaderComponent::highlightColourId, bg3);
    setColour (juce::TreeView::backgroundColourId, bg1);
    setColour (juce::DirectoryContentsDisplayComponent::highlightColourId, accent.withAlpha (0.2f));
    setColour (juce::DirectoryContentsDisplayComponent::textColourId, text);
    setColour (juce::FileBrowserComponent::currentPathBoxBackgroundColourId, bg3);
    setColour (juce::FileBrowserComponent::currentPathBoxTextColourId, text);
    setColour (juce::FileBrowserComponent::filenameBoxBackgroundColourId, bg3);
    setColour (juce::FileBrowserComponent::filenameBoxTextColourId, text);
    setColour (juce::HyperlinkButton::textColourId, accent);
}

juce::Font EtherealLookAndFeel::getLabelFont (juce::Label& l)
{
    auto f = l.getFont();
    return f;
}

//==============================================================================
void EtherealLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                            float startAngle, float endAngle, juce::Slider& s)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float arcRadius = radius - 3.0f;
    const auto accentCol = s.findColour (juce::Slider::rotarySliderFillColourId);
    const bool enabled = s.isEnabled();
    const bool hover = s.isMouseOverOrDragging();

    // track
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour (colours::bg3.brighter (0.15f));
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // value arc (bipolar knobs start in the middle)
    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
    const float angle = startAngle + pos * (endAngle - startAngle);
    float from = startAngle;
    if (bipolar)
    {
        const double zeroPos = s.valueToProportionOfLength (0.0);
        from = startAngle + (float) zeroPos * (endAngle - startAngle);
    }
    if (std::abs (angle - from) > 0.01f)
    {
        juce::Path arc;
        arc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        strokeWithGlow (g, arc, enabled ? accentCol : colours::textFaint, 3.0f, enabled ? (hover ? 1.4f : 1.0f) : 0.0f);
    }

    // knob body
    const float bodyR = arcRadius - 6.0f;
    juce::ColourGradient grad (colours::bg4.brighter (0.08f), centre.x, centre.y - bodyR,
                               colours::bg2, centre.x, centre.y + bodyR, false);
    g.setGradientFill (grad);
    g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);
    g.setColour (hover ? colours::outlineHi.brighter (0.2f) : colours::outlineHi);
    g.drawEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.0f);

    // pointer
    juce::Path pointer;
    const float pLen = bodyR * 0.55f;
    pointer.startNewSubPath (0.0f, -bodyR + 3.0f);
    pointer.lineTo (0.0f, -bodyR + 3.0f + pLen);
    pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (centre));
    g.setColour (enabled ? colours::text : colours::textFaint);
    g.strokePath (pointer, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void EtherealLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float sliderPos, float, float,
                                            juce::Slider::SliderStyle style, juce::Slider& s)
{
    const auto col = s.findColour (juce::Slider::trackColourId);
    const bool horizontal = style == juce::Slider::LinearHorizontal || style == juce::Slider::LinearBar;
    const auto r = juce::Rectangle<int> (x, y, w, h).toFloat();

    if (horizontal)
    {
        const float cy = r.getCentreY();
        const auto trackR = juce::Rectangle<float> (r.getX(), cy - 2.0f, r.getWidth(), 4.0f);
        g.setColour (colours::bg3.brighter (0.15f));
        g.fillRoundedRectangle (trackR, 2.0f);

        const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
        const float zeroX = bipolar ? r.getX() + (float) s.valueToProportionOfLength (0.0) * r.getWidth() : r.getX();
        auto fill = juce::Rectangle<float>::leftTopRightBottom (juce::jmin (zeroX, sliderPos), cy - 2.0f, juce::jmax (zeroX, sliderPos), cy + 2.0f);
        g.setColour (col.withMultipliedAlpha (s.isEnabled() ? 1.0f : 0.3f));
        g.fillRoundedRectangle (fill, 2.0f);

        const float tw = 8.0f, th = juce::jmin (16.0f, r.getHeight() - 2.0f);
        auto thumb = juce::Rectangle<float> (sliderPos - tw * 0.5f, cy - th * 0.5f, tw, th);
        g.setColour (colours::text);
        g.fillRoundedRectangle (thumb, 2.5f);
        if (s.isMouseOverOrDragging())
        {
            g.setColour (col.withAlpha (0.5f));
            g.drawRoundedRectangle (thumb.expanded (1.5f), 3.0f, 1.0f);
        }
    }
    else
    {
        const float cx = r.getCentreX();
        const auto trackR = juce::Rectangle<float> (cx - 2.0f, r.getY(), 4.0f, r.getHeight());
        g.setColour (colours::bg3.brighter (0.15f));
        g.fillRoundedRectangle (trackR, 2.0f);
        g.setColour (col);
        g.fillRoundedRectangle (juce::Rectangle<float>::leftTopRightBottom (cx - 2.0f, sliderPos, cx + 2.0f, r.getBottom()), 2.0f);
        auto thumb = juce::Rectangle<float> (cx - 9.0f, sliderPos - 4.0f, 18.0f, 8.0f);
        g.setColour (colours::text);
        g.fillRoundedRectangle (thumb, 2.5f);
    }
}

//==============================================================================
void EtherealLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const float corner = (float) (double) b.getProperties().getWithDefault ("corner", 6.0);
    const bool on = b.getToggleState();
    const bool isRecord = (bool) b.getProperties().getWithDefault ("record", false);
    const bool isPrimary = (bool) b.getProperties().getWithDefault ("primary", false);
    const bool flat = (bool) b.getProperties().getWithDefault ("flat", false);
    const auto onCol = isRecord ? colours::record
                                : (b.getProperties().contains ("onColour") ? juce::Colour ((juce::uint32) (juce::int64) b.getProperties()["onColour"])
                                                                           : colours::accent);

    if (isPrimary)
    {
        // filled neon call-to-action
        auto fill = colours::accent.withMultipliedSaturation (over ? 1.0f : 0.92f).withMultipliedBrightness (down ? 0.85f : (over ? 1.05f : 1.0f));
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (colours::accent.withAlpha (0.05f * (float) (4 - i) * (over ? 1.6f : 1.0f)));
            g.fillRoundedRectangle (r.expanded ((float) i * 1.5f), corner + (float) i);
        }
        g.setColour (fill);
        g.fillRoundedRectangle (r, corner);
        return;
    }

    if (flat && ! on && ! over)
        return;

    juce::Colour base = flat ? colours::bg3 : colours::bg3;
    if (over) base = colours::bg4;
    if (down) base = colours::bg4.brighter (0.06f);
    if (! b.isEnabled()) base = colours::bg2;

    if (on)
    {
        for (int i = 2; i >= 1; --i)
        {
            g.setColour (onCol.withAlpha (0.06f * (float) (3 - i)));
            g.fillRoundedRectangle (r.expanded ((float) i * 1.5f), corner + (float) i);
        }
        g.setColour (onCol.withAlpha (0.14f).overlaidWith (juce::Colours::transparentBlack));
        g.setColour (base.interpolatedWith (onCol, 0.14f));
        g.fillRoundedRectangle (r, corner);
        g.setColour (onCol.withAlpha (0.85f));
        g.drawRoundedRectangle (r, corner, 1.0f);
    }
    else
    {
        g.setColour (base);
        g.fillRoundedRectangle (r, corner);
        if (! flat)
        {
            g.setColour (over ? colours::outlineHi.brighter (0.1f) : colours::outline);
            g.drawRoundedRectangle (r, corner, 1.0f);
        }
    }
}

juce::Font EtherealLookAndFeel::getTextButtonFont (juce::TextButton&, int h)
{
    return uiFont (juce::jmin (14.0f, (float) h * 0.48f), true);
}

void EtherealLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool over, bool)
{
    const bool on = b.getToggleState();
    const bool isPrimary = (bool) b.getProperties().getWithDefault ("primary", false);
    const bool isRecord = (bool) b.getProperties().getWithDefault ("record", false);
    juce::Colour c = colours::text;
    if (isPrimary) c = colours::bg0;
    else if (on) c = isRecord ? colours::record : (b.getProperties().contains ("onColour") ? juce::Colour ((juce::uint32) (juce::int64) b.getProperties()["onColour"]) : colours::accent);
    else if (! over) c = colours::text.withAlpha (0.88f);
    if (! b.isEnabled()) c = colours::textFaint;

    g.setColour (c);
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (6, 2), juce::Justification::centred, 1);
}

void EtherealLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    // pill switch + label
    auto r = b.getLocalBounds().toFloat();
    const float sw = 30.0f, sh = 16.0f;
    auto pill = juce::Rectangle<float> (r.getX() + 2.0f, r.getCentreY() - sh * 0.5f, sw, sh);
    const bool on = b.getToggleState();

    g.setColour (on ? colours::accent.withAlpha (0.18f) : colours::bg3);
    g.fillRoundedRectangle (pill, sh * 0.5f);
    g.setColour (on ? colours::accent : (over ? colours::outlineHi.brighter (0.2f) : colours::outlineHi));
    g.drawRoundedRectangle (pill, sh * 0.5f, 1.0f);

    const float knob = sh - 6.0f;
    const float kx = on ? pill.getRight() - knob - 3.0f : pill.getX() + 3.0f;
    auto k = juce::Rectangle<float> (kx, pill.getCentreY() - knob * 0.5f, knob, knob);
    if (on)
    {
        g.setColour (colours::accent.withAlpha (0.25f));
        g.fillEllipse (k.expanded (3.0f));
    }
    g.setColour (on ? colours::accent : colours::textDim);
    g.fillEllipse (k);

    g.setColour (b.isEnabled() ? colours::text : colours::textFaint);
    g.setFont (uiFont (13.0f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft ((int) sw + 10), juce::Justification::centredLeft, 1);
}

//==============================================================================
void EtherealLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<int> (0, 0, w, h).toFloat().reduced (0.5f);
    const bool over = box.isMouseOver (true);
    g.setColour (over ? colours::bg4 : colours::bg3);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (box.hasKeyboardFocus (true) ? colours::accent.withAlpha (0.6f) : (over ? colours::outlineHi : colours::outline));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);

    juce::Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.startNewSubPath (ax - 4.0f, ay - 2.0f);
    arrow.lineTo (ax, ay + 2.0f);
    arrow.lineTo (ax + 4.0f, ay - 2.0f);
    g.setColour (over ? colours::accent : colours::textDim);
    g.strokePath (arrow, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Font EtherealLookAndFeel::getComboBoxFont (juce::ComboBox& b)
{
    return uiFont (juce::jmin (14.0f, (float) b.getHeight() * 0.52f));
}

void EtherealLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (6, 1, box.getWidth() - 26, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

//==============================================================================
void EtherealLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (colours::bg2);
    g.setColour (colours::outlineHi);
    g.drawRect (0, 0, w, h, 1);
}

juce::Font EtherealLookAndFeel::getPopupMenuFont() { return uiFont (14.0f); }

void EtherealLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                             bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                                             const juce::String& shortcutKeyText, const juce::Drawable* icon, const juce::Colour* textColour)
{
    if (isSeparator)
    {
        g.setColour (colours::outline);
        g.fillRect (area.reduced (8, 0).withHeight (1).withY (area.getCentreY()));
        return;
    }

    auto r = area.reduced (3, 1);
    if (isHighlighted && isActive)
    {
        g.setColour (colours::accent.withAlpha (0.12f));
        g.fillRoundedRectangle (r.toFloat(), 4.0f);
    }

    juce::Colour c = textColour != nullptr ? *textColour : colours::text;
    if (isHighlighted && isActive) c = colours::accent;
    if (! isActive) c = colours::textFaint;

    auto textArea = r.reduced (10, 0).withTrimmedLeft (16);
    if (isTicked)
    {
        g.setColour (colours::accent);
        g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre ({ (float) r.getX() + 12.0f, (float) r.getCentreY() }));
    }
    if (icon != nullptr)
        icon->drawWithin (g, juce::Rectangle<float> ((float) r.getX() + 4.0f, (float) r.getY() + 2.0f, 16.0f, (float) r.getHeight() - 4.0f),
                          juce::RectanglePlacement::centred, 1.0f);

    g.setColour (c);
    g.setFont (getPopupMenuFont());
    g.drawFittedText (text, textArea, juce::Justification::centredLeft, 1);

    if (shortcutKeyText.isNotEmpty())
    {
        g.setColour (colours::textFaint);
        g.setFont (uiFont (12.5f));
        g.drawText (shortcutKeyText, textArea, juce::Justification::centredRight);
    }
    if (hasSubMenu)
    {
        juce::Path p;
        const float x = (float) r.getRight() - 10.0f, y = (float) r.getCentreY();
        p.startNewSubPath (x - 2.0f, y - 4.0f); p.lineTo (x + 2.0f, y); p.lineTo (x - 2.0f, y + 4.0f);
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (1.4f));
    }
}

void EtherealLookAndFeel::drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& name)
{
    g.setColour (colours::textFaint);
    g.setFont (uiFont (11.5f, true));
    g.drawFittedText (name.toUpperCase(), area.reduced (14, 0), juce::Justification::bottomLeft, 1);
}

void EtherealLookAndFeel::drawMenuBarBackground (juce::Graphics& g, int w, int h, bool, juce::MenuBarComponent&)
{
    g.fillAll (colours::bg0);
    g.setColour (colours::outline);
    g.fillRect (0, h - 1, w, 1);
}

juce::Font EtherealLookAndFeel::getMenuBarFont (juce::MenuBarComponent&, int, const juce::String&) { return uiFont (13.5f); }

void EtherealLookAndFeel::drawMenuBarItem (juce::Graphics& g, int w, int h, int, const juce::String& text,
                                           bool over, bool open, bool, juce::MenuBarComponent& bar)
{
    if (over || open)
    {
        g.setColour (colours::bg3);
        g.fillRoundedRectangle (juce::Rectangle<float> (0.0f, 3.0f, (float) w, (float) h - 6.0f), 4.0f);
    }
    g.setColour (open ? colours::accent : (over ? colours::text : colours::textDim));
    g.setFont (getMenuBarFont (bar, 0, text));
    g.drawFittedText (text, 0, 0, w, h, juce::Justification::centred, 1);
}

//==============================================================================
void EtherealLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                                         int thumbStart, int thumbSize, bool over, bool down)
{
    juce::Rectangle<float> thumb;
    if (vertical) thumb = { (float) x + 2.0f, (float) thumbStart, (float) w - 4.0f, (float) thumbSize };
    else          thumb = { (float) thumbStart, (float) y + 2.0f, (float) thumbSize, (float) h - 4.0f };
    g.setColour (down ? colours::accent.withAlpha (0.6f) : (over ? colours::outlineHi.brighter (0.3f) : colours::outlineHi));
    g.fillRoundedRectangle (thumb, juce::jmin (thumb.getWidth(), thumb.getHeight()) * 0.5f);
}

//==============================================================================
namespace
{
    class TitleBarButton : public juce::Button
    {
    public:
        explicit TitleBarButton (int t) : juce::Button ("tb"), type (t) {}
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            auto r = getLocalBounds().toFloat();
            if (over || down)
            {
                g.setColour (type == juce::DocumentWindow::closeButton ? colours::record.withAlpha (down ? 0.9f : 0.75f)
                                                                       : colours::bg4);
                g.fillRect (r);
            }
            g.setColour (over && type == juce::DocumentWindow::closeButton ? juce::Colours::white : colours::textDim.brighter (over ? 0.4f : 0.0f));
            const auto c = r.getCentre();
            const float s = 5.0f;
            juce::Path p;
            if (type == juce::DocumentWindow::closeButton)
            {
                p.startNewSubPath (c.x - s, c.y - s); p.lineTo (c.x + s, c.y + s);
                p.startNewSubPath (c.x + s, c.y - s); p.lineTo (c.x - s, c.y + s);
            }
            else if (type == juce::DocumentWindow::minimiseButton)
            {
                p.startNewSubPath (c.x - s, c.y); p.lineTo (c.x + s, c.y);
            }
            else
                p.addRectangle (c.x - s, c.y - s, s * 2.0f, s * 2.0f);
            g.strokePath (p, juce::PathStrokeType (1.1f));
        }
    private:
        int type;
    };
}

juce::Button* EtherealLookAndFeel::createDocumentWindowButton (int buttonType)
{
    return new TitleBarButton (buttonType);
}

void EtherealLookAndFeel::positionDocumentWindowButtons (juce::DocumentWindow&, int titleBarX, int titleBarY, int titleBarW, int titleBarH,
                                                         juce::Button* minimise, juce::Button* maximise, juce::Button* close, bool)
{
    const int bw = 46;
    int x = titleBarX + titleBarW - bw;
    for (auto* b : { close, maximise, minimise })
        if (b != nullptr)
        {
            b->setBounds (x, titleBarY, bw, titleBarH);
            x -= bw;
        }
}

void EtherealLookAndFeel::drawDocumentWindowTitleBar (juce::DocumentWindow& window, juce::Graphics& g, int w, int h,
                                                      int, int, const juce::Image*, bool)
{
    g.fillAll (colours::bg0);
    g.setColour (colours::outline);
    g.fillRect (0, h - 1, w, 1);

    auto markArea = juce::Rectangle<float> (10.0f, 5.0f, (float) h - 10.0f, (float) h - 10.0f);
    Logo::drawMark (g, markArea, true);

    g.setColour (window.isActiveWindow() ? colours::textDim : colours::textFaint);
    g.setFont (uiFont (13.0f));
    g.drawText (window.getName(), juce::Rectangle<int> ((int) markArea.getRight() + 10, 0, w - 300, h), juce::Justification::centredLeft, true);
}

//==============================================================================
void EtherealLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h)
{
    auto r = juce::Rectangle<int> (w, h).toFloat();
    g.setColour (colours::bg2);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (colours::outlineHi);
    g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    g.setColour (colours::text);
    g.setFont (uiFont (13.0f));
    g.drawFittedText (text, juce::Rectangle<int> (w, h).reduced (10, 4), juce::Justification::centredLeft, 4);
}

juce::Rectangle<int> EtherealLookAndFeel::getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos, juce::Rectangle<int> parentArea)
{
    const auto f = uiFont (13.0f);
    juce::GlyphArrangement ga;
    ga.addLineOfText (f, tipText, 0.0f, 0.0f);
    const int w = juce::jmin (420, (int) std::ceil (ga.getBoundingBox (0, -1, true).getWidth()) + 24);
    const int lines = 1 + (int) (ga.getBoundingBox (0, -1, true).getWidth() / 400.0f);
    const int h = 10 + lines * 18;
    return juce::Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
                                 screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6) : screenPos.y + 6, w, h)
        .constrainedWithin (parentArea);
}

void EtherealLookAndFeel::drawProgressBar (juce::Graphics& g, juce::ProgressBar&, int w, int h, double progress, const juce::String& text)
{
    auto r = juce::Rectangle<int> (w, h).toFloat();
    g.setColour (colours::bg3);
    g.fillRoundedRectangle (r, h * 0.5f);
    if (progress >= 0.0 && progress <= 1.0)
    {
        auto f = r.withWidth (juce::jmax ((float) h, (float) (r.getWidth() * progress)));
        g.setColour (colours::accent.withAlpha (0.2f));
        g.fillRoundedRectangle (f.expanded (1.5f), h * 0.5f + 1.5f);
        g.setColour (colours::accent);
        g.fillRoundedRectangle (f, h * 0.5f);
    }
    else
    {
        const double t = juce::Time::getMillisecondCounterHiRes() * 0.001;
        const float x = (float) std::fmod (t * 0.6, 1.4) - 0.2f;
        g.setColour (colours::accent);
        g.fillRoundedRectangle (r.withX (r.getX() + x * r.getWidth()).withWidth (r.getWidth() * 0.2f).getIntersection (r), h * 0.5f);
    }
    if (text.isNotEmpty())
    {
        g.setColour (colours::text);
        g.setFont (uiFont (12.0f, true));
        g.drawText (text, r, juce::Justification::centred);
    }
}

void EtherealLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor&)
{
    g.setColour (colours::bg3);
    g.fillRoundedRectangle (juce::Rectangle<int> (w, h).toFloat(), 5.0f);
}

void EtherealLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& te)
{
    g.setColour (te.hasKeyboardFocus (true) ? colours::accent.withAlpha (0.6f) : colours::outline);
    g.drawRoundedRectangle (juce::Rectangle<int> (w, h).toFloat().reduced (0.5f), 5.0f, 1.0f);
}

void EtherealLookAndFeel::drawGroupComponentOutline (juce::Graphics& g, int w, int h, const juce::String& text,
                                                     const juce::Justification&, juce::GroupComponent&)
{
    auto r = juce::Rectangle<int> (w, h).toFloat().withTrimmedTop (10.0f).reduced (0.5f);
    g.setColour (colours::outline);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    if (text.isNotEmpty())
    {
        const auto f = uiFont (11.5f, true);
        g.setFont (f);
        juce::GlyphArrangement ga; ga.addLineOfText (f, text.toUpperCase(), 0, 0);
        const float tw = ga.getBoundingBox (0, -1, true).getWidth() + 12.0f;
        g.setColour (colours::bg1);
        g.fillRect (12.0f, 0.0f, tw, 20.0f);
        g.setColour (colours::textDim);
        g.drawText (text.toUpperCase(), juce::Rectangle<float> (18.0f, 0.0f, tw, 20.0f), juce::Justification::centredLeft);
    }
}


//==============================================================================
void EtherealLookAndFeel::drawAlertBox (juce::Graphics& g, juce::AlertWindow& alert,
                                        const juce::Rectangle<int>& textArea, juce::TextLayout& layout)
{
    auto bounds = alert.getLocalBounds().toFloat();
    g.setColour (colours::bg1);
    g.fillRect (bounds);
    g.setColour (colours::outlineHi);
    g.drawRect (bounds, 1.0f);

    juce::Colour accentCol = colours::accent;
    juce::String glyph;
    switch (alert.getAlertType())
    {
        case juce::MessageBoxIconType::WarningIcon:  accentCol = colours::warning; glyph = "!"; break;
        case juce::MessageBoxIconType::QuestionIcon: accentCol = colours::cyan;    glyph = "?"; break;
        case juce::MessageBoxIconType::InfoIcon:     accentCol = colours::accent;  glyph = "i"; break;
        case juce::MessageBoxIconType::NoIcon:       break;
    }

    // thin neon line along the top
    g.setColour (accentCol.withAlpha (0.18f));
    g.fillRect (bounds.withHeight (4.0f));
    g.setColour (accentCol);
    g.fillRect (bounds.withHeight (2.0f));

    if (glyph.isNotEmpty())
    {
        auto icon = juce::Rectangle<float> (bounds.getRight() - 46.0f, 16.0f, 28.0f, 28.0f);
        g.setColour (accentCol.withAlpha (0.12f));
        g.fillEllipse (icon);
        g.setColour (accentCol);
        g.drawEllipse (icon.reduced (0.75f), 1.5f);
        g.setFont (uiFont (16.0f, true));
        g.drawText (glyph, icon, juce::Justification::centred);
    }

    g.setColour (colours::text);
    layout.draw (g, juce::Rectangle<int> (textArea.getX(), textArea.getY(), textArea.getWidth(), alert.getHeight() - textArea.getY()).toFloat());
}

} // namespace ethereal

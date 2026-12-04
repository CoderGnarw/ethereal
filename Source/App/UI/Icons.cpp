#include "EditorState.h"

namespace ethereal
{

juce::String formatTime (double seconds, bool withMillis)
{
    const bool neg = seconds < 0.0;
    seconds = std::abs (seconds);
    const int mins = (int) (seconds / 60.0);
    const double secs = seconds - mins * 60.0;
    juce::String s = (neg ? "-" : "") + juce::String (mins).paddedLeft ('0', 2) + ":";
    if (withMillis)
    {
        const int whole = (int) secs;
        const int ms = (int) ((secs - whole) * 1000.0);
        s << juce::String (whole).paddedLeft ('0', 2) << "." << juce::String (ms).paddedLeft ('0', 3);
    }
    else
        s << juce::String ((int) secs).paddedLeft ('0', 2);
    return s;
}

// All icons are drawn on a 24 x 24 grid; strokes are applied by the caller.
juce::Path makeIcon (Icon icon)
{
    juce::Path p;
    switch (icon)
    {
        case Icon::Play:   p.addTriangle (8, 5, 8, 19, 19, 12); break;
        case Icon::Pause:  p.addRoundedRectangle (7, 5, 3.5f, 14, 1); p.addRoundedRectangle (13.5f, 5, 3.5f, 14, 1); break;
        case Icon::Stop:   p.addRoundedRectangle (6.5f, 6.5f, 11, 11, 1.5f); break;
        case Icon::Record: p.addEllipse (6, 6, 12, 12); break;
        case Icon::Home:
            p.addRectangle (5, 6, 2, 12);
            p.addTriangle (19, 6, 19, 18, 9, 12);
            break;
        case Icon::Loop:
            p.startNewSubPath (6, 10); p.lineTo (6, 8.5f); p.quadraticTo (6, 6, 8.5f, 6); p.lineTo (17, 6);
            p.startNewSubPath (15, 3.5f); p.lineTo (17.5f, 6); p.lineTo (15, 8.5f);
            p.startNewSubPath (18, 14); p.lineTo (18, 15.5f); p.quadraticTo (18, 18, 15.5f, 18); p.lineTo (7, 18);
            p.startNewSubPath (9, 15.5f); p.lineTo (6.5f, 18); p.lineTo (9, 20.5f);
            break;
        case Icon::Metronome:
            p.startNewSubPath (9, 4); p.lineTo (15, 4); p.lineTo (18.5f, 20); p.lineTo (5.5f, 20); p.closeSubPath();
            p.startNewSubPath (12, 16); p.lineTo (17, 7);
            p.startNewSubPath (7, 16); p.lineTo (17, 16);
            break;
        case Icon::Monitor:  // headphones
            p.startNewSubPath (5, 15); p.lineTo (5, 12); p.cubicTo (5, 3, 19, 3, 19, 12); p.lineTo (19, 15);
            p.addRoundedRectangle (4, 13.5f, 4, 6.5f, 1.5f);
            p.addRoundedRectangle (16, 13.5f, 4, 6.5f, 1.5f);
            break;
        case Icon::Mic:
            p.addRoundedRectangle (9, 3.5f, 6, 11, 3);
            p.startNewSubPath (6, 11.5f); p.cubicTo (6, 19, 18, 19, 18, 11.5f);
            p.startNewSubPath (12, 17.5f); p.lineTo (12, 21);
            break;
        case Icon::Snap:  // magnet
            p.startNewSubPath (6, 5); p.lineTo (6, 12); p.cubicTo (6, 20, 18, 20, 18, 12); p.lineTo (18, 5);
            p.startNewSubPath (10, 5); p.lineTo (10, 12); p.cubicTo (10, 15, 14, 15, 14, 12); p.lineTo (14, 5);
            break;
        case Icon::Scissors:
            p.addEllipse (4, 14, 5, 5); p.addEllipse (15, 14, 5, 5);
            p.startNewSubPath (8.5f, 14.5f); p.lineTo (17, 4);
            p.startNewSubPath (15.5f, 14.5f); p.lineTo (7, 4);
            break;
        case Icon::Trash:
            p.startNewSubPath (4.5f, 6.5f); p.lineTo (19.5f, 6.5f);
            p.startNewSubPath (9.5f, 6.5f); p.lineTo (9.5f, 4); p.lineTo (14.5f, 4); p.lineTo (14.5f, 6.5f);
            p.startNewSubPath (6.5f, 6.5f); p.lineTo (7.5f, 20); p.lineTo (16.5f, 20); p.lineTo (17.5f, 6.5f);
            p.startNewSubPath (10.5f, 10); p.lineTo (10.5f, 16.5f);
            p.startNewSubPath (13.5f, 10); p.lineTo (13.5f, 16.5f);
            break;
        case Icon::Undo:
            p.startNewSubPath (9, 5); p.lineTo (5, 9); p.lineTo (9, 13);
            p.startNewSubPath (5, 9); p.lineTo (14, 9); p.cubicTo (20, 9, 20, 19, 14, 19); p.lineTo (9, 19);
            break;
        case Icon::Redo:
            p.startNewSubPath (15, 5); p.lineTo (19, 9); p.lineTo (15, 13);
            p.startNewSubPath (19, 9); p.lineTo (10, 9); p.cubicTo (4, 9, 4, 19, 10, 19); p.lineTo (15, 19);
            break;
        case Icon::Sparkle:
            p.startNewSubPath (11, 3); p.quadraticTo (11.8f, 10.2f, 19, 11); p.quadraticTo (11.8f, 11.8f, 11, 19);
            p.quadraticTo (10.2f, 11.8f, 3, 11); p.quadraticTo (10.2f, 10.2f, 11, 3); p.closeSubPath();
            p.startNewSubPath (18, 15); p.quadraticTo (18.3f, 17.7f, 21, 18); p.quadraticTo (18.3f, 18.3f, 18, 21);
            p.quadraticTo (17.7f, 18.3f, 15, 18); p.quadraticTo (17.7f, 17.7f, 18, 15); p.closeSubPath();
            break;
        case Icon::Wave:
            p.startNewSubPath (3, 12); p.lineTo (5, 12); p.lineTo (7, 7); p.lineTo (9, 17); p.lineTo (11, 4);
            p.lineTo (13, 20); p.lineTo (15, 8); p.lineTo (17, 15); p.lineTo (19, 12); p.lineTo (21, 12);
            break;
        case Icon::Plus:
            p.startNewSubPath (12, 5); p.lineTo (12, 19);
            p.startNewSubPath (5, 12); p.lineTo (19, 12);
            break;
        case Icon::Import:
            p.startNewSubPath (12, 3.5f); p.lineTo (12, 14.5f);
            p.startNewSubPath (7.5f, 10); p.lineTo (12, 14.5f); p.lineTo (16.5f, 10);
            p.startNewSubPath (4.5f, 15); p.lineTo (4.5f, 19.5f); p.lineTo (19.5f, 19.5f); p.lineTo (19.5f, 15);
            break;
        case Icon::Export:
            p.startNewSubPath (12, 14.5f); p.lineTo (12, 3.5f);
            p.startNewSubPath (7.5f, 8); p.lineTo (12, 3.5f); p.lineTo (16.5f, 8);
            p.startNewSubPath (4.5f, 15); p.lineTo (4.5f, 19.5f); p.lineTo (19.5f, 19.5f); p.lineTo (19.5f, 15);
            break;
        case Icon::Save:
            p.startNewSubPath (5, 4.5f); p.lineTo (16, 4.5f); p.lineTo (19.5f, 8); p.lineTo (19.5f, 19.5f); p.lineTo (4.5f, 19.5f); p.lineTo (4.5f, 4.5f);
            p.startNewSubPath (8, 4.5f); p.lineTo (8, 9); p.lineTo (15, 9); p.lineTo (15, 4.5f);
            p.addRoundedRectangle (8, 13, 8, 6.5f, 1);
            break;
        case Icon::Open:
        case Icon::Folder:
            p.startNewSubPath (3.5f, 6); p.lineTo (9, 6); p.lineTo (11, 8); p.lineTo (20.5f, 8); p.lineTo (20.5f, 19); p.lineTo (3.5f, 19); p.closeSubPath();
            break;
        case Icon::Settings:
        {
            const juce::Point<float> c (12, 12);
            for (int i = 0; i < 8; ++i)
            {
                const float a = (float) i * juce::MathConstants<float>::twoPi / 8.0f;
                p.startNewSubPath (c.getPointOnCircumference (6.5f, a));
                p.lineTo (c.getPointOnCircumference (9.5f, a));
            }
            p.addEllipse (6.5f, 6.5f, 11, 11);
            p.addEllipse (10, 10, 4, 4);
            break;
        }
        case Icon::ZoomIn:
            p.addEllipse (4, 4, 12, 12); p.startNewSubPath (14.5f, 14.5f); p.lineTo (20, 20);
            p.startNewSubPath (10, 7); p.lineTo (10, 13); p.startNewSubPath (7, 10); p.lineTo (13, 10);
            break;
        case Icon::ZoomOut:
            p.addEllipse (4, 4, 12, 12); p.startNewSubPath (14.5f, 14.5f); p.lineTo (20, 20);
            p.startNewSubPath (7, 10); p.lineTo (13, 10);
            break;
        case Icon::ZoomFit:
            p.startNewSubPath (4, 9); p.lineTo (4, 4); p.lineTo (9, 4);
            p.startNewSubPath (15, 4); p.lineTo (20, 4); p.lineTo (20, 9);
            p.startNewSubPath (20, 15); p.lineTo (20, 20); p.lineTo (15, 20);
            p.startNewSubPath (9, 20); p.lineTo (4, 20); p.lineTo (4, 15);
            break;
        case Icon::Power:
            p.addCentredArc (12, 13, 7, 7, 0, juce::degreesToRadians (35.0f), juce::degreesToRadians (325.0f), true);
            p.startNewSubPath (12, 4); p.lineTo (12, 12);
            break;
        case Icon::Close:
            p.startNewSubPath (7, 7); p.lineTo (17, 17);
            p.startNewSubPath (17, 7); p.lineTo (7, 17);
            break;
        case Icon::Automation:
            p.startNewSubPath (3, 17); p.lineTo (8, 17); p.lineTo (13, 7); p.lineTo (21, 7);
            p.addEllipse (6.5f, 15.5f, 3, 3); p.addEllipse (11.5f, 5.5f, 3, 3);
            break;
        case Icon::Normalize:
            p.startNewSubPath (4, 4); p.lineTo (20, 4);
            p.startNewSubPath (4, 20); p.lineTo (20, 20);
            p.startNewSubPath (8, 12); p.lineTo (8, 7); p.startNewSubPath (12, 12); p.lineTo (12, 6);
            p.startNewSubPath (16, 12); p.lineTo (16, 7); p.startNewSubPath (8, 12); p.lineTo (8, 17);
            p.startNewSubPath (12, 12); p.lineTo (12, 18); p.startNewSubPath (16, 12); p.lineTo (16, 17);
            break;
        case Icon::Spectral:
            for (int i = 0; i < 6; ++i)
            {
                const float x = 4.0f + (float) i * 3.2f;
                const float h = 4.0f + std::abs (std::sin ((float) i * 1.3f)) * 10.0f;
                p.startNewSubPath (x, 20); p.lineTo (x, 20 - h);
            }
            break;
        case Icon::Fx:
            p.startNewSubPath (5, 5); p.lineTo (5, 19);
            p.startNewSubPath (5, 5); p.lineTo (11, 5);
            p.startNewSubPath (5, 12); p.lineTo (10, 12);
            p.startNewSubPath (13, 9); p.lineTo (20, 19);
            p.startNewSubPath (20, 9); p.lineTo (13, 19);
            break;
        case Icon::Plugin:
            p.addRoundedRectangle (5, 8, 14, 11, 2);
            p.startNewSubPath (9, 8); p.lineTo (9, 4);
            p.startNewSubPath (15, 8); p.lineTo (15, 4);
            break;
    }
    return p;
}

static bool isFilledIcon (Icon i)
{
    return i == Icon::Play || i == Icon::Pause || i == Icon::Stop || i == Icon::Record || i == Icon::Sparkle;
}

IconButton::IconButton (const juce::String& name, Icon i, const juce::String& t) : juce::Button (name), icon (i), text (t)
{
    setTooltip (name);
}

int IconButton::getIdealWidth (int height) const
{
    if (text.isEmpty()) return height;
    juce::GlyphArrangement ga;
    ga.addLineOfText (uiFont (13.5f, true), text, 0, 0);
    const float iconSize = juce::jmin ((float) height - 12.0f, 20.0f);
    return (int) std::ceil (10.0f + iconSize + 7.0f + ga.getBoundingBox (0, -1, true).getWidth() + 14.0f);
}

void IconButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    getLookAndFeel().drawButtonBackground (g, *this, colours::bg3, over, down);

    const bool on = getToggleState();
    const bool primary = (bool) getProperties().getWithDefault ("primary", false);
    juce::Colour c = hasIconColour ? iconColour : colours::text.withAlpha (over ? 1.0f : 0.82f);
    if (on) c = onColour;
    if (primary) c = colours::bg0;
    if (! isEnabled()) c = colours::textFaint;

    auto r = getLocalBounds().toFloat();
    const float iconSize = juce::jmin (r.getHeight() - 12.0f, 20.0f);
    juce::Rectangle<float> iconArea;
    if (text.isEmpty())
        iconArea = r.withSizeKeepingCentre (iconSize, iconSize);
    else
        iconArea = juce::Rectangle<float> (r.getX() + 10.0f, r.getCentreY() - iconSize * 0.5f, iconSize, iconSize);

    auto path = makeIcon (icon);
    path.applyTransform (juce::AffineTransform::scale (iconSize / 24.0f).translated (iconArea.getX(), iconArea.getY()));
    g.setColour (c);
    if (isFilledIcon (icon))
        g.fillPath (path);
    else
        g.strokePath (path, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (text.isNotEmpty())
    {
        g.setFont (uiFont (13.5f, true));
        g.drawText (text, r.withTrimmedLeft (iconArea.getRight() - r.getX() + 7.0f).withTrimmedRight (8.0f), juce::Justification::centredLeft, true);
    }
}

} // namespace ethereal

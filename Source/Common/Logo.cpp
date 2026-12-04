#include "Logo.h"
#include "LogoPaths.h"
#include "EtherealLookAndFeel.h"

namespace ethereal
{

namespace
{
    struct LogoPaths
    {
        juce::Path ring, wave, wordmark;
        LogoPaths()
        {
            ring     = juce::Drawable::parseSVGPath (logo::ringPath);
            wave     = juce::Drawable::parseSVGPath (logo::wavePath);
            wordmark = juce::Drawable::parseSVGPath (logo::wordmarkPath);
        }
    };

    const LogoPaths& paths()
    {
        static LogoPaths p;
        return p;
    }
}

void Logo::drawMark (juce::Graphics& g, juce::Rectangle<float> area, bool glow, float strokeScale)
{
    const auto& p = paths();
    const float size = juce::jmin (area.getWidth(), area.getHeight());
    const float scale = size / 256.0f;
    const auto t = juce::AffineTransform::scale (scale).translated (area.getCentreX() - 128.0f * scale,
                                                                    area.getCentreY() - 128.0f * scale);
    auto ring = p.ring;  ring.applyTransform (t);
    auto wave = p.wave;  wave.applyTransform (t);
    const float stroke = juce::jmax (1.2f, 7.0f * scale * strokeScale);

    if (glow)
        strokeWithGlow (g, ring, colours::accent, stroke, size > 40.0f ? 1.0f : 0.6f);
    else
    {
        g.setColour (colours::accent);
        g.strokePath (ring, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // wave fades out to the right
    const auto wb = wave.getBounds();
    juce::ColourGradient grad (colours::accent, wb.getX(), 0.0f, colours::accent.withAlpha (0.0f), wb.getRight(), 0.0f, false);
    grad.addColour (0.5, colours::accent);
    if (glow)
    {
        juce::ColourGradient glowGrad (colours::accent.withAlpha (0.18f), wb.getX(), 0.0f, colours::accent.withAlpha (0.0f), wb.getRight(), 0.0f, false);
        glowGrad.addColour (0.5, colours::accent.withAlpha (0.18f));
        g.setGradientFill (glowGrad);
        g.strokePath (wave, juce::PathStrokeType (stroke + 6.0f * scale * 2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setGradientFill (grad);
    g.strokePath (wave, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

namespace
{
    /** Returns the first `fraction` (by arc length) of a path. */
    juce::Path partialPath (const juce::Path& src, float fraction)
    {
        if (fraction >= 1.0f) return src;
        juce::Path out;
        if (fraction <= 0.0f) return out;

        const float target = src.getLength() * fraction;
        float done = 0.0f;
        juce::Point<float> last;
        bool started = false;

        juce::PathFlatteningIterator it (src, {}, 0.25f);
        while (it.next())
        {
            const juce::Point<float> a (it.x1, it.y1), b (it.x2, it.y2);
            if (! started || a.getDistanceFrom (last) > 0.01f)
            {
                out.startNewSubPath (a);
                started = true;
            }
            const float len = a.getDistanceFrom (b);
            if (done + len >= target)
            {
                const float k = len > 0.0f ? (target - done) / len : 0.0f;
                out.lineTo (a + (b - a) * k);
                break;
            }
            out.lineTo (b);
            done += len;
            last = b;
        }
        return out;
    }
}

void Logo::drawMarkAnimated (juce::Graphics& g, juce::Rectangle<float> area,
                             float ringProgress, float waveProgress, float bloom)
{
    const auto& p = paths();
    const float size = juce::jmin (area.getWidth(), area.getHeight());
    const float scale = size / 256.0f;
    const auto t = juce::AffineTransform::scale (scale).translated (area.getCentreX() - 128.0f * scale,
                                                                    area.getCentreY() - 128.0f * scale);
    auto ring = p.ring;  ring.applyTransform (t);
    auto wave = p.wave;  wave.applyTransform (t);
    const float stroke = juce::jmax (1.2f, 7.0f * scale);
    const auto rounded = [] (float w) { return juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); };

    // ring: drawn around from the top gap, with a bright "pen tip" while it travels
    const auto ringPart = partialPath (ring, ringProgress);
    strokeWithGlow (g, ringPart, colours::accent, stroke, 1.0f + bloom * 1.6f);
    if (ringProgress > 0.0f && ringProgress < 1.0f)
    {
        const auto tip = ringPart.getCurrentPosition();
        g.setColour (colours::accent.withAlpha (0.35f));
        g.fillEllipse (juce::Rectangle<float> (stroke * 4.0f, stroke * 4.0f).withCentre (tip));
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.fillEllipse (juce::Rectangle<float> (stroke * 1.2f, stroke * 1.2f).withCentre (tip));
    }

    // voice line: traced left -> right, fading out like the static mark
    if (waveProgress > 0.0f)
    {
        const auto wavePart = partialPath (wave, waveProgress);
        const auto wb = wave.getBounds();
        juce::ColourGradient glowGrad (colours::accent.withAlpha (0.18f * (1.0f + bloom)), wb.getX(), 0.0f,
                                       colours::accent.withAlpha (0.0f), wb.getRight(), 0.0f, false);
        glowGrad.addColour (0.5, colours::accent.withAlpha (juce::jmin (1.0f, 0.18f * (1.0f + bloom))));
        g.setGradientFill (glowGrad);
        g.strokePath (wavePart, rounded (stroke + 12.0f * scale));

        juce::ColourGradient grad (colours::accent, wb.getX(), 0.0f, colours::accent.withAlpha (0.0f), wb.getRight(), 0.0f, false);
        grad.addColour (0.5, colours::accent);
        g.setGradientFill (grad);
        g.strokePath (wavePart, rounded (stroke));
    }
}

void Logo::drawWordmark (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour, float strokeWidth)
{
    const auto& p = paths();
    const float pad = 2.0f;
    const float sx = (area.getWidth() - pad * 2.0f) / logo::wordmarkWidth;
    const float sy = (area.getHeight() - pad * 2.0f) / logo::wordmarkHeight;
    const float scale = juce::jmin (sx, sy);
    const float h = logo::wordmarkHeight * scale;
    auto wm = p.wordmark;
    wm.applyTransform (juce::AffineTransform::scale (scale).translated (area.getX() + pad, area.getCentreY() - h * 0.5f));
    g.setColour (colour);
    const float sw = strokeWidth > 0.0f ? strokeWidth : juce::jmax (1.0f, 3.2f * scale);
    g.strokePath (wm, juce::PathStrokeType (sw, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
}

void Logo::drawLockup (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour textColour)
{
    const float h = area.getHeight();
    auto markArea = area.removeFromLeft (h);
    drawMark (g, markArea, true);
    area.removeFromLeft (h * 0.28f);
    drawWordmark (g, area.withSizeKeepingCentre (area.getWidth(), h * 0.36f), textColour);
}

void LogoComponent::paint (juce::Graphics& g)
{
    if (style == Style::Mark)
        Logo::drawMark (g, getLocalBounds().toFloat(), true);
    else
        Logo::drawLockup (g, getLocalBounds().toFloat(), colours::text);
}

} // namespace ethereal

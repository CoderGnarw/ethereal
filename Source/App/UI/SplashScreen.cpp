#include "SplashScreen.h"
#include "Common/Logo.h"
#include "Common/EtherealLookAndFeel.h"
#include "EtherealAssets.h"

namespace ethereal
{

namespace
{
    float clamp01 (double x)        { return (float) juce::jlimit (0.0, 1.0, x); }
    float smooth (double x)         { const float v = clamp01 (x); return v * v * (3.0f - 2.0f * v); }
    float easeOutCubic (double x)   { const float v = 1.0f - clamp01 (x); return 1.0f - v * v * v; }
    float easeInOutCubic (double x)
    {
        const float v = clamp01 (x);
        return v < 0.5f ? 4.0f * v * v * v : 1.0f - std::pow (-2.0f * v + 2.0f, 3.0f) * 0.5f;
    }
}

SplashScreen::SplashScreen()
{
    setOpaque (false);
    setWantsKeyboardFocus (true);

    const int panelW = 560, panelH = 360;
    auto area = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
    setBounds (juce::Rectangle<int> (panelW + shadow * 2, panelH + shadow * 2).withCentre (area.getCentre()));

    addToDesktop (juce::ComponentPeer::windowIsSemiTransparent | juce::ComponentPeer::windowAppearsOnTaskbar);
    if (auto* peer = getPeer())
    {
        peer->setTitle ("Ethereal");
        auto icon = juce::ImageCache::getFromMemory (EtherealAssets::ethereal_icon_1024_png, EtherealAssets::ethereal_icon_1024_pngSize);
        if (icon.isValid()) peer->setIcon (icon);
    }
    setAlwaysOnTop (true);
    setVisible (true);
    toFront (true);

    startMs = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (60);
}

SplashScreen::~SplashScreen()
{
    stopTimer();
}

double SplashScreen::elapsed() const
{
    return (juce::Time::getMillisecondCounterHiRes() - startMs) * 0.001;
}

void SplashScreen::loaded()
{
    loadedAt = elapsed();
    phase = Phase::Loaded;
    status = "Ready";
}

void SplashScreen::skip()
{
    skipRequested = true;
}

void SplashScreen::mouseUp (const juce::MouseEvent&) { skip(); }

bool SplashScreen::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey || k == juce::KeyPress::spaceKey || k == juce::KeyPress::returnKey)
    {
        skip();
        return true;
    }
    return false;
}

void SplashScreen::startFadeOut()
{
    phase = Phase::FadingOut;
    fadeStart = elapsed();
    if (onReveal) onReveal();
    toFront (false);          // keep the splash above the freshly shown main window while it fades
}

void SplashScreen::timerCallback()
{
    const double t = elapsed();

    switch (phase)
    {
        case Phase::Intro:
            if (t >= loadAt || skipRequested)
            {
                // paint the "Loading" state first, then do the blocking work on the next tick
                status = "Loading audio engine";
                phase = Phase::AboutToLoad;
            }
            break;

        case Phase::AboutToLoad:
            phase = Phase::Loading;
            if (onLoad) onLoad();        // may block for a moment (device + UI construction)
            if (phase == Phase::Loading) // onLoad didn't report back -> assume done
                loaded();
            break;

        case Phase::Loading:
            break;

        case Phase::Loaded:
            if (skipRequested || (t >= minShow && t >= loadedAt + 0.25))
                startFadeOut();
            break;

        case Phase::FadingOut:
        {
            const double k = (t - fadeStart) / fadeTime;
            setAlpha (1.0f - smooth (k));
            if (k >= 1.0)
            {
                phase = Phase::Done;
                setVisible (false);
                stopTimer();
                if (onFinished) onFinished();
                return;
            }
            break;
        }

        case Phase::Done:
            return;
    }

    repaint();
}

void SplashScreen::paint (juce::Graphics& g)
{
    const double t = elapsed();
    const auto panel = getLocalBounds().toFloat().reduced ((float) shadow);
    const float corner = 14.0f;

    // ---- soft drop shadow (drawn into the transparent margin)
    for (int i = shadow; i > 0; i -= 2)
    {
        const float a = 0.022f * (1.0f - (float) i / (float) shadow);
        g.setColour (juce::Colours::black.withAlpha (a * 2.2f));
        g.fillRoundedRectangle (panel.expanded ((float) i * 0.8f).translated (0.0f, (float) i * 0.25f), corner + (float) i);
    }

    // ---- panel
    juce::Path panelPath;
    panelPath.addRoundedRectangle (panel, corner);
    g.setGradientFill (juce::ColourGradient (colours::bg1, panel.getCentreX(), panel.getY(),
                                             colours::bg0, panel.getCentreX(), panel.getBottom(), false));
    g.fillPath (panelPath);

    // ---- animation curves (time-based, so a busy message thread never desyncs it from the sound)
    const float ring  = easeOutCubic (t / 0.75);
    const float wave  = easeInOutCubic ((t - 0.45) / 0.38);
    const float bloomIn = smooth ((t - 0.72) / 0.10);
    const float bloom = bloomIn * (0.25f + 0.75f * (float) std::exp (-juce::jmax (0.0, t - 0.82) / 0.45))
                        + 0.06f * (float) std::sin (t * 2.4) * smooth ((t - 1.6) / 0.6);   // gentle "breathing" after
    const float word  = smooth ((t - 0.95) / 0.45);
    const float tag   = smooth ((t - 1.25) / 0.45);
    const float chrome = smooth ((t - 0.2) / 0.5);

    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (panelPath);

        // ambient neon haze behind the mark
        const auto markCentre = juce::Point<float> (panel.getCentreX(), panel.getY() + panel.getHeight() * 0.40f);
        const float haze = 0.05f + 0.10f * bloom;
        juce::ColourGradient glow (colours::accent.withAlpha (haze), markCentre.x, markCentre.y,
                                   colours::accent.withAlpha (0.0f), markCentre.x + 230.0f, markCentre.y, true);
        g.setGradientFill (glow);
        g.fillEllipse (juce::Rectangle<float> (460.0f, 460.0f).withCentre (markCentre));

        // fine top highlight line
        juce::ColourGradient hl (colours::accent.withAlpha (0.0f), panel.getX(), 0.0f, colours::accent.withAlpha (0.0f), panel.getRight(), 0.0f, false);
        hl.addColour (0.5, colours::accent.withAlpha (0.35f * chrome));
        g.setGradientFill (hl);
        g.fillRect (panel.getX() + 40.0f, panel.getY(), panel.getWidth() - 80.0f, 1.0f);

        // ---- the mark
        const float markSize = 150.0f;
        Logo::drawMarkAnimated (g, juce::Rectangle<float> (markSize, markSize).withCentre (markCentre), ring, wave, bloom);

        // ---- wordmark, rising slightly as it fades in
        const float wmW = 196.0f, wmH = wmW * 40.0f / 362.0f + 4.0f;
        auto wmArea = juce::Rectangle<float> (wmW, wmH).withCentre ({ panel.getCentreX(), markCentre.y + markSize * 0.5f + 34.0f + 8.0f * (1.0f - word) });
        if (word > 0.0f)
            Logo::drawWordmark (g, wmArea, colours::text.withAlpha (word), 2.2f);

        // ---- tagline
        if (tag > 0.0f)
        {
            g.setColour (colours::textDim.withAlpha (tag));
            g.setFont (uiFont (11.0f).withExtraKerningFactor (0.42f));
            g.drawText ("VOICE  STUDIO", wmArea.translated (0.0f, wmH + 6.0f).withHeight (16.0f).expanded (60.0f, 0.0f).toNearestInt(),
                        juce::Justification::centred, false);
        }

        // ---- footer: version (left), status (right), progress line (bottom edge)
        auto footer = panel.reduced (22.0f, 0.0f).removeFromBottom (40.0f);
        g.setFont (uiFont (11.5f));
        g.setColour (colours::textFaint.withAlpha (chrome));
        g.drawText ("v" + juce::JUCEApplication::getInstance()->getApplicationVersion() + "   \xc2\xb7   open source, AGPLv3",
                    footer.toNearestInt(), juce::Justification::centredLeft, false);

        const int dots = phase == Phase::Loaded || phase == Phase::FadingOut ? 0 : 1 + ((int) (t * 3.0) % 3);
        g.setColour ((phase == Phase::Loaded || phase == Phase::FadingOut ? colours::accent : colours::textDim).withAlpha (chrome));
        g.drawText (status + juce::String::repeatedString (".", dots), footer.toNearestInt(), juce::Justification::centredRight, false);

        // progress: indeterminate shimmer while starting/loading, fills when ready
        const auto bar = juce::Rectangle<float> (panel.getX(), panel.getBottom() - 2.0f, panel.getWidth(), 2.0f);
        g.setColour (colours::outline.withAlpha (chrome));
        g.fillRect (bar);
        if (phase == Phase::Loaded || phase == Phase::FadingOut)
        {
            const float k = smooth ((t - loadedAt) / 0.3);
            g.setColour (colours::accent.withAlpha (0.25f));
            g.fillRect (bar.withWidth (bar.getWidth() * k).expanded (0.0f, 2.0f));
            g.setColour (colours::accent);
            g.fillRect (bar.withWidth (bar.getWidth() * k));
        }
        else
        {
            const float w = bar.getWidth() * 0.28f;
            const float x = bar.getX() - w + (float) std::fmod (t * 0.55, 1.0) * (bar.getWidth() + w);
            juce::ColourGradient sweep (colours::accent.withAlpha (0.0f), x, 0.0f, colours::accent.withAlpha (0.0f), x + w, 0.0f, false);
            sweep.addColour (0.5, colours::accent.withAlpha (0.9f * chrome));
            g.setGradientFill (sweep);
            g.fillRect (bar);
        }
    }

    // ---- hairline border
    g.setColour (colours::outlineHi.withAlpha (0.7f));
    g.drawRoundedRectangle (panel.reduced (0.5f), corner, 1.0f);
}

} // namespace ethereal

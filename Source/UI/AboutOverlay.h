#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "NeostepLayout.h"
#include "NeostepLookAndFeel.h"

#if ! JUCE_MODULE_AVAILABLE_juce_gui_basics
    #error "AboutOverlay.h requires juce_gui_basics"
#endif

class AboutOverlay : public juce::Component
{
public:
    AboutOverlay (const NeostepLayout& layoutRef,
                  const NeostepLookAndFeel& lookAndFeelRef)
        : layout (layoutRef), lookAndFeel (lookAndFeelRef)
    {
        setInterceptsMouseClicks (true, true);
        setWantsKeyboardFocus (true);
    }

    void show()
    {
        setVisible (true);
        toFront (true);
        grabKeyboardFocus();
        repaint();
    }

    void hide()
    {
        setVisible (false);
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::escapeKey)
        {
            hide();
            return true;
        }
        return false;
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto card = getCardBounds();
        const auto closeBtn = getCloseButtonBounds (card);

        if (closeBtn.contains (e.position) || !card.contains (e.position))
        {
            hide();
            return;
        }

        const auto repoLink = getRepoLinkBounds (card);
        if (repoLink.contains (e.position))
        {
            juce::URL ("https://github.com/NetAndif/neostep-x1").launchInDefaultBrowser();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const int w = getWidth();
        const int h = getHeight();
        if (w <= 0 || h <= 0)
            return;

        const float sx = static_cast<float> (w) / NeostepLayout::baseWidth;

        // Abdunklung über den Editor
        g.fillAll (juce::Colour (0xb0090d14));

        const auto card = getCardBounds();
        const float radius = juce::jmax (8.0f, 14.0f * sx);

        // Karte
        g.setColour (juce::Colour (0xf2141a24));
        g.fillRoundedRectangle (card, radius);

        g.setColour (juce::Colour (0x3300d4ff));
        g.drawRoundedRectangle (card, radius, juce::jmax (1.0f, 1.5f * sx));

        // Close-Button [X]
        const auto closeBtn = getCloseButtonBounds (card);
        g.setColour (juce::Colour (0x22ffffff));
        g.fillRoundedRectangle (closeBtn, 6.0f * sx);
        g.setColour (juce::Colours::white);
        g.setFont (makeFont (closeFontBase, closeFontMin, sx));
        g.drawText ("X", closeBtn, juce::Justification::centred, false);

        // Inhalt
        auto inner = card.reduced (28.0f * sx, 24.0f * sx);

        g.setColour (juce::Colour (0xff00d4ff));
        g.setFont (makeFont (kickerFontBase, kickerFontMin, sx));
        g.drawText ("ABOUT", inner.removeFromTop (24.0f * sx), juce::Justification::left, false);

        // Plugin-Name + Version ("Neostep X1 v:1.0.0")
        const juce::String versionStr = getPluginVersionString();
        g.setColour (juce::Colours::white);
        g.setFont (makeFont (titleFontBase, titleFontMin, sx));
        g.drawText ("Neostep X1 v:" + versionStr,
                   inner.removeFromTop (46.0f * sx),
                   juce::Justification::left,
                   false);

        g.setColour (juce::Colour (0xbbe6edf3));
        g.setFont (makeFont (subtitleFontBase, subtitleFontMin, sx));
        g.drawText ("4-Track 32-Step MIDI Sequencer",
                   inner.removeFromTop (32.0f * sx),
                   juce::Justification::left,
                   false);

        inner.removeFromTop (12.0f * sx);

        g.setColour (juce::Colour (0x99e6edf3));
        g.setFont (makeFont (bodyFontBase, bodyFontMin, sx));
        g.drawFittedText ("Author: NetAndif",
                          inner.removeFromTop (34.0f * sx).toNearestInt(),
                          juce::Justification::topLeft, 2);

        g.setColour (juce::Colour (0x88e6edf3));
        g.setFont (makeFont (metaFontBase, metaFontMin, sx));
        g.drawText (juce::String ("Built with JUCE ") + juce::String (JUCE_MAJOR_VERSION) + "."
                                       + juce::String (JUCE_MINOR_VERSION) + "."
                                       + juce::String (JUCE_BUILDNUMBER) + "\n",
										inner.removeFromTop (28.0f * sx),
										juce::Justification::left,
										false);

        // Link unten
        const auto repoLink = getRepoLinkBounds (card);
        g.setColour (juce::Colour (0xff00d4ff));
        g.setFont (makeFont (linkFontBase, linkFontMin, sx));
        g.drawText ("https://github.com/NetAndif/neostep-x1", repoLink, juce::Justification::left, false);
    }

private:
    // Zentrale Schriftgrößen (Basis bei sx = 1.0f + Mindestgröße)
    static constexpr float closeFontBase    = 20.0f;
    static constexpr float closeFontMin     = 14.0f;

    static constexpr float kickerFontBase   = 20.0f;
    static constexpr float kickerFontMin    = 14.0f;

    static constexpr float titleFontBase    = 26.0f;
    static constexpr float titleFontMin     = 16.0f;

    static constexpr float subtitleFontBase = 20.0f;
    static constexpr float subtitleFontMin  = 14.0f;

    static constexpr float bodyFontBase     = 18.0f;
    static constexpr float bodyFontMin      = 14.0f;

    static constexpr float metaFontBase     = 16.0f;
    static constexpr float metaFontMin      = 12.0f;

    static constexpr float linkFontBase     = 18.0f;
    static constexpr float linkFontMin      = 14.0f;

    juce::Font makeFont (float baseSize, float minSize, float sx) const
    {
        return lookAndFeel.getRajdhaniFont (juce::jmax (minSize, baseSize * sx));
    }

    static juce::String getPluginVersionString()
    {
       #if defined (JucePlugin_VersionString)
        return JucePlugin_VersionString;
       #else
        return "0.0.0";
       #endif
    }

    juce::Rectangle<float> getCardBounds() const noexcept
    {
        const float w = static_cast<float> (getWidth());
        const float h = static_cast<float> (getHeight());
        const float cardW = juce::jmin (w * 0.65f, 540.0f * (w / NeostepLayout::baseWidth));
        const float cardH = juce::jmin (h * 0.65f, 320.0f * (h / NeostepLayout::baseHeight));
        return { (w - cardW) * 0.5f, (h - cardH) * 0.5f, cardW, cardH };
    }

    juce::Rectangle<float> getCloseButtonBounds (const juce::Rectangle<float>& card) const noexcept
    {
        const float s = juce::jmax (26.0f, card.getHeight() * 0.13f);
        return { card.getRight() - s - 14.0f, card.getY() + 14.0f, s, s };
    }

    juce::Rectangle<float> getRepoLinkBounds (const juce::Rectangle<float>& card) const noexcept
    {
        return { card.getX() + 28.0f, card.getBottom() - 48.0f, card.getWidth() - 56.0f, 28.0f };
    }

    const NeostepLayout& layout;
    const NeostepLookAndFeel& lookAndFeel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AboutOverlay)
};

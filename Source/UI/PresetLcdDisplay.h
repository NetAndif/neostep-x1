#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "NeostepLookAndFeel.h"

class PresetLcdDisplay : public juce::Component
{
public:
    explicit PresetLcdDisplay (const NeostepLookAndFeel& lnf)
        : lookAndFeel (lnf)
    {
    }

    std::function<void()> onPrevPreset;
    std::function<void()> onNextPreset;
    std::function<void()> onContextMenu;

    void setPresetInfo (const juce::String& name, bool isFactory)
    {
        if (presetName != name || factoryBadge != isFactory)
        {
            presetName = name;
            factoryBadge = isFactory;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        if (bounds.isEmpty())
            return;

        const juce::Colour neonCyan  (0xff00f0ff);
        const juce::Colour neonAmber (0xffffaa00);
        const juce::Colour activeGlow = factoryBadge ? neonCyan : neonAmber;

        auto workBounds = bounds;
        const float arrowW = juce::jmax (18.0f, bounds.getHeight() * 0.55f);
        g.setColour (activeGlow.withAlpha (0.55f));
        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (14.0f, bounds.getHeight() * 0.42f)));
        g.drawText ("<", workBounds.removeFromLeft (arrowW), juce::Justification::centred, false);
        g.drawText (">", workBounds.removeFromRight (arrowW), juce::Justification::centred, false);

        const auto textArea = workBounds.reduced (2.0f, 1.0f);
        const float fontSize = juce::jlimit (11.0f, 23.0f, bounds.getHeight() * 0.54f);
        g.setFont (lookAndFeel.getRajdhaniFont (fontSize));

        g.setColour (activeGlow.withAlpha (0.25f));
        g.drawText (presetName, textArea.expanded (0.8f), juce::Justification::centred, true);

        g.setColour (activeGlow);
        g.drawText (presetName, textArea, juce::Justification::centred, true);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            if (onContextMenu)
                onContextMenu();
            return;
        }

        if (e.position.x < static_cast<float> (getWidth()) * 0.5f)
        {
            if (onPrevPreset)
                onPrevPreset();
        }
        else
        {
            if (onNextPreset)
                onNextPreset();
        }
    }

private:
    const NeostepLookAndFeel& lookAndFeel;
    juce::String presetName { "INIT" };
    bool factoryBadge = true;
};
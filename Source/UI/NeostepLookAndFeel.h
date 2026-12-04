#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

class NeostepLookAndFeel : public juce::LookAndFeel_V4
{
public:
    NeostepLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, juce::Colour (0xff0c1018));

        rajdhaniTypeface = juce::Typeface::createSystemTypefaceFor (
            BinaryData::RajdhaniSemiBold_ttf,
            BinaryData::RajdhaniSemiBold_ttfSize);
    }

    juce::Font getRajdhaniFont (float height) const
    {
        if (rajdhaniTypeface != nullptr)
            return juce::Font (juce::FontOptions (rajdhaniTypeface).withHeight (height));

        return juce::Font (juce::FontOptions (height));
    }

private:
    juce::Typeface::Ptr rajdhaniTypeface;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NeostepLookAndFeel)
};
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include "NeostepLayout.h"
#include "NeostepLookAndFeel.h"
#include "../PluginProcessor.h"

class EncodersOverlay : public juce::Component
{
public:
    EncodersOverlay (NeostepX1AudioProcessor& proc,
                     const NeostepLayout& layoutRef,
                     const NeostepLookAndFeel& lookAndFeelRef)
        : audioProcessor (proc), layout (layoutRef), lookAndFeel (lookAndFeelRef)
    {
        setInterceptsMouseClicks (true, false);
    }

    void refreshFromProcessor()
    {
        const auto rev = audioProcessor.getStateRevision();
        if (rev != lastRev)
        {
            lastRev = rev;
            repaint();
        }
    }

    bool hitTest (int x, int y) override
    {
        const int w = getWidth();
        const int h = getHeight();
        if (w <= 0 || h <= 0)
            return false;

        const juce::Point<float> pt (static_cast<float> (x), static_cast<float> (y));
        for (int i = 0; i < 4; ++i)
        {
            if (layout.scaleRect (layout.encoders[static_cast<size_t> (i)], w, h).expanded (8.0f).contains (pt))
                return true;
        }
        return false;
    }

    void paint (juce::Graphics& g) override
    {
        const int w = getWidth();
        const int h = getHeight();
        if (w <= 0 || h <= 0)
            return;

        const float sx = static_cast<float> (w) / NeostepLayout::baseWidth;

        for (int i = 0; i < 4; ++i)
        {
            const auto rect = layout.scaleRect (layout.encoders[static_cast<size_t> (i)], w, h);
            const auto target = audioProcessor.getEncoderTarget (i);
            const float normVal = audioProcessor.getEncoderNormalizedValue (i);
            const bool active = (target != NeostepX1AudioProcessor::EncoderTarget::Off);

            const auto learnParam = static_cast<NeostepX1AudioProcessor::MidiLearnableParam> (
                static_cast<int> (NeostepX1AudioProcessor::MidiLearnableParam::Enc1) + i);
            const bool learning = (audioProcessor.getActiveMidiLearnParam() == learnParam);

            const juce::Colour accent = learning ? juce::Colour (0xffff4d6d)
                                   : active   ? juce::Colour (0xff00d4ff)
                                              : juce::Colour (0x66ffffff);

            const float stroke = juce::jmax (2.0f, 3.5f * sx);
            const auto arcBounds = rect.reduced (stroke * 1.5f);
            const float startA = juce::MathConstants<float>::pi * 1.2f;
            const float endA   = juce::MathConstants<float>::pi * 2.8f;
            const float curA   = startA + (endA - startA) * juce::jlimit (0.0f, 1.0f, normVal);

            juce::Path bgArc;
            bgArc.addCentredArc (arcBounds.getCentreX(), arcBounds.getCentreY(),
                                arcBounds.getWidth() * 0.5f, arcBounds.getHeight() * 0.5f,
                                0.0f, startA, endA, true);
            g.setColour (juce::Colour (0x28ffffff));
            g.strokePath (bgArc, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            if (active)
            {
                juce::Path valArc;
                valArc.addCentredArc (arcBounds.getCentreX(), arcBounds.getCentreY(),
                                      arcBounds.getWidth() * 0.5f, arcBounds.getHeight() * 0.5f,
                                      0.0f, startA, curA, true);
                g.setColour (accent);
                g.strokePath (valArc, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }

            g.setColour (juce::Colours::white);
            g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (12.0f, 18.0f * sx)));
            g.drawText (audioProcessor.getEncoderFormattedValue (i),
                        rect,
                        juce::Justification::centred,
                        false);

            const juce::String targetLabel = learning ? "LEARN..."
                : juce::String (NeostepX1AudioProcessor::getEncoderTargetShortName (target));
            g.setColour (learning ? juce::Colour (0xffff4d6d) : juce::Colour (0xccdce6f1));
            g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (10.0f, 14.0f * sx)));
            g.drawText (targetLabel,
                        rect.translated (0.0f, rect.getHeight() * 0.62f).withHeight (20.0f * sx),
                        juce::Justification::centred,
                        false);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int w = getWidth();
        const int h = getHeight();

        for (int i = 0; i < 4; ++i)
        {
            if (layout.scaleRect (layout.encoders[static_cast<size_t> (i)], w, h).expanded (8.0f).contains (e.position))
            {
                if (e.mods.isPopupMenu())
                {
                    audioProcessor.cycleEncoderTarget (i, -1);
                    repaint();
                    return;
                }

                dragEncIndex = i;
                dragStartY = e.position.y;
                startNormVal = audioProcessor.getEncoderNormalizedValue (i);
                return;
            }
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragEncIndex < 0)
            return;

        const float sy = static_cast<float> (getHeight()) / NeostepLayout::baseHeight;
        const float dragRangePx = juce::jmax (45.0f, 120.0f * sy);
        const float fine = e.mods.isShiftDown() ? 0.25f : 1.0f;
        const float nextVal = juce::jlimit (0.0f, 1.0f, startNormVal + ((dragStartY - e.position.y) / dragRangePx) * fine);
        audioProcessor.setEncoderNormalizedValue (dragEncIndex, nextVal);
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        dragEncIndex = -1;
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int w = getWidth();
        const int h = getHeight();

        for (int i = 0; i < 4; ++i)
        {
            if (layout.scaleRect (layout.encoders[static_cast<size_t> (i)], w, h).expanded (8.0f).contains (e.position))
            {
                audioProcessor.resetEncoderToDefault (i);
                repaint();
                return;
            }
        }
    }

private:
    NeostepX1AudioProcessor& audioProcessor;
    const NeostepLayout& layout;
    const NeostepLookAndFeel& lookAndFeel;

    int dragEncIndex = -1;
    float dragStartY = 0.0f;
    float startNormVal = 0.0f;
    uint64_t lastRev = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EncodersOverlay)
};
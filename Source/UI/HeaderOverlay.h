#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "NeostepLayout.h"
#include "NeostepLookAndFeel.h"
#include "../PluginProcessor.h"

class HeaderOverlay : public juce::Component
{
public:
    HeaderOverlay (NeostepX1AudioProcessor& proc,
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
        return layout.scaleRect (layout.metroButton, w, h).contains (pt)
            || layout.scaleRect (layout.midiThruButton, w, h).contains (pt)
            || layout.scaleRect (layout.settingsButton, w, h).contains (pt);
    }

    void paint (juce::Graphics& g) override
    {
        const int w = getWidth();
        const int h = getHeight();
        if (w <= 0 || h <= 0)
            return;

        const float sy = static_cast<float> (h) / NeostepLayout::baseHeight;

        const juce::Colour cyanCol  (0xff00d4ff);
        const juce::Colour amberCol (0xffff9f0a);
        const juce::Colour greenCol (0xff4ade80);
        const juce::Colour idleCol  (0xffaeb8c4);
        const juce::Colour whiteCol (0xffffffff);

        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (10.0f, 24.0f * sy)));

        // METRO (Label kommt aus background_main, hier nur Status oder ON/OFF-Färbung)
        const bool metroOn = audioProcessor.isMetronomeEnabled();
        const auto metroRect = layout.scaleRect (layout.metroButton, w, h);
        g.setColour (metroOn ? cyanCol : idleCol);
        g.drawText (metroOn ? "ON" : "OFF", metroRect, juce::Justification::centred, false);

        // MIDI THRU (OFF | REC | ON)
        const auto thru = audioProcessor.getMidiThruMode();
        const char* thruText = (thru == NeostepX1AudioProcessor::MidiThruMode::Off) ? "OFF"
                             : (thru == NeostepX1AudioProcessor::MidiThruMode::Rec) ? "REC" : "ON";
        const auto thruRect = layout.scaleRect (layout.midiThruButton, w, h);
        g.setColour (thru == NeostepX1AudioProcessor::MidiThruMode::Off ? idleCol
                     : (thru == NeostepX1AudioProcessor::MidiThruMode::Rec ? amberCol : cyanCol));
        g.drawText (thruText, thruRect, juce::Justification::centred, false);

        // SETTINGS (nur OPEN-Indikator, falls offen)
        const bool cfgOpen = audioProcessor.isSettingsOverlayOpen();
        const auto cfgRect = layout.scaleRect (layout.settingsButton, w, h);
        if (cfgOpen)
        {
            g.setColour (greenCol);
            g.drawText ("OPEN", cfgRect, juce::Justification::centred, false);
        }
        else
        {
            g.setColour (idleCol);
            g.drawText ("SETTINGS", cfgRect, juce::Justification::centred, false);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int w = getWidth();
        const int h = getHeight();

        if (layout.scaleRect (layout.metroButton, w, h).contains (e.position))
        {
            audioProcessor.toggleMetronomeEnabled();
            repaint();
        }
        else if (layout.scaleRect (layout.midiThruButton, w, h).contains (e.position))
        {
            audioProcessor.cycleMidiThruMode (e.mods.isPopupMenu() ? -1 : 1);
            repaint();
        }
        else if (layout.scaleRect (layout.settingsButton, w, h).contains (e.position))
        {
            audioProcessor.toggleSettingsOverlayOpen();
            repaint();
        }
    }

private:
    NeostepX1AudioProcessor& audioProcessor;
    const NeostepLayout& layout;
    const NeostepLookAndFeel& lookAndFeel;
    uint64_t lastRev = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HeaderOverlay)
};
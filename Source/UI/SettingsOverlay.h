#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include "NeostepLayout.h"
#include "NeostepLookAndFeel.h"
#include "../PluginProcessor.h"

class SettingsOverlay : public juce::Component
{
public:
    SettingsOverlay (NeostepX1AudioProcessor& proc,
                     const NeostepLayout& layoutRef,
                     const NeostepLookAndFeel& lookAndFeelRef)
        : audioProcessor (proc), layout (layoutRef), lookAndFeel (lookAndFeelRef)
    {
        setInterceptsMouseClicks (true, false);
    }

    void refreshFromProcessor()
    {
        const bool open = audioProcessor.isSettingsOverlayOpen();
        const auto rev = audioProcessor.getStateRevision();
        if (open != lastOpen || rev != lastRev)
        {
            lastOpen = open;
            lastRev = rev;
            setVisible (open);
            if (open)
                repaint();
        }
    }

    bool hitTest (int, int) override
    {
        return audioProcessor.isSettingsOverlayOpen();
    }

    void paint (juce::Graphics& g) override
    {
        if (! audioProcessor.isSettingsOverlayOpen())
            return;

        const int w = getWidth();
        const int h = getHeight();
        const float sx = static_cast<float> (w) / NeostepLayout::baseWidth;

        g.setColour (juce::Colour (0xb8060a10));
        g.fillRect (getLocalBounds());

        const auto modal = getModalRect (w, h);
        g.setColour (juce::Colour (0xff0d1520));
        g.fillRoundedRectangle (modal, 8.0f);
        g.setColour (juce::Colour (0xff00d4ff));
        g.drawRoundedRectangle (modal, 8.0f, 1.5f);

        g.setColour (juce::Colours::white);
        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (16.0f, 26.0f * sx)));
        g.drawText ("SETTINGS // MIDI, METRONOME & ENCODERS",
                    modal.withHeight (44.0f * sx).reduced (16.0f * sx, 0.0f),
                    juce::Justification::centredLeft,
                    false);

        const auto ui = getUiRects (w, h);
        const int inCh = audioProcessor.getRecordingInputChannel();
        const int pitchOut = audioProcessor.getDefaultPitchOutputChannel();
        const int drumOut = audioProcessor.getDefaultDrumOutputChannel();
        const bool midiClick = audioProcessor.isMetronomeMidiClick();

        drawBox (g, ui.midiIn, "MIDI IN CH", inCh == 0 ? "ALL" : ("CH " + juce::String (inCh)), true, sx);
        drawBox (g, ui.pitchOut, "DEF PITCH OUT", "CH " + juce::String (pitchOut), false, sx);
        drawBox (g, ui.drumOut, "DEF DRUM OUT", "CH " + juce::String (drumOut), false, sx);
        drawBox (g, ui.metroMidi, "METRO MIDI OUT", midiClick ? "ON (CH10)" : "OFF", midiClick, sx);

        for (int i = 0; i < 4; ++i)
        {
            const auto target = audioProcessor.getEncoderTarget (i);
            const auto learnParam = static_cast<NeostepX1AudioProcessor::MidiLearnableParam> (
                static_cast<int> (NeostepX1AudioProcessor::MidiLearnableParam::Enc1) + i);
            const int cc = audioProcessor.getMidiCcMapping (learnParam);
            const bool learning = (audioProcessor.getActiveMidiLearnParam() == learnParam);

            drawBox (g, ui.encTarget[static_cast<size_t> (i)],
                     "ENC " + juce::String (i + 1) + " TARGET",
                     NeostepX1AudioProcessor::getEncoderTargetShortName (target),
                     target != NeostepX1AudioProcessor::EncoderTarget::Off, sx);

            const juce::String ccLabel = learning ? "MOVE CC..."
                : (cc >= 0 ? ("CC " + juce::String (cc)) : "LEARN");
            drawBox (g, ui.encLearn[static_cast<size_t> (i)],
                     "MIDI LEARN", ccLabel, learning || cc >= 0, sx);
        }

        drawBox (g, ui.clearMappings, "MIDI MAPPINGS", "CLEAR ALL", false, sx);
        drawBox (g, ui.closeBtn, "WINDOW", "CLOSE", true, sx);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! audioProcessor.isSettingsOverlayOpen())
            return;

        const int w = getWidth();
        const int h = getHeight();
        const auto modal = getModalRect (w, h);
        if (! modal.contains (e.position))
        {
            audioProcessor.cancelMidiLearn();
            audioProcessor.setSettingsOverlayOpen (false);
            repaint();
            return;
        }

        const auto ui = getUiRects (w, h);
        const int delta = e.mods.isPopupMenu() ? -1 : 1;

        if (ui.midiIn.contains (e.position))
        {
            const int cur = audioProcessor.getRecordingInputChannel();
            audioProcessor.setRecordingInputChannel (((cur + delta) % 17 + 17) % 17);
        }
        else if (ui.pitchOut.contains (e.position))
        {
            const int cur = audioProcessor.getDefaultPitchOutputChannel() - 1;
            audioProcessor.setDefaultPitchOutputChannel (((cur + delta) % 16 + 16) % 16 + 1);
        }
        else if (ui.drumOut.contains (e.position))
        {
            const int cur = audioProcessor.getDefaultDrumOutputChannel() - 1;
            audioProcessor.setDefaultDrumOutputChannel (((cur + delta) % 16 + 16) % 16 + 1);
        }
        else if (ui.metroMidi.contains (e.position))
        {
            audioProcessor.setMetronomeMidiClick (! audioProcessor.isMetronomeMidiClick());
        }
        else if (ui.clearMappings.contains (e.position))
        {
            audioProcessor.clearAllMidiMappings();
        }
        else if (ui.closeBtn.contains (e.position))
        {
            audioProcessor.cancelMidiLearn();
            audioProcessor.setSettingsOverlayOpen (false);
        }
        else
        {
            for (int i = 0; i < 4; ++i)
            {
                const auto idx = static_cast<size_t> (i);
                const auto learnParam = static_cast<NeostepX1AudioProcessor::MidiLearnableParam> (
                    static_cast<int> (NeostepX1AudioProcessor::MidiLearnableParam::Enc1) + i);

                if (ui.encTarget[idx].contains (e.position))
                {
                    audioProcessor.cycleEncoderTarget (i, delta);
                    break;
                }
                if (ui.encLearn[idx].contains (e.position))
                {
                    if (e.mods.isPopupMenu())
                        audioProcessor.setMidiCcMapping (learnParam, -1);
                    else if (audioProcessor.getActiveMidiLearnParam() == learnParam)
                        audioProcessor.cancelMidiLearn();
                    else
                        audioProcessor.startMidiLearn (learnParam);
                    break;
                }
            }
        }

        repaint();
    }

private:
    struct UiRects
    {
        juce::Rectangle<float> midiIn;
        juce::Rectangle<float> pitchOut;
        juce::Rectangle<float> drumOut;
        juce::Rectangle<float> metroMidi;
        std::array<juce::Rectangle<float>, 4> encTarget;
        std::array<juce::Rectangle<float>, 4> encLearn;
        juce::Rectangle<float> clearMappings;
        juce::Rectangle<float> closeBtn;
    };

    juce::Rectangle<float> getModalRect (int w, int h) const noexcept
    {
        return layout.scaleRect ({ 460.0f, 220.0f, 1832.0f, 1080.0f }, w, h);
    }

    UiRects getUiRects (int w, int h) const noexcept
    {
        UiRects r;
        r.midiIn    = layout.scaleRect ({ 500.0f, 300.0f, 280.0f, 84.0f }, w, h);
        r.pitchOut  = layout.scaleRect ({ 810.0f, 300.0f, 280.0f, 84.0f }, w, h);
        r.drumOut   = layout.scaleRect ({ 1120.0f, 300.0f, 280.0f, 84.0f }, w, h);
        r.metroMidi = layout.scaleRect ({ 1430.0f, 300.0f, 320.0f, 84.0f }, w, h);

        for (int i = 0; i < 4; ++i)
        {
            const auto idx = static_cast<size_t> (i);
            const float y = 450.0f + static_cast<float> (i) * 115.0f;
            r.encTarget[idx] = layout.scaleRect ({ 500.0f, y, 420.0f, 84.0f }, w, h);
            r.encLearn[idx]  = layout.scaleRect ({ 950.0f, y, 320.0f, 84.0f }, w, h);
        }

        r.clearMappings = layout.scaleRect ({ 500.0f, 1140.0f, 340.0f, 84.0f }, w, h);
        r.closeBtn      = layout.scaleRect ({ 1940.0f, 1140.0f, 300.0f, 84.0f }, w, h);
        return r;
    }

    void drawBox (juce::Graphics& g,
                  juce::Rectangle<float> rect,
                  const juce::String& caption,
                  const juce::String& value,
                  bool highlight,
                  float sx) const
    {
        g.setColour (highlight ? juce::Colour (0x2400d4ff) : juce::Colour (0xff121a27));
        g.fillRoundedRectangle (rect, 5.0f);
        g.setColour (highlight ? juce::Colour (0xff00d4ff) : juce::Colour (0x33ffffff));
        g.drawRoundedRectangle (rect, 5.0f, highlight ? 1.5f : 1.0f);

        const float capH = rect.getHeight() * 0.38f;
        g.setColour (juce::Colour (0x99ffffff));
        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (10.0f, 14.0f * sx)));
        g.drawText (caption, rect.withHeight (capH), juce::Justification::centred, false);

        g.setColour (juce::Colours::white);
        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (13.0f, 21.0f * sx)));
        g.drawText (value, rect.withTrimmedTop (capH * 0.85f), juce::Justification::centred, false);
    }

    NeostepX1AudioProcessor& audioProcessor;
    const NeostepLayout& layout;
    const NeostepLookAndFeel& lookAndFeel;

    bool lastOpen = false;
    uint64_t lastRev = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingsOverlay)
};
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <cmath>
#include <functional>
#include <utility>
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
        const float curScale = getUiScale ? getUiScale() : 0.5f;
        const bool scaleChanged = std::abs (curScale - lastUiScale) > 0.001f;

        if (open != lastOpen || rev != lastRev || (open && scaleChanged))
        {
            lastOpen = open;
            lastRev = rev;
            lastUiScale = curScale;
            setVisible (open);
            if (open)
                repaint();
        }
    }

    std::function<float()> getUiScale;
    std::function<void (float)> onUiScaleChanged;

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
        g.drawText ("SETTINGS // MIDI, METRONOME, TRANSPORT & ENCODERS",
                    modal.withHeight (44.0f * sx).reduced (16.0f * sx, 0.0f),
                    juce::Justification::centredLeft,
                    false);

        const auto ui = getUiRects (w, h);
        const int inCh = audioProcessor.getRecordingInputChannel();
        const int pitchOut = audioProcessor.getDefaultPitchOutputChannel();
        const int drumOut = audioProcessor.getDefaultDrumOutputChannel();
        const bool midiClick = audioProcessor.isMetronomeMidiClick();
        const int metroCh = audioProcessor.getMetronomeChannel();
        const bool metroEighths = audioProcessor.isMetronomeEighthsEnabled();
        const int downNote = audioProcessor.getMetronomeDownbeatNote();
        const int beatNote = audioProcessor.getMetronomeBeatNote();
        const int downVel = audioProcessor.getMetronomeDownbeatVelocity();
        const int beatVel = audioProcessor.getMetronomeBeatVelocity();
        const int countInBars = audioProcessor.getMetronomeCountInBars();
        const float pulse = juce::jlimit (0.0f, 1.0f, audioProcessor.getMetronomeBeatPulse());

        drawBox (g, ui.midiIn, "MIDI IN CH", inCh == 0 ? "ALL" : ("CH " + juce::String (inCh)), true, sx);
        drawBox (g, ui.pitchOut, "DEF PITCH OUT", "CH " + juce::String (pitchOut), false, sx);
        drawBox (g, ui.drumOut, "DEF DRUM OUT", "CH " + juce::String (drumOut), false, sx);
        drawBox (g, ui.metroMidi, "METRO MIDI OUT",
                 midiClick ? ("ON (CH " + juce::String (metroCh) + ")") : "OFF", midiClick, sx);

        drawBox (g, ui.metroCh, "METRO CH", "CH " + juce::String (metroCh), true, sx);
        drawBox (g, ui.metroGrid, "METRO GRID", metroEighths ? "1/8 NOTE" : "1/4 BEAT", metroEighths, sx);
        drawBox (g, ui.metroAccentNote, "METRO ACCENT NOTE", formatNote (downNote), true, sx);
        drawBox (g, ui.metroBeatNote, "METRO BEAT NOTE", formatNote (beatNote), false, sx);
        drawBox (g, ui.metroAccentVel, "METRO ACCENT VEL", juce::String (downVel), false, sx);
        drawBox (g, ui.metroBeatVel, "METRO BEAT VEL", juce::String (beatVel), false, sx);
        drawBox (g, ui.metroCountIn, "METRO COUNT-IN",
                 countInBars == 0 ? "OFF" : (juce::String (countInBars) + (countInBars == 1 ? " BAR" : " BARS")),
                 countInBars > 0, sx);
        drawBox (g, ui.metroPulse, "BEAT PULSE",
                 juce::String (static_cast<int> (std::round (pulse * 100.0f))) + "%",
                 pulse > 0.05f, sx);

        for (int i = 0; i < 4; ++i)
        {
            const auto idx = static_cast<size_t> (i);
            const auto target = audioProcessor.getEncoderTarget (i);
            const auto ccMode = audioProcessor.getEncoderCcMode (i);
            const auto learnParam = static_cast<NeostepX1AudioProcessor::MidiLearnableParam> (
                static_cast<int> (NeostepX1AudioProcessor::MidiLearnableParam::Enc1) + i);
            const int cc = audioProcessor.getMidiCcMapping (learnParam);
            const bool learning = (audioProcessor.getActiveMidiLearnParam() == learnParam);

            drawBox (g, ui.encTarget[idx],
                     "ENC " + juce::String (i + 1) + " TARGET",
                     NeostepX1AudioProcessor::getEncoderTargetShortName (target),
                     target != NeostepX1AudioProcessor::EncoderTarget::Off, sx);

            drawBox (g, ui.encCcMode[idx],
                     "CC MODE",
                     NeostepX1AudioProcessor::getEncoderCcModeShortName (ccMode),
                     ccMode != NeostepX1AudioProcessor::EncoderCcMode::Absolute, sx);

            const juce::String ccLabel = learning ? "MOVE CC..."
                : (cc >= 0 ? ("CC " + juce::String (cc)) : "LEARN");
            drawBox (g, ui.encLearn[idx],
                     "MIDI LEARN", ccLabel, learning || cc >= 0, sx);
        }

        struct TransportLearnEntry
        {
            const char* label;
            NeostepX1AudioProcessor::MidiLearnableParam param;
        };

        const std::array<TransportLearnEntry, 9> transportEntries {{
            { "PLAY / PAUSE", NeostepX1AudioProcessor::MidiLearnableParam::TransportPlayPause },
            { "STOP",         NeostepX1AudioProcessor::MidiLearnableParam::TransportStop },
            { "LOOP",         NeostepX1AudioProcessor::MidiLearnableParam::TransportLoop },
            { "REC",          NeostepX1AudioProcessor::MidiLearnableParam::TransportRec },
            { "TAP TEMPO",    NeostepX1AudioProcessor::MidiLearnableParam::TransportTap },
            { "TEMPO +",      NeostepX1AudioProcessor::MidiLearnableParam::TempoInc },
            { "TEMPO -",      NeostepX1AudioProcessor::MidiLearnableParam::TempoDec },
            { "PRESET +",     NeostepX1AudioProcessor::MidiLearnableParam::PresetNext },
            { "PRESET -",     NeostepX1AudioProcessor::MidiLearnableParam::PresetPrev }
        }};

        for (size_t t = 0; t < transportEntries.size(); ++t)
        {
            const auto& entry = transportEntries[t];
            const int cc = audioProcessor.getMidiCcMapping (entry.param);
            const bool learning = (audioProcessor.getActiveMidiLearnParam() == entry.param);
            const juce::String val = learning ? "MOVE CC..."
                : (cc >= 0 ? ("CC " + juce::String (cc)) : "LEARN");

            drawBox (g, ui.transportLearn[t],
                     entry.label, val, learning || cc >= 0, sx);
        }

        drawBox (g, ui.clearMappings, "MIDI MAPPINGS", "CLEAR ALL", false, sx);

        const float curScale = getUiScale ? getUiScale() : 1.0f;
        drawUiScaleBox (g, ui.uiScale, curScale, sx);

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
            const bool nextState = ! audioProcessor.isMetronomeMidiClick();
            audioProcessor.setMetronomeMidiClick (nextState);
            audioProcessor.setMetronomeEnabled (nextState);
        }
        else if (ui.metroCh.contains (e.position))
        {
            const int cur = audioProcessor.getMetronomeChannel() - 1;
            audioProcessor.setMetronomeChannel (((cur + delta) % 16 + 16) % 16 + 1);
        }
        else if (ui.metroGrid.contains (e.position))
        {
            audioProcessor.setMetronomeEighthsEnabled (! audioProcessor.isMetronomeEighthsEnabled());
        }
        else if (ui.metroAccentNote.contains (e.position))
        {
            const int nextNote = juce::jlimit (0, 127, audioProcessor.getMetronomeDownbeatNote() + delta);
            audioProcessor.setMetronomeNotes (nextNote, audioProcessor.getMetronomeBeatNote());
        }
        else if (ui.metroBeatNote.contains (e.position))
        {
            const int nextNote = juce::jlimit (0, 127, audioProcessor.getMetronomeBeatNote() + delta);
            audioProcessor.setMetronomeNotes (audioProcessor.getMetronomeDownbeatNote(), nextNote);
        }
        else if (ui.metroAccentVel.contains (e.position))
        {
            const int nextVel = juce::jlimit (1, 127, audioProcessor.getMetronomeDownbeatVelocity() + delta * 5);
            audioProcessor.setMetronomeVelocities (nextVel, audioProcessor.getMetronomeBeatVelocity());
        }
        else if (ui.metroBeatVel.contains (e.position))
        {
            const int nextVel = juce::jlimit (1, 127, audioProcessor.getMetronomeBeatVelocity() + delta * 5);
            audioProcessor.setMetronomeVelocities (audioProcessor.getMetronomeDownbeatVelocity(), nextVel);
        }
        else if (ui.metroCountIn.contains (e.position))
        {
            const int nextBars = ((audioProcessor.getMetronomeCountInBars() + delta) % 3 + 3) % 3;
            audioProcessor.setMetronomeCountInBars (nextBars);
        }
        else if (ui.clearMappings.contains (e.position))
        {
            audioProcessor.clearAllMidiMappings();
        }
        else if (ui.uiScale.contains (e.position))
        {
            if (onUiScaleChanged)
            {
                const auto [minusBtn, plusBtn] = getUiScaleButtons (ui.uiScale);
                int stepDelta = 0;
                if (minusBtn.contains (e.position))
                    stepDelta = -1;
                else if (plusBtn.contains (e.position))
                    stepDelta = 1;
                else
                    stepDelta = e.mods.isPopupMenu() ? -1 : 1;

                const float curScale = getUiScale ? getUiScale() : 0.5f;
                int idx = 2; // 1.00f
                float best = 999.0f;
                for (size_t i = 0; i < uiScaleSteps.size(); ++i)
                {
                    const float d = std::abs (uiScaleSteps[i] - curScale);
                    if (d < best) { best = d; idx = static_cast<int> (i); }
                }

                const int maxIdx = static_cast<int> (uiScaleSteps.size()) - 1;
                const int nextIdx = juce::jlimit (0, maxIdx, idx + stepDelta);
                onUiScaleChanged (uiScaleSteps[static_cast<size_t> (nextIdx)]);
            }
        }
        else if (ui.closeBtn.contains (e.position))
        {
            audioProcessor.cancelMidiLearn();
            audioProcessor.setSettingsOverlayOpen (false);
        }
        else
        {
            bool handled = false;
            for (int i = 0; i < 4; ++i)
            {
                const auto idx = static_cast<size_t> (i);
                const auto learnParam = static_cast<NeostepX1AudioProcessor::MidiLearnableParam> (
                    static_cast<int> (NeostepX1AudioProcessor::MidiLearnableParam::Enc1) + i);

                if (ui.encTarget[idx].contains (e.position))
                {
                    audioProcessor.cycleEncoderTarget (i, delta);
                    handled = true;
                    break;
                }
                if (ui.encCcMode[idx].contains (e.position))
                {
                    audioProcessor.cycleEncoderCcMode (i, delta);
                    handled = true;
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
                    handled = true;
                    break;
                }
            }

            if (! handled)
            {
                const std::array<NeostepX1AudioProcessor::MidiLearnableParam, 9> transportParams {{
                    NeostepX1AudioProcessor::MidiLearnableParam::TransportPlayPause,
                    NeostepX1AudioProcessor::MidiLearnableParam::TransportStop,
                    NeostepX1AudioProcessor::MidiLearnableParam::TransportLoop,
                    NeostepX1AudioProcessor::MidiLearnableParam::TransportRec,
                    NeostepX1AudioProcessor::MidiLearnableParam::TransportTap,
                    NeostepX1AudioProcessor::MidiLearnableParam::TempoInc,
                    NeostepX1AudioProcessor::MidiLearnableParam::TempoDec,
                    NeostepX1AudioProcessor::MidiLearnableParam::PresetNext,
                    NeostepX1AudioProcessor::MidiLearnableParam::PresetPrev
                }};

                for (size_t t = 0; t < transportParams.size(); ++t)
                {
                    if (ui.transportLearn[t].contains (e.position))
                    {
                        const auto param = transportParams[t];
                        if (e.mods.isPopupMenu())
                            audioProcessor.setMidiCcMapping (param, -1);
                        else if (audioProcessor.getActiveMidiLearnParam() == param)
                            audioProcessor.cancelMidiLearn();
                        else
                            audioProcessor.startMidiLearn (param);
                        break;
                    }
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
        juce::Rectangle<float> metroCh;
        juce::Rectangle<float> metroGrid;
        juce::Rectangle<float> metroAccentNote;
        juce::Rectangle<float> metroBeatNote;
        juce::Rectangle<float> metroAccentVel;
        juce::Rectangle<float> metroBeatVel;
        juce::Rectangle<float> metroCountIn;
        juce::Rectangle<float> metroPulse;
        std::array<juce::Rectangle<float>, 4> encTarget;
        std::array<juce::Rectangle<float>, 4> encCcMode;
        std::array<juce::Rectangle<float>, 4> encLearn;
        std::array<juce::Rectangle<float>, 9> transportLearn;
        juce::Rectangle<float> clearMappings;
        juce::Rectangle<float> uiScale;
        juce::Rectangle<float> closeBtn;
    };

    static constexpr std::array<float, 6> uiScaleSteps { 0.20f, 0.32f, 0.45f, 0.58f, 0.70f, 0.82f };

    static std::pair<juce::Rectangle<float>, juce::Rectangle<float>> getUiScaleButtons (const juce::Rectangle<float>& box) noexcept
    {
        const float btnW = juce::jmax (36.0f, box.getWidth() * 0.22f);
        auto lower = box.withTrimmedTop (box.getHeight() * 0.36f).reduced (4.0f, 3.0f);
        return { lower.removeFromLeft (btnW), lower.removeFromRight (btnW) };
    }

    static juce::String formatNote (int midiNote)
    {
        static const char* const noteNames[12] = {
            "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
        };
        const int clamped = juce::jlimit (0, 127, midiNote);
        const int octave = (clamped / 12) - 1;
        return juce::String (noteNames[clamped % 12]) + juce::String (octave) + " (" + juce::String (clamped) + ")";
    }

    juce::Rectangle<float> getModalRect (int w, int h) const noexcept
    {
        return layout.scaleRect ({ 460.0f, 220.0f, 1832.0f, 1080.0f }, w, h);
    }

    UiRects getUiRects (int w, int h) const noexcept
    {
        UiRects r;
        r.midiIn    = layout.scaleRect ({ 500.0f, 292.0f, 280.0f, 80.0f }, w, h);
        r.pitchOut  = layout.scaleRect ({ 810.0f, 292.0f, 280.0f, 80.0f }, w, h);
        r.drumOut   = layout.scaleRect ({ 1120.0f, 292.0f, 280.0f, 80.0f }, w, h);
        r.metroMidi = layout.scaleRect ({ 1430.0f, 292.0f, 320.0f, 80.0f }, w, h);

        r.metroCh         = layout.scaleRect ({ 1480.0f, 415.0f, 360.0f, 80.0f }, w, h);
        r.metroGrid       = layout.scaleRect ({ 1860.0f, 415.0f, 380.0f, 80.0f }, w, h);
        r.metroAccentNote = layout.scaleRect ({ 1480.0f, 517.0f, 360.0f, 80.0f }, w, h);
        r.metroBeatNote   = layout.scaleRect ({ 1860.0f, 517.0f, 380.0f, 80.0f }, w, h);
        r.metroAccentVel  = layout.scaleRect ({ 1480.0f, 619.0f, 360.0f, 80.0f }, w, h);
        r.metroBeatVel    = layout.scaleRect ({ 1860.0f, 619.0f, 380.0f, 80.0f }, w, h);
        r.metroCountIn    = layout.scaleRect ({ 1480.0f, 721.0f, 360.0f, 80.0f }, w, h);
        r.metroPulse      = layout.scaleRect ({ 1860.0f, 721.0f, 380.0f, 80.0f }, w, h);

        for (int i = 0; i < 4; ++i)
        {
            const auto idx = static_cast<size_t> (i);
            const float y = 415.0f + static_cast<float> (i) * 102.0f;
            r.encTarget[idx] = layout.scaleRect ({ 500.0f, y, 360.0f, 80.0f }, w, h);
            r.encCcMode[idx] = layout.scaleRect ({ 880.0f, y, 280.0f, 80.0f }, w, h);
            r.encLearn[idx]  = layout.scaleRect ({ 1180.0f, y, 260.0f, 80.0f }, w, h);
        }

        for (size_t t = 0; t < r.transportLearn.size(); ++t)
        {
            const float col = static_cast<float> (t % 3);
            const float row = static_cast<float> (t / 3);
            const float x = 500.0f + col * 340.0f;
            const float y = 850.0f + row * 102.0f;
            r.transportLearn[t] = layout.scaleRect ({ x, y, 315.0f, 80.0f }, w, h);
        }

        r.clearMappings = layout.scaleRect ({ 500.0f, 1175.0f, 340.0f, 84.0f }, w, h);
        r.uiScale       = layout.scaleRect ({ 1560.0f, 1175.0f, 340.0f, 84.0f }, w, h);
        r.closeBtn      = layout.scaleRect ({ 1940.0f, 1175.0f, 300.0f, 84.0f }, w, h);
        return r;
    }

    void drawUiScaleBox (juce::Graphics& g,
                         juce::Rectangle<float> rect,
                         float curScale,
                         float sx) const
    {
        const bool highlight = std::abs (curScale - 0.5f) > 0.01f;
        g.setColour (highlight ? juce::Colour (0x2400d4ff) : juce::Colour (0xff121a27));
        g.fillRoundedRectangle (rect, 5.0f);
        g.setColour (highlight ? juce::Colour (0xff00d4ff) : juce::Colour (0x33ffffff));
        g.drawRoundedRectangle (rect, 5.0f, highlight ? 1.5f : 1.0f);

        const float capH = rect.getHeight() * 0.36f;
        g.setColour (juce::Colour (0x99ffffff));
        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (14.0f, 18.0f * sx)));
        g.drawText ("UI SCALE", rect.withHeight (capH), juce::Justification::centred, false);

        const auto [minusBtn, plusBtn] = getUiScaleButtons (rect);

        g.setColour (juce::Colour (0x22ffffff));
        g.fillRoundedRectangle (minusBtn, 4.0f);
        g.fillRoundedRectangle (plusBtn, 4.0f);

        g.setColour (juce::Colours::white);
        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (16.0f, 24.0f * sx)));
        g.drawText ("-", minusBtn, juce::Justification::centred, false);
        g.drawText ("+", plusBtn, juce::Justification::centred, false);

        const int scalePct = static_cast<int> (std::round (curScale * 100.0f));
        const auto valueArea = rect.withTrimmedTop (capH * 0.85f)
                                   .withTrimmedLeft (minusBtn.getWidth() + 6.0f)
                                   .withTrimmedRight (plusBtn.getWidth() + 6.0f);
        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (15.0f, 22.0f * sx)));
        g.drawText (juce::String (scalePct) + "%", valueArea, juce::Justification::centred, false);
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
        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (14.0f, 18.0f * sx)));
        g.drawText (caption, rect.withHeight (capH), juce::Justification::centred, false);

        g.setColour (juce::Colours::white);
        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (15.0f, 22.0f * sx)));
        g.drawText (value, rect.withTrimmedTop (capH * 0.85f), juce::Justification::centred, false);
    }

    NeostepX1AudioProcessor& audioProcessor;
    const NeostepLayout& layout;
    const NeostepLookAndFeel& lookAndFeel;

    bool lastOpen = false;
    uint64_t lastRev = 0;
    float lastUiScale = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingsOverlay)
};

#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <cmath>
#include <functional>
#include "NeostepLayout.h"
#include "NeostepLookAndFeel.h"
#include "../PluginProcessor.h"

class StepGridOverlay : public juce::Component
{
public:
    static constexpr int numTracks    = 4;
    static constexpr int stepsPerPage = 16;
    static constexpr int numSteps     = 32; // Steps 1..32 pro Track

    enum class ViewMode
    {
        View1x16,
        View2x16
    };

    using StepToggledCallback         = std::function<void (int trackIndex, int stepIndex, bool isActive)>;
    using TrackSelectedCallback       = std::function<void (int trackIndex)>;
    using ViewChangedCallback         = std::function<void (ViewMode mode, int pageOffset)>;
    using PitchModeToggledCallback    = std::function<void (int trackIndex, bool isPitchMode)>;
    using TrackChannelChangedCallback = std::function<void (int trackIndex, int newChannel)>;
    using TrackLengthChangedCallback  = std::function<void (int trackIndex, int newLength)>;
    using TrackMuteChangedCallback    = std::function<void (int trackIndex, bool isMuted)>;
    using TrackSoloChangedCallback    = std::function<void (int trackIndex, bool isSoloed)>;
    using TrackGrooveChangedCallback  = std::function<void (int trackIndex, NeostepX1AudioProcessor::GrooveMode mode, float amount)>;

    StepGridOverlay (const NeostepLayout& layoutRef, const NeostepLookAndFeel& lookAndFeelRef)
        : layout (layoutRef), lookAndFeel (lookAndFeelRef)
    {
        setInterceptsMouseClicks (true, false);

        for (auto& track : stepActive)
            track.fill (false);

        trackPitchMode.fill (false);
        trackMidiChannel.fill (0); // 0 = DEF
        trackMute.fill (false);
        trackSolo.fill (false);
        trackGrooveMode.fill (NeostepX1AudioProcessor::GrooveMode::Off);
        trackGrooveAmount.fill (0.0f);
        trackLength.fill (stepsPerPage);
        playheadStep.fill (-1);
    }

    // --- Zustand & Setter ---

    void setSelectedTrack (int trackIndex)
    {
        const int clamped = juce::jlimit (0, numTracks - 1, trackIndex);
        if (selectedTrack != clamped)
        {
            selectedTrack = clamped;
            repaint();
            if (onTrackSelected)
                onTrackSelected (selectedTrack);
        }
    }

    int getSelectedTrack() const noexcept { return selectedTrack; }

    void setTrackPitchMode (int trackIndex, bool isPitch)
    {
        if (trackIndex >= 0 && trackIndex < numTracks)
        {
            const auto t = static_cast<size_t> (trackIndex);
            if (trackPitchMode[t] != isPitch)
            {
                trackPitchMode[t] = isPitch;
                repaint();
            }
        }
    }

    bool isTrackPitchMode (int trackIndex) const noexcept
    {
        if (trackIndex < 0 || trackIndex >= numTracks)
            return false;

        return trackPitchMode[static_cast<size_t> (trackIndex)];
    }

    void setTrackMidiChannel (int trackIndex, int channel)
    {
        if (trackIndex >= 0 && trackIndex < numTracks)
        {
            const auto t = static_cast<size_t> (trackIndex);
            const int clamped = juce::jlimit (0, 16, channel);
            if (trackMidiChannel[t] != clamped)
            {
                trackMidiChannel[t] = clamped;
                repaint();
            }
        }
    }

    int getTrackMidiChannel (int trackIndex) const noexcept
    {
        if (trackIndex < 0 || trackIndex >= numTracks)
            return 0;

        return trackMidiChannel[static_cast<size_t> (trackIndex)];
    }

    void setTrackMute (int trackIndex, bool muted)
    {
        if (trackIndex >= 0 && trackIndex < numTracks)
        {
            const auto t = static_cast<size_t> (trackIndex);
            if (trackMute[t] != muted)
            {
                trackMute[t] = muted;
                repaint();
            }
        }
    }

    bool isTrackMute (int trackIndex) const noexcept
    {
        if (trackIndex < 0 || trackIndex >= numTracks)
            return false;

        return trackMute[static_cast<size_t> (trackIndex)];
    }

    void setTrackSolo (int trackIndex, bool soloed)
    {
        if (trackIndex >= 0 && trackIndex < numTracks)
        {
            const auto t = static_cast<size_t> (trackIndex);
            if (trackSolo[t] != soloed)
            {
                trackSolo[t] = soloed;
                repaint();
            }
        }
    }

    bool isTrackSolo (int trackIndex) const noexcept
    {
        if (trackIndex < 0 || trackIndex >= numTracks)
            return false;

        return trackSolo[static_cast<size_t> (trackIndex)];
    }

    void setTrackGroove (int trackIndex, NeostepX1AudioProcessor::GrooveMode mode, float amount)
    {
        if (trackIndex >= 0 && trackIndex < numTracks)
        {
            const auto t = static_cast<size_t> (trackIndex);
            const float clampedAmt = juce::jlimit (0.0f, 1.0f, amount);
            if (trackGrooveMode[t] != mode || std::abs (trackGrooveAmount[t] - clampedAmt) > 0.0001f)
            {
                trackGrooveMode[t] = mode;
                trackGrooveAmount[t] = clampedAmt;
                repaint();
            }
        }
    }

    NeostepX1AudioProcessor::GrooveMode getTrackGrooveMode (int trackIndex) const noexcept
    {
        if (trackIndex < 0 || trackIndex >= numTracks)
            return NeostepX1AudioProcessor::GrooveMode::Off;

        return trackGrooveMode[static_cast<size_t> (trackIndex)];
    }

    float getTrackGrooveAmount (int trackIndex) const noexcept
    {
        if (trackIndex < 0 || trackIndex >= numTracks)
            return 0.0f;

        return trackGrooveAmount[static_cast<size_t> (trackIndex)];
    }

    void setTrackLength (int trackIndex, int length)
    {
        if (trackIndex >= 0 && trackIndex < numTracks)
        {
            const auto t = static_cast<size_t> (trackIndex);
            const int clamped = juce::jlimit (1, numSteps, length);
            if (trackLength[t] != clamped)
            {
                trackLength[t] = clamped;
                repaint();
            }
        }
    }

    int getTrackLength (int trackIndex) const noexcept
    {
        if (trackIndex < 0 || trackIndex >= numTracks)
            return stepsPerPage;

        return trackLength[static_cast<size_t> (trackIndex)];
    }

    void setViewMode (ViewMode mode)
    {
        if (viewMode != mode)
        {
            viewMode = mode;
            repaint();
            if (onViewChanged)
                onViewChanged (viewMode, pageOffset);
        }
    }

    ViewMode getViewMode() const noexcept { return viewMode; }

    void setPageOffset (int newOffset)
    {
        const int clamped = (newOffset >= stepsPerPage) ? stepsPerPage : 0;
        if (pageOffset != clamped)
        {
            pageOffset = clamped;
            repaint();
            if (onViewChanged)
                onViewChanged (viewMode, pageOffset);
        }
    }

    int getPageOffset() const noexcept { return pageOffset; }

    void togglePage1x16()
    {
        if (viewMode == ViewMode::View2x16)
        {
            viewMode = ViewMode::View1x16;
            pageOffset = 0;
        }
        else
        {
            pageOffset = (pageOffset == 0) ? stepsPerPage : 0;
        }

        repaint();
        if (onViewChanged)
            onViewChanged (viewMode, pageOffset);
    }

    void toggleView2x16()
    {
        viewMode = (viewMode == ViewMode::View2x16) ? ViewMode::View1x16 : ViewMode::View2x16;
        repaint();
        if (onViewChanged)
            onViewChanged (viewMode, pageOffset);
    }

    void setStepActive (int trackIndex, int stepIndex, bool active)
    {
        if (isValidIndex (trackIndex, stepIndex))
        {
            const auto t = static_cast<size_t> (trackIndex);
            const auto s = static_cast<size_t> (stepIndex);
            if (stepActive[t][s] != active)
            {
                stepActive[t][s] = active;
                repaint();
            }
        }
    }

    bool isStepActive (int trackIndex, int stepIndex) const noexcept
    {
        if (! isValidIndex (trackIndex, stepIndex))
            return false;

        return stepActive[static_cast<size_t> (trackIndex)][static_cast<size_t> (stepIndex)];
    }

    void setPlayheadStep (int trackIndex, int stepIndex)
    {
        if (trackIndex < 0 || trackIndex >= numTracks)
            return;

        const auto t = static_cast<size_t> (trackIndex);
        const int clampedStep = (stepIndex >= 0 && stepIndex < numSteps) ? stepIndex : -1;
        if (playheadStep[t] != clampedStep)
        {
            playheadStep[t] = clampedStep;
            repaint();
        }
    }

    void setOnStepToggled (StepToggledCallback cb)               { onStepToggled = std::move (cb); }
    void setOnTrackSelected (TrackSelectedCallback cb)           { onTrackSelected = std::move (cb); }
    void setOnViewChanged (ViewChangedCallback cb)               { onViewChanged = std::move (cb); }
    void setOnPitchModeToggled (PitchModeToggledCallback cb)     { onPitchModeToggled = std::move (cb); }
    void setOnTrackChannelChanged (TrackChannelChangedCallback cb) { onTrackChannelChanged = std::move (cb); }
    void setOnTrackLengthChanged (TrackLengthChangedCallback cb)   { onTrackLengthChanged = std::move (cb); }
    void setOnTrackMuteChanged (TrackMuteChangedCallback cb)       { onTrackMuteChanged = std::move (cb); }
    void setOnTrackSoloChanged (TrackSoloChangedCallback cb)       { onTrackSoloChanged = std::move (cb); }
    void setOnTrackGrooveChanged (TrackGrooveChangedCallback cb)   { onTrackGrooveChanged = std::move (cb); }

    // --- Zeichnen ---

    void paint (juce::Graphics& g) override
    {
        const int w = getWidth();
        const int h = getHeight();
        const float sx = static_cast<float> (w) / NeostepLayout::baseWidth;

        drawViewButtons (g, w, h, sx);

        if (viewMode == ViewMode::View1x16)
            draw1x16Grid (g, w, h, sx);
        else
            draw2x16Grid (g, w, h, sx);
    }

    // --- Maus-Interaktion ---

    void mouseDown (const juce::MouseEvent& event) override
    {
        const int w = getWidth();
        const int h = getHeight();

        if (layout.scaleRect (layout.view1x16Button, w, h).contains (event.position))
        {
            togglePage1x16();
            return;
        }

        if (layout.scaleRect (layout.view2x16Button, w, h).contains (event.position))
        {
            toggleView2x16();
            return;
        }

        if (viewMode == ViewMode::View1x16)
        {
            for (int t = 0; t < numTracks; ++t)
            {
                const auto& row = layout.tracks[static_cast<size_t> (t)];

                if (layout.scaleRect (row.trackSelect, w, h).contains (event.position))
                {
                    setSelectedTrack (t);
                    return;
                }

                if (layout.scaleRect (row.modePitchDrum, w, h).contains (event.position))
                {
                    const auto st = static_cast<size_t> (t);
                    const bool nextPitch = ! trackPitchMode[st];
                    trackPitchMode[st] = nextPitch;
                    repaint();
                    if (onPitchModeToggled)
                        onPitchModeToggled (t, nextPitch);
                    return;
                }

                if (layout.scaleRect (row.channel, w, h).contains (event.position))
                {
                    const auto st = static_cast<size_t> (t);
                    const int curCh = juce::jlimit (0, 16, trackMidiChannel[st]);
                    const int delta = event.mods.isShiftDown() ? -1 : 1;
                    int nextCh = curCh + delta;
                    if (nextCh > 16) nextCh = 0;
                    if (nextCh < 0)  nextCh = 16;

                    trackMidiChannel[st] = nextCh;
                    repaint();
                    if (onTrackChannelChanged)
                        onTrackChannelChanged (t, nextCh);
                    return;
                }

                if (layout.scaleRect (row.mute, w, h).contains (event.position))
                {
                    const auto st = static_cast<size_t> (t);
                    const bool nextMute = ! trackMute[st];
                    trackMute[st] = nextMute;
                    repaint();
                    if (onTrackMuteChanged)
                        onTrackMuteChanged (t, nextMute);
                    return;
                }

                if (layout.scaleRect (row.solo, w, h).contains (event.position))
                {
                    const auto st = static_cast<size_t> (t);
                    const bool nextSolo = ! trackSolo[st];
                    trackSolo[st] = nextSolo;
                    repaint();
                    if (onTrackSoloChanged)
                        onTrackSoloChanged (t, nextSolo);
                    return;
                }

                if (layout.scaleRect (row.length, w, h).contains (event.position))
                {
                    const auto st = static_cast<size_t> (t);
                    const int curLen = juce::jlimit (1, numSteps, trackLength[st]);
                    const int delta  = event.mods.isShiftDown() ? -1 : 1;
                    int nextLen = curLen + delta;
                    if (nextLen > numSteps) nextLen = 1;
                    if (nextLen < 1)        nextLen = numSteps;

                    trackLength[st] = nextLen;
                    repaint();
                    if (onTrackLengthChanged)
                        onTrackLengthChanged (t, nextLen);
                    return;
                }

                if (layout.scaleRect (row.grooveSelect, w, h).contains (event.position))
                {
                    const auto st = static_cast<size_t> (t);
                    constexpr int modeCount = 5;
                    const int delta = event.mods.isShiftDown() ? -1 : 1;
                    const int cur = static_cast<int> (trackGrooveMode[st]);
                    const int next = ((cur + delta) % modeCount + modeCount) % modeCount;
                    const auto nextMode = static_cast<NeostepX1AudioProcessor::GrooveMode> (next);

                    trackGrooveMode[st] = nextMode;
                    if (nextMode != NeostepX1AudioProcessor::GrooveMode::Off && trackGrooveAmount[st] <= 0.0001f)
                        trackGrooveAmount[st] = 0.5f;

                    repaint();
                    if (onTrackGrooveChanged)
                        onTrackGrooveChanged (t, nextMode, trackGrooveAmount[st]);
                    return;
                }

                if (layout.scaleRect (row.grooveKnob, w, h).contains (event.position))
                {
                    isDraggingGrooveKnob = true;
                    grooveDragTrack = t;
                    grooveDragStartY = event.position.y;
                    grooveDragStartAmount = trackGrooveAmount[static_cast<size_t> (t)];
                    return;
                }
            }
        }

        int hitTrack = -1;
        int hitStep  = -1;
        if (findStepAt (event.position, hitTrack, hitStep))
        {
            const auto t = static_cast<size_t> (hitTrack);
            const auto s = static_cast<size_t> (hitStep);
            const bool nextState = ! stepActive[t][s];
            dragTrack = hitTrack;
            dragPaintState = nextState;
            isDraggingSteps = true;

            setStepActive (hitTrack, hitStep, nextState);
            if (onStepToggled)
                onStepToggled (hitTrack, hitStep, nextState);
        }
    }

    void mouseDoubleClick (const juce::MouseEvent& event) override
    {
        if (viewMode != ViewMode::View1x16)
            return;

        const int w = getWidth();
        const int h = getHeight();

        for (int t = 0; t < numTracks; ++t)
        {
            const auto& row = layout.tracks[static_cast<size_t> (t)];
            if (layout.scaleRect (row.grooveKnob, w, h).contains (event.position))
            {
                const auto st = static_cast<size_t> (t);
                const float nextAmt = (trackGrooveAmount[st] > 0.01f) ? 0.0f : 0.5f;
                trackGrooveAmount[st] = nextAmt;
                if (nextAmt > 0.0f && trackGrooveMode[st] == NeostepX1AudioProcessor::GrooveMode::Off)
                    trackGrooveMode[st] = NeostepX1AudioProcessor::GrooveMode::Swing;

                repaint();
                if (onTrackGrooveChanged)
                    onTrackGrooveChanged (t, trackGrooveMode[st], nextAmt);
                return;
            }
        }
    }

    void mouseDrag (const juce::MouseEvent& event) override
    {
        if (isDraggingGrooveKnob && grooveDragTrack >= 0)
        {
            const int h = getHeight();
            const float dragRangePx = juce::jmax (40.0f, 110.0f * (static_cast<float> (h) / NeostepLayout::baseHeight));
            const float scale = event.mods.isShiftDown() ? 0.25f : 1.0f;
            const float deltaY = grooveDragStartY - event.position.y;
            const float nextAmt = juce::jlimit (0.0f, 1.0f,
                                                grooveDragStartAmount + (deltaY / dragRangePx) * scale);

            const auto st = static_cast<size_t> (grooveDragTrack);
            if (std::abs (trackGrooveAmount[st] - nextAmt) > 0.0005f)
            {
                trackGrooveAmount[st] = nextAmt;
                if (nextAmt > 0.001f && trackGrooveMode[st] == NeostepX1AudioProcessor::GrooveMode::Off)
                    trackGrooveMode[st] = NeostepX1AudioProcessor::GrooveMode::Swing;

                repaint();
                if (onTrackGrooveChanged)
                    onTrackGrooveChanged (grooveDragTrack, trackGrooveMode[st], nextAmt);
            }
            return;
        }

        if (! isDraggingSteps || dragTrack < 0)
            return;

        int hitTrack = -1;
        int hitStep  = -1;
        if (findStepAt (event.position, hitTrack, hitStep) && hitTrack == dragTrack)
        {
            const auto t = static_cast<size_t> (hitTrack);
            const auto s = static_cast<size_t> (hitStep);
            if (stepActive[t][s] != dragPaintState)
            {
                setStepActive (hitTrack, hitStep, dragPaintState);
                if (onStepToggled)
                    onStepToggled (hitTrack, hitStep, dragPaintState);
            }
        }
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        isDraggingSteps = false;
        dragTrack = -1;
        isDraggingGrooveKnob = false;
        grooveDragTrack = -1;
    }

private:
    static bool isValidIndex (int trackIndex, int stepIndex) noexcept
    {
        return trackIndex >= 0 && trackIndex < numTracks
            && stepIndex  >= 0 && stepIndex  < numSteps;
    }

    bool hasAnySolo() const noexcept
    {
        for (bool s : trackSolo)
            if (s) return true;
        return false;
    }

    static const char* getGrooveModeLabel (NeostepX1AudioProcessor::GrooveMode mode) noexcept
    {
        switch (mode)
        {
            case NeostepX1AudioProcessor::GrooveMode::Off:     return "OFF";
            case NeostepX1AudioProcessor::GrooveMode::Swing:   return "SWING";
            case NeostepX1AudioProcessor::GrooveMode::Shuffle: return "SHUFFLE";
            case NeostepX1AudioProcessor::GrooveMode::Human:   return "HUMAN";
            case NeostepX1AudioProcessor::GrooveMode::Drunk:   return "DRUNK";
        }
        return "OFF";
    }

    void drawViewButtons (juce::Graphics& g, int w, int h, float sx) const
    {
        const float btnFontH = juce::jmax (14.0f, 24.0f * sx);
        g.setFont (lookAndFeel.getRajdhaniFont (btnFontH));

        const auto r1x16 = layout.scaleRect (layout.view1x16Button, w, h);
        const auto r2x16 = layout.scaleRect (layout.view2x16Button, w, h);

        const bool active1x16 = (viewMode == ViewMode::View1x16);
        const bool active2x16 = (viewMode == ViewMode::View2x16);

        g.setColour (active1x16 ? juce::Colour (0x5500d4ff) : juce::Colour (0x22ffffff));
        g.fillRoundedRectangle (r1x16, 3.0f * sx);
        g.setColour (active1x16 ? juce::Colour (0xff00d4ff) : juce::Colour (0x66ffffff));
        g.drawRoundedRectangle (r1x16, 3.0f * sx, juce::jmax (1.0f, 1.5f * sx));

        const juce::String pageText = (pageOffset == 0) ? "1x16  1-16" : "1x16  17-32";
        g.setColour (juce::Colours::white);
        g.drawText (pageText, r1x16, juce::Justification::centred, false);

        g.setColour (active2x16 ? juce::Colour (0x55ffae00) : juce::Colour (0x22ffffff));
        g.fillRoundedRectangle (r2x16, 3.0f * sx);
        g.setColour (active2x16 ? juce::Colour (0xffffae00) : juce::Colour (0x66ffffff));
        g.drawRoundedRectangle (r2x16, 3.0f * sx, juce::jmax (1.0f, 1.5f * sx));

        g.setColour (juce::Colours::white);
        g.drawText ("2x16  1-32", r2x16, juce::Justification::centred, false);
    }

    void draw1x16Grid (juce::Graphics& g, int w, int h, float sx) const
    {
        const float stepFontH  = juce::jmax (16.0f, 32.0f * sx);
        const float trackFontH = juce::jmax (18.0f, 26.0f * sx);
        const float modeFontH  = juce::jmax (12.0f, 24.0f * sx);
        const bool anySolo = hasAnySolo();

        for (int t = 0; t < numTracks; ++t)
        {
            const auto st = static_cast<size_t> (t);
            const auto& row = layout.tracks[st];
            const bool isSelected = (t == selectedTrack);
            const bool isPitch    = trackPitchMode[st];
            const int ch          = juce::jlimit (0, 16, trackMidiChannel[st]);
            const bool isMuted    = trackMute[st];
            const bool isSoloed   = trackSolo[st];
            const bool audible    = (! isMuted) && (! anySolo || isSoloed);
            const auto grooveMode = trackGrooveMode[st];
            const float grooveAmt = juce::jlimit (0.0f, 1.0f, trackGrooveAmount[st]);
            const int activeLen   = juce::jlimit (1, numSteps, trackLength[st]);

            const auto selRect = layout.scaleRect (row.trackSelect, w, h);
            g.setFont (lookAndFeel.getRajdhaniFont (trackFontH));
            g.setColour (isSelected ? juce::Colour (0xff00d4ff) : juce::Colour (0xccffffff));
            g.drawText ("T" + juce::String (t + 1), selRect, juce::Justification::centred, false);

            // PITCH | DRUM Umschalter der Spur — nur Beschriftungsfarbe schalten
            const auto modeRect = layout.scaleRect (row.modePitchDrum, w, h);
            g.setFont (lookAndFeel.getRajdhaniFont (modeFontH));
            g.setColour (isPitch ? juce::Colour (0xff00d4ff) : juce::Colours::white);
            g.drawText (isPitch ? "PITCH" : "DRUM", modeRect, juce::Justification::centred, false);

            // MIDI-Kanal der Spur (DEF / CH 1..16) — nur Beschriftungsfarbe schalten
            const auto chRect = layout.scaleRect (row.channel, w, h);
            g.setFont (lookAndFeel.getRajdhaniFont (modeFontH));
            g.setColour (ch > 0 ? juce::Colour (0xff00d4ff) : juce::Colours::white);
            const juce::String chLabel = (ch == 0) ? "DEF" : ("CH " + juce::String (ch));
            g.drawText (chLabel, chRect, juce::Justification::centred, false);

            // Mute & Solo
            const auto muteRect = layout.scaleRect (row.mute, w, h);
            g.setFont (lookAndFeel.getRajdhaniFont (modeFontH));
            g.setColour (isMuted ? juce::Colour (0xffff5252) : juce::Colours::white);
            g.drawText ("M", muteRect, juce::Justification::centred, false);

            const auto soloRect = layout.scaleRect (row.solo, w, h);
            g.setFont (lookAndFeel.getRajdhaniFont (modeFontH));
            g.setColour (isSoloed ? juce::Colour (0xffffae00) : juce::Colours::white);
            g.drawText ("S", soloRect, juce::Justification::centred, false);

            // Track-Länge (1..32) — nur Beschriftungsfarbe schalten
            const auto lenRect = layout.scaleRect (row.length, w, h);
            g.setFont (lookAndFeel.getRajdhaniFont (modeFontH));
            g.setColour (activeLen != stepsPerPage ? juce::Colour (0xffffae00) : juce::Colours::white);
            g.drawText ("LEN: " + juce::String (activeLen), lenRect, juce::Justification::centred, false);

            // Groove-Modus & Groove-Knob
            const bool grooveActive = (grooveMode != NeostepX1AudioProcessor::GrooveMode::Off) && (grooveAmt > 0.001f);
            const auto grooveSelRect = layout.scaleRect (row.grooveSelect, w, h);
            g.setFont (lookAndFeel.getRajdhaniFont (modeFontH));
            g.setColour (grooveMode == NeostepX1AudioProcessor::GrooveMode::Drunk
                             ? juce::Colour (0xffffae00)
                             : (grooveActive ? juce::Colour (0xff00d4ff) : juce::Colours::white));
            g.drawText (getGrooveModeLabel (grooveMode), grooveSelRect, juce::Justification::centred, false);

            const auto knobRect = layout.scaleRect (row.grooveKnob, w, h);
            drawGrooveKnob (g, knobRect, grooveAmt, grooveActive, sx);

            // 16 Steps der aktuellen Page (pageOffset = 0 oder 16)
            g.setFont (lookAndFeel.getRajdhaniFont (stepFontH));
            for (int col = 0; col < stepsPerPage; ++col)
            {
                const int stepIdx = pageOffset + col;
                const auto padRect = layout.scaleRect (row.steps[static_cast<size_t> (col)], w, h);
                const bool active  = stepActive[st][static_cast<size_t> (stepIdx)];
                const bool current = (playheadStep[st] == stepIdx);
                const bool inLen   = (stepIdx < activeLen) && audible;

                drawStepPad (g, padRect, stepIdx + 1, active, current, inLen, sx);
            }
        }
    }

    void drawGrooveKnob (juce::Graphics& g,
                         juce::Rectangle<float> rect,
                         float amount,
                         bool active,
                         float sx) const
    {
        const float stroke = juce::jmax (2.0f, 3.5f * sx);
        const auto arcBounds = rect.reduced (stroke * 1.5f);
        const float startAngle = juce::MathConstants<float>::pi * 1.2f;
        const float endAngle   = juce::MathConstants<float>::pi * 2.8f;

        juce::Path trackArc;
        trackArc.addCentredArc (arcBounds.getCentreX(),
                                arcBounds.getCentreY(),
                                arcBounds.getWidth() * 0.5f,
                                arcBounds.getHeight() * 0.5f,
                                0.0f,
                                startAngle,
                                endAngle,
                                true);
        g.setColour (juce::Colour (0x33ffffff));
        g.strokePath (trackArc, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (amount > 0.001f)
        {
            const float valueAngle = startAngle + (endAngle - startAngle) * juce::jlimit (0.0f, 1.0f, amount);
            juce::Path valArc;
            valArc.addCentredArc (arcBounds.getCentreX(),
                                  arcBounds.getCentreY(),
                                  arcBounds.getWidth() * 0.5f,
                                  arcBounds.getHeight() * 0.5f,
                                  0.0f,
                                  startAngle,
                                  valueAngle,
                                  true);
            g.setColour (active ? juce::Colour (0xff00d4ff) : juce::Colour (0x88ffffff));
            g.strokePath (valArc, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        const int pct = static_cast<int> (std::round (amount * 100.0f));
        g.setColour (active ? juce::Colours::white : juce::Colour (0xccffffff));
        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (11.0f, 18.0f * sx)));
        g.drawText (juce::String (pct) + "%", rect, juce::Justification::centred, false);
    }

    void draw2x16Grid (juce::Graphics& g, int w, int h, float sx) const
    {
        const auto activeTrackIdx = static_cast<size_t> (selectedTrack);
        const int activeLen = juce::jlimit (1, numSteps, trackLength[activeTrackIdx]);
        const float stepFontH  = juce::jmax (16.0f, 32.0f * sx);
        const float trackFontH = juce::jmax (18.0f, 22.0f * sx);

        for (int outerRow : { 0, 3 })
        {
            const auto dimRect = layout.scaleRect (layout.tracks[static_cast<size_t> (outerRow)].panel, w, h);
            g.setColour (juce::Colour (0xc8080b10));
            g.fillRect (dimRect);
        }

        for (int idx = 0; idx < 2; ++idx)
        {
            const int rowIdx = idx + 1;
            const auto& targetRow = layout.tracks[static_cast<size_t> (rowIdx)];
            const int baseStep = idx * stepsPerPage;

            draw2x16TrackInfo (g, targetRow, idx, w, h, sx);

            const auto selRect = layout.scaleRect (targetRow.trackSelect, w, h);

            g.setFont (lookAndFeel.getRajdhaniFont (trackFontH));
            g.setColour (juce::Colour (0xccffffff));
            const juce::String rangeLabel = (idx == 0) ? "1-16" : "17-32";
            g.drawFittedText ("T" + juce::String (selectedTrack + 1) + "\n" + rangeLabel,
                        selRect.toNearestInt(),
                        juce::Justification::centred,
                        2);

            g.setFont (lookAndFeel.getRajdhaniFont (stepFontH));
            for (int col = 0; col < stepsPerPage; ++col)
            {
                const int stepIdx = baseStep + col;
                const auto padRect = layout.scaleRect (targetRow.steps[static_cast<size_t> (col)], w, h);
                const bool active  = stepActive[activeTrackIdx][static_cast<size_t> (stepIdx)];
                const bool current = (playheadStep[activeTrackIdx] == stepIdx);
                const bool inLen   = (stepIdx < activeLen);

                drawStepPad (g, padRect, stepIdx + 1, active, current, inLen, sx);
            }
        }
    }

    void draw2x16TrackInfo (juce::Graphics& g,
                             const NeostepLayout::TrackRow& row,
                             int halfIndex,
                             int w,
                             int h,
                             float sx) const
    {
        const auto controlsStart = layout.scaleRect (row.modePitchDrum, w, h);
        const auto firstStep     = layout.scaleRect (row.steps[0], w, h);

        juce::Rectangle<float> infoArea (controlsStart.getX() - (2.0f * sx),
                                         controlsStart.getY() - (2.0f * sx),
                                         juce::jmax (0.0f, firstStep.getX() - controlsStart.getX() - (6.0f * sx)),
                                         controlsStart.getHeight() * 2.0f + (16.0f * sx));

        g.setColour (juce::Colour (0xff0c1018));
        g.fillRoundedRectangle (infoArea, 4.0f * sx);

        g.setColour (juce::Colour (0x33ffffff));
        g.drawRoundedRectangle (infoArea, 4.0f * sx, juce::jmax (1.0f, 1.5f * sx));

        const float line1H = juce::jmax (13.0f, 20.0f * sx);
        const float line2H = juce::jmax (12.0f, 17.0f * sx);

        auto topHalf    = infoArea.removeFromTop (infoArea.getHeight() * 0.5f).reduced (8.0f * sx, 4.0f * sx);
        auto bottomHalf = infoArea.reduced (8.0f * sx, 4.0f * sx);

        if (halfIndex == 0)
        {
            g.setColour (juce::Colour (0xffffae00));
            g.setFont (lookAndFeel.getRajdhaniFont (line1H));
            g.drawText ("TRACK " + juce::String (selectedTrack + 1) + " · PAGE A (1-16)",
                        topHalf, juce::Justification::centredLeft, false);

            g.setColour (juce::Colour (0xb8ffffff));
            g.setFont (lookAndFeel.getRajdhaniFont (line2H));
            g.drawText ("TRACK CONTROLS LOCKED IN 2x16 MODE",
                        bottomHalf, juce::Justification::centredLeft, false);
        }
        else
        {
            g.setColour (juce::Colour (0xffffae00));
            g.setFont (lookAndFeel.getRajdhaniFont (line1H));
            g.drawText ("TRACK " + juce::String (selectedTrack + 1) + " · PAGE B (17-32)",
                        topHalf, juce::Justification::centredLeft, false);

            g.setColour (juce::Colour (0xb8ffffff));
            g.setFont (lookAndFeel.getRajdhaniFont (line2H));
            g.drawText ("CLICK OR DRAG STEPS TO TOGGLE",
                        bottomHalf, juce::Justification::centredLeft, false);
        }
    }

    static void drawStepPad (juce::Graphics& g,
                             juce::Rectangle<float> padRect,
                             int stepNumber,
                             bool active,
                             bool current,
                             bool inLen,
                             float sx)
    {
        const float cornerRadius = 10.0f * sx;

        if (active)
        {
            g.setColour (juce::Colour (inLen ? 0x8800c8ff : 0x3800c8ff));
            g.fillRoundedRectangle (padRect.reduced (1.5f), cornerRadius);

            g.setColour (juce::Colour (inLen ? 0xff0088cc : 0x550088cc));
            g.drawRoundedRectangle (padRect.reduced (1.5f), cornerRadius, juce::jmax (1.5f, 2.4f * sx));
        }

        if (! inLen)
        {
            g.setColour (juce::Colour (0x88080b10));
            g.fillRoundedRectangle (padRect.reduced (1.5f), cornerRadius);
        }

        if (current)
        {
            const float borderThickness = juce::jmax (1.5f, 2.2f * sx);
            g.setColour (juce::Colour (0xffff9900));
            g.drawRoundedRectangle (padRect, cornerRadius, borderThickness);
        }

        g.setColour (inLen ? juce::Colours::black : juce::Colour (0x77000000));
        g.drawText (juce::String (stepNumber),
                    padRect,
                    juce::Justification::centred,
                    false);
    }

    bool findStepAt (juce::Point<float> pos, int& outTrack, int& outStep) const noexcept
    {
        const int w = getWidth();
        const int h = getHeight();

        if (viewMode == ViewMode::View1x16)
        {
            for (int t = 0; t < numTracks; ++t)
            {
                const auto& row = layout.tracks[static_cast<size_t> (t)];
                for (int col = 0; col < stepsPerPage; ++col)
                {
                    const auto rect = layout.scaleRect (row.steps[static_cast<size_t> (col)], w, h);
                    if (rect.contains (pos))
                    {
                        outTrack = t;
                        outStep  = pageOffset + col;
                        return true;
                    }
                }
            }
        }
        else
        {
            for (int idx = 0; idx < 2; ++idx)
            {
                const int rowIdx = idx + 1;
                const auto& row = layout.tracks[static_cast<size_t> (rowIdx)];
                for (int col = 0; col < stepsPerPage; ++col)
                {
                    const auto rect = layout.scaleRect (row.steps[static_cast<size_t> (col)], w, h);
                    if (rect.contains (pos))
                    {
                        outTrack = selectedTrack;
                        outStep  = idx * stepsPerPage + col;
                        return true;
                    }
                }
            }
        }

        return false;
    }

    const NeostepLayout& layout;
    const NeostepLookAndFeel& lookAndFeel;

    std::array<std::array<bool, numSteps>, numTracks> stepActive {};
    std::array<bool, numTracks> trackPitchMode {};
    std::array<int, numTracks> trackMidiChannel {};
    std::array<bool, numTracks> trackMute {};
    std::array<bool, numTracks> trackSolo {};
    std::array<NeostepX1AudioProcessor::GrooveMode, numTracks> trackGrooveMode {};
    std::array<float, numTracks> trackGrooveAmount {};
    std::array<int, numTracks> trackLength {};
    std::array<int, numTracks> playheadStep {};

    int selectedTrack = 0;
    int pageOffset    = 0; // 0 = Steps 1..16, 16 = Steps 17..32
    ViewMode viewMode = ViewMode::View1x16;

    bool isDraggingSteps = false;
    int dragTrack        = -1;
    bool dragPaintState  = false;

    bool isDraggingGrooveKnob = false;
    int grooveDragTrack       = -1;
    float grooveDragStartY    = 0.0f;
    float grooveDragStartAmount = 0.0f;

    StepToggledCallback onStepToggled;
    TrackSelectedCallback onTrackSelected;
    ViewChangedCallback onViewChanged;
    PitchModeToggledCallback onPitchModeToggled;
    TrackChannelChangedCallback onTrackChannelChanged;
    TrackLengthChangedCallback onTrackLengthChanged;
    TrackMuteChangedCallback onTrackMuteChanged;
    TrackSoloChangedCallback onTrackSoloChanged;
    TrackGrooveChangedCallback onTrackGrooveChanged;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StepGridOverlay)
};
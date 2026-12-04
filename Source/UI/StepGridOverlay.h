#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <functional>
#include "NeostepLayout.h"
#include "NeostepLookAndFeel.h"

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

    using StepToggledCallback   = std::function<void (int trackIndex, int stepIndex, bool isActive)>;
    using TrackSelectedCallback = std::function<void (int trackIndex)>;
    using ViewChangedCallback   = std::function<void (ViewMode mode, int pageOffset)>;

    StepGridOverlay (const NeostepLayout& layoutRef, const NeostepLookAndFeel& lookAndFeelRef)
        : layout (layoutRef), lookAndFeel (lookAndFeelRef)
    {
        setInterceptsMouseClicks (true, false);

        for (auto& track : stepActive)
            track.fill (false);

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

    void setOnStepToggled (StepToggledCallback cb)     { onStepToggled = std::move (cb); }
    void setOnTrackSelected (TrackSelectedCallback cb) { onTrackSelected = std::move (cb); }
    void setOnViewChanged (ViewChangedCallback cb)     { onViewChanged = std::move (cb); }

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

        // 1. View-Buttons oben rechts (1x16 / 2x16)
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

        // 2. Track-Auswahl links (nur im 1x16-Modus aktiv)
        if (viewMode == ViewMode::View1x16)
        {
            for (int t = 0; t < numTracks; ++t)
            {
                const auto selRect = layout.scaleRect (layout.tracks[static_cast<size_t> (t)].trackSelect, w, h);
                if (selRect.contains (event.position))
                {
                    setSelectedTrack (t);
                    return;
                }
            }
        }

        // 3. Step-Pads (abhängig vom aktiven View-Modus)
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

    void mouseDrag (const juce::MouseEvent& event) override
    {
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
    }

private:
    static bool isValidIndex (int trackIndex, int stepIndex) noexcept
    {
        return trackIndex >= 0 && trackIndex < numTracks
            && stepIndex  >= 0 && stepIndex  < numSteps;
    }

    void drawViewButtons (juce::Graphics& g, int w, int h, float sx) const
    {
        const float btnFontH = juce::jmax (13.0f, 19.0f * sx);
        g.setFont (lookAndFeel.getRajdhaniFont (btnFontH));

        const auto r1x16 = layout.scaleRect (layout.view1x16Button, w, h);
        const auto r2x16 = layout.scaleRect (layout.view2x16Button, w, h);

        const bool active1x16 = (viewMode == ViewMode::View1x16);
        const bool active2x16 = (viewMode == ViewMode::View2x16);

        // Button 1: 1x16 (schaltet Page 1-16 / 17-32 für alle 4 Tracks)
        g.setColour (active1x16 ? juce::Colour (0x5500d4ff) : juce::Colour (0x22ffffff));
        g.fillRoundedRectangle (r1x16, 3.0f * sx);
        g.setColour (active1x16 ? juce::Colour (0xff00d4ff) : juce::Colour (0x66ffffff));
        g.drawRoundedRectangle (r1x16, 3.0f * sx, juce::jmax (1.0f, 1.5f * sx));

        const juce::String pageText = (pageOffset == 0) ? "1x16  1-16" : "1x16  17-32";
        g.setColour (juce::Colours::white);
        g.drawText (pageText, r1x16, juce::Justification::centred, false);

        // Button 2: 2x16 (schaltet ausgewählten Track auf 1-32 über mittlere 2 Reihen)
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

        for (int t = 0; t < numTracks; ++t)
        {
            const auto st = static_cast<size_t> (t);
            const auto& row = layout.tracks[st];
            const bool isSelected = (t == selectedTrack);

            const auto selRect = layout.scaleRect (row.trackSelect, w, h);
            g.setFont (lookAndFeel.getRajdhaniFont (trackFontH));
            g.setColour (isSelected ? juce::Colour (0xff00d4ff) : juce::Colour (0xccffffff));
            g.drawText ("T" + juce::String (t + 1), selRect, juce::Justification::centred, false);

            // 16 Steps der aktuellen Page (pageOffset = 0 oder 16)
            g.setFont (lookAndFeel.getRajdhaniFont (stepFontH));
            for (int col = 0; col < stepsPerPage; ++col)
            {
                const int stepIdx = pageOffset + col;
                const auto padRect = layout.scaleRect (row.steps[static_cast<size_t> (col)], w, h);
                const bool active  = stepActive[st][static_cast<size_t> (stepIdx)];
                const bool current = (playheadStep[st] == stepIdx);

                drawStepPad (g, padRect, stepIdx + 1, active, current, sx);
            }
        }
    }

    void draw2x16Grid (juce::Graphics& g, int w, int h, float sx) const
    {
        const auto activeTrackIdx = static_cast<size_t> (selectedTrack);
        const float stepFontH  = juce::jmax (16.0f, 32.0f * sx);
        const float trackFontH = juce::jmax (18.0f, 22.0f * sx);

        // Äußere Reihen (row 0 = oben, row 3 = unten) komplett abblenden
        for (int outerRow : { 0, 3 })
        {
            const auto dimRect = layout.scaleRect (layout.tracks[static_cast<size_t> (outerRow)].panel, w, h);
            g.setColour (juce::Colour (0xc8080b10));
            g.fillRect (dimRect);
        }

        // Mittlere 2 Reihen (row 1 = Steps 1..16, row 2 = Steps 17..32) für den ausgewählten Track
        for (int idx = 0; idx < 2; ++idx)
        {
            const int rowIdx = idx + 1; // 1 bzw. 2
            const auto& targetRow = layout.tracks[static_cast<size_t> (rowIdx)];
            const int baseStep = idx * stepsPerPage; // 0 bzw. 16

            // Track-Controls komplett ausblenden und stattdessen Kontext-Info anzeigen
            draw2x16TrackInfo (g, targetRow, idx, w, h, sx);

            const auto selRect = layout.scaleRect (targetRow.trackSelect, w, h);

            g.setFont (lookAndFeel.getRajdhaniFont (trackFontH));
            g.setColour (juce::Colour (0xccffffff));
            const juce::String rangeLabel = (idx == 0) ? "1-16" : "17-32";
            g.drawText ("T" + juce::String (selectedTrack + 1) + "\n" + rangeLabel,
                        selRect,
                        juce::Justification::centred,
                        false);

            // Steps 1..16 bzw. 17..32 des ausgewählten Tracks zeichnen
            g.setFont (lookAndFeel.getRajdhaniFont (stepFontH));
            for (int col = 0; col < stepsPerPage; ++col)
            {
                const int stepIdx = baseStep + col;
                const auto padRect = layout.scaleRect (targetRow.steps[static_cast<size_t> (col)], w, h);
                const bool active  = stepActive[activeTrackIdx][static_cast<size_t> (stepIdx)];
                const bool current = (playheadStep[activeTrackIdx] == stepIdx);

                drawStepPad (g, padRect, stepIdx + 1, active, current, sx);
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
        // Bereich von den Track-Controls (ab modePitchDrum) bis knapp vor das erste Step-Pad deckend füllen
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

        g.setColour (juce::Colour (0xffffae00));
        g.setFont (lookAndFeel.getRajdhaniFont (line1H));

        g.setColour (juce::Colours::white);
        g.setFont (lookAndFeel.getRajdhaniFont (line2H));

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

    void dimUnusedTrackControls (juce::Graphics& g,
                                 const NeostepLayout::TrackRow& row,
                                 int w,
                                 int h) const
    {
        g.setColour (juce::Colour (0xb8080b10));

        const juce::Rectangle<float> unused[] = {
            row.modePitchDrum,
            row.channel,
            row.mute,
            row.solo,
            row.length,
            row.grooveSelect,
            row.grooveKnob
        };

        for (const auto& r : unused)
            g.fillRect (layout.scaleRect (r, w, h).expanded (2.0f));
    }

    static void drawStepPad (juce::Graphics& g,
                             juce::Rectangle<float> padRect,
                             int stepNumber,
                             bool active,
                             bool current,
                             float sx)
    {
        const float cornerRadius = 10.0f * sx;

        if (active)
        {
            // Kräftigere Cyan-Füllung + satter Rahmen für helle Gummipads
            g.setColour (juce::Colour (0x8800c8ff));
            g.fillRoundedRectangle (padRect.reduced (1.5f), cornerRadius);

            g.setColour (juce::Colour (0xff0088cc));
            g.drawRoundedRectangle (padRect.reduced (1.5f), cornerRadius, juce::jmax (1.5f, 2.4f * sx));
        }

        if (current)
        {
            const float borderThickness = juce::jmax (1.5f, 2.2f * sx);
            g.setColour (juce::Colour (0xffff9900));
            g.drawRoundedRectangle (padRect, cornerRadius, borderThickness);
        }

        g.setColour (juce::Colours::black);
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
        else // View2x16: mittlere 2 Reihen (row 1 = 1..16, row 2 = 17..32) für ausgewählten Track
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
    std::array<int, numTracks> playheadStep {};

    int selectedTrack = 0;
    int pageOffset    = 0; // 0 = Steps 1..16, 16 = Steps 17..32
    ViewMode viewMode = ViewMode::View1x16;

    bool isDraggingSteps = false;
    int dragTrack        = -1;
    bool dragPaintState  = false;

    StepToggledCallback onStepToggled;
    TrackSelectedCallback onTrackSelected;
    ViewChangedCallback onViewChanged;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StepGridOverlay)
};
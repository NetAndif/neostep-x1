#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <cmath>
#include "NeostepLayout.h"
#include "NeostepLookAndFeel.h"
#include "StepGridOverlay.h"
#include "../PluginProcessor.h"

class ParameterLanesOverlay : public juce::Component
{
public:
    enum class LaneTab
    {
        Pitch,
        Velocity,
        Gate,
        Prob,
        Cc1,
        Cc2
    };

    ParameterLanesOverlay (NeostepX1AudioProcessor& proc,
                           const NeostepLayout& layoutRef,
                           const NeostepLookAndFeel& lookAndFeelRef)
        : audioProcessor (proc), layout (layoutRef), lookAndFeel (lookAndFeelRef)
    {
        setInterceptsMouseClicks (true, true);
    }

    ~ParameterLanesOverlay() override
    {
        closeValueEditor (false);
    }

    void setGridViewState (StepGridOverlay::ViewMode mode, int newPageOffset)
    {
        const int clampedOffset = (newPageOffset >= StepGridOverlay::stepsPerPage)
                                    ? StepGridOverlay::stepsPerPage
                                    : 0;
        if (viewMode != mode || pageOffset != clampedOffset)
        {
            closeValueEditor (true);
            viewMode = mode;
            pageOffset = clampedOffset;
            repaint();
        }
    }

    void refreshFromProcessor()
    {
        const int track = audioProcessor.getSelectedTrack();
        const bool isPitch = audioProcessor.isTrackPitchMode (track);
        const auto rev = audioProcessor.getStateRevision();

        if (track != lastTrack || isPitch != lastTrackPitch || rev != lastRev)
        {
            lastTrack = track;
            lastTrackPitch = isPitch;
            lastRev = rev;
            repaint();
        }
    }

    void resized() override
    {
        if (valueEditor != nullptr && editingLane != 0)
        {
            const int w = getWidth();
            const int h = getHeight();
            const auto panelRect = layout.scaleRect (editingLane == 1 ? layout.lane1Panel : layout.lane2Panel, w, h);
            const float sy = static_cast<float> (h) / NeostepLayout::baseHeight;
            const int track = audioProcessor.getSelectedTrack();
            const int totalLen = juce::jlimit (1, StepGridOverlay::numSteps, audioProcessor.getTrackLength (track));
            const int laneOffset = getLaneStepOffset (editingLane, totalLen);
            const int visibleSteps = getVisibleStepCountForOffset (totalLen, laneOffset);
            const int localCol = juce::jlimit (0, juce::jmax (0, visibleSteps - 1), editingStep - laneOffset);
            valueEditor->setBounds (getStepCellRect (panelRect, sy, juce::jmax (1, visibleSteps), localCol).toNearestInt());
        }
    }

    bool hitTest (int x, int y) override
    {
        if (valueEditor != nullptr && valueEditor->isVisible())
            return true;

        const int w = getWidth();
        const int h = getHeight();
        if (w <= 0 || h <= 0)
            return false;

        const juce::Point<float> pt (static_cast<float> (x), static_cast<float> (y));
        return layout.scaleRect (layout.lane1Panel, w, h).contains (pt)
            || layout.scaleRect (layout.lane2Panel, w, h).contains (pt);
    }

    void paint (juce::Graphics& g) override
    {
        const int w = getWidth();
        const int h = getHeight();
        if (w <= 0 || h <= 0)
            return;

        const float sy = static_cast<float> (h) / NeostepLayout::baseHeight;
        const int track = audioProcessor.getSelectedTrack();
        const bool isPitch = audioProcessor.isTrackPitchMode (track);
        const int totalLen = juce::jlimit (1, StepGridOverlay::numSteps, audioProcessor.getTrackLength (track));

        const int lane1Offset = getLaneStepOffset (1, totalLen);
        const int lane2Offset = getLaneStepOffset (2, totalLen);
        const LaneTab effectiveLane2Tab = (viewMode == StepGridOverlay::ViewMode::View2x16) ? lane1Tab : lane2Tab;

        paintSingleLane (g, layout.scaleRect (layout.lane1Panel, w, h), lane1Tab, track, isPitch, totalLen, lane1Offset, sy, 1);
        paintSingleLane (g, layout.scaleRect (layout.lane2Panel, w, h), effectiveLane2Tab, track, isPitch, totalLen, lane2Offset, sy, 2);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (valueEditor != nullptr)
            closeValueEditor (true);

        const int w = getWidth();
        const int h = getHeight();
        const auto l1 = layout.scaleRect (layout.lane1Panel, w, h);
        const auto l2 = layout.scaleRect (layout.lane2Panel, w, h);

        if (l1.contains (e.position))
        {
            activeDragLane = 1;
            handleLaneInteraction (l1, 1, e, true);
        }
        else if (l2.contains (e.position))
        {
            activeDragLane = 2;
            handleLaneInteraction (l2, 2, e, true);
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (valueEditor != nullptr)
            return;

        const int w = getWidth();
        const int h = getHeight();
        if (activeDragLane == 1)
            handleLaneInteraction (layout.scaleRect (layout.lane1Panel, w, h), 1, e, false);
        else if (activeDragLane == 2)
            handleLaneInteraction (layout.scaleRect (layout.lane2Panel, w, h), 2, e, false);
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        activeDragLane = 0;
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int w = getWidth();
        const int h = getHeight();
        const float sy = static_cast<float> (h) / NeostepLayout::baseHeight;
        const int track = audioProcessor.getSelectedTrack();
        const int totalLen = juce::jlimit (1, StepGridOverlay::numSteps, audioProcessor.getTrackLength (track));

        const auto l1 = layout.scaleRect (layout.lane1Panel, w, h);
        const auto l2 = layout.scaleRect (layout.lane2Panel, w, h);

        int laneIndex = 0;
        juce::Rectangle<float> panelRect;
        LaneTab tab = LaneTab::Velocity;

        if (l1.contains (e.position))
        {
            laneIndex = 1;
            panelRect = l1;
            tab = lane1Tab;
        }
        else if (l2.contains (e.position))
        {
            laneIndex = 2;
            panelRect = l2;
            tab = (viewMode == StepGridOverlay::ViewMode::View2x16) ? lane1Tab : lane2Tab;
        }
        else
        {
            return;
        }

        const int laneOffset = getLaneStepOffset (laneIndex, totalLen);
        const int visibleSteps = getVisibleStepCountForOffset (totalLen, laneOffset);
        if (visibleSteps <= 0)
            return;

        const auto barsRect = getBarsArea (panelRect, sy);
        if (! barsRect.contains (e.position))
            return;

        const float stepW = barsRect.getWidth() / static_cast<float> (visibleSteps);
        const int localCol = juce::jlimit (0, visibleSteps - 1,
                                          static_cast<int> ((e.position.x - barsRect.getX()) / stepW));
        const int absStep = laneOffset + localCol;

        openValueEditor (laneIndex, tab, track, absStep,
                         getStepCellRect (panelRect, sy, visibleSteps, localCol));
    }

private:
    static constexpr std::array<LaneTab, 6> allTabs {
        LaneTab::Pitch, LaneTab::Velocity, LaneTab::Gate, LaneTab::Prob, LaneTab::Cc1, LaneTab::Cc2
    };

    int getLaneStepOffset (int laneNumber, int totalTrackLength) const noexcept
    {
        if (viewMode == StepGridOverlay::ViewMode::View2x16)
            return (laneNumber == 1) ? 0 : StepGridOverlay::stepsPerPage;

        if (totalTrackLength > StepGridOverlay::stepsPerPage)
            return (laneNumber == 1) ? 0 : StepGridOverlay::stepsPerPage;

        return pageOffset;
    }

    static int getVisibleStepCountForOffset (int totalTrackLength, int offset) noexcept
    {
        return juce::jlimit (0, StepGridOverlay::stepsPerPage, totalTrackLength - offset);
    }

    static const char* getTabName (LaneTab tab) noexcept
    {
        switch (tab)
        {
            case LaneTab::Pitch:    return "PITCH";
            case LaneTab::Velocity: return "VEL";
            case LaneTab::Gate:     return "GATE";
            case LaneTab::Prob:     return "PROB";
            case LaneTab::Cc1:      return "CC1";
            case LaneTab::Cc2:      return "CC2";
        }
        return "VEL";
    }

    static std::array<juce::Rectangle<float>, 6> getTabRects (juce::Rectangle<float> panelRect, float sy)
    {
        std::array<juce::Rectangle<float>, 6> rects;
        float x = panelRect.getX() + 270.0f * (panelRect.getWidth() / 1332.0f);
        const float y = panelRect.getY() + 12.0f * sy;
        const float tabW = 72.0f * (panelRect.getWidth() / 1332.0f);
        const float tabH = 34.0f * sy;
        const float gap  = 8.0f * (panelRect.getWidth() / 1332.0f);

        for (size_t i = 0; i < rects.size(); ++i)
        {
            rects[i] = { x, y, tabW, tabH };
            x += tabW + gap;
        }
        return rects;
    }

    static juce::Rectangle<float> getBarsArea (juce::Rectangle<float> panelRect, float sy)
    {
        const float top = panelRect.getY() + 66.0f * sy;
        const float bottom = panelRect.getBottom() - 14.0f * sy;
        return { panelRect.getX() + 16.0f * sy,
                 top,
                 juce::jmax (10.0f, panelRect.getWidth() - 32.0f * sy),
                 juce::jmax (10.0f, bottom - top) };
    }

    static juce::Rectangle<float> getStepCellRect (juce::Rectangle<float> panelRect,
                                                   float sy,
                                                   int stepCount,
                                                   int localCol)
    {
        const auto barsRect = getBarsArea (panelRect, sy);
        const float stepW = barsRect.getWidth() / static_cast<float> (juce::jmax (1, stepCount));
        const float sx = barsRect.getX() + static_cast<float> (localCol) * stepW;
        return { sx + 2.0f, barsRect.getY(), juce::jmax (2.0f, stepW - 4.0f), barsRect.getHeight() };
    }

    static int parseNoteString (const juce::String& raw)
    {
        const juce::String s = raw.trim();
        if (s.isEmpty())
            return -1;

        bool allDigits = true;
        for (int i = 0; i < s.length(); ++i)
        {
            if (! juce::CharacterFunctions::isDigit (s[i]))
            {
                allDigits = false;
                break;
            }
        }
        if (allDigits)
            return juce::jlimit (0, 127, s.getIntValue());

        const juce::String upper = s.toUpperCase();
        int idx = 0;
        int semitone = -1;
        switch (upper[idx])
        {
            case 'C': semitone = 0;  break;
            case 'D': semitone = 2;  break;
            case 'E': semitone = 4;  break;
            case 'F': semitone = 5;  break;
            case 'G': semitone = 7;  break;
            case 'A': semitone = 9;  break;
            case 'B':
            case 'H': semitone = 11; break;
            default:  return -1;
        }
        ++idx;

        if (idx < upper.length())
        {
            if (upper[idx] == '#' || upper[idx] == '+')
            {
                semitone = (semitone + 1) % 12;
                ++idx;
            }
            else if (upper[idx] == 'B' && idx + 1 < upper.length()
                     && (juce::CharacterFunctions::isDigit (upper[idx + 1]) || upper[idx + 1] == '-'))
            {
                semitone = (semitone + 11) % 12;
                ++idx;
            }
        }

        const juce::String octStr = upper.substring (idx).trim();
        if (octStr.isEmpty())
            return -1;

        const int octave = octStr.getIntValue();
        const int midiNote = (octave + 2) * 12 + semitone;
        return juce::jlimit (0, 127, midiNote);
    }

    void openValueEditor (int laneIndex,
                          LaneTab tab,
                          int track,
                          int absStepIdx,
                          juce::Rectangle<float> cellRect)
    {
        closeValueEditor (false);

        const float sy = static_cast<float> (getHeight()) / NeostepLayout::baseHeight;
        auto editor = std::make_unique<juce::TextEditor>();
        editor->setBounds (cellRect.toNearestInt());
        editor->setJustification (juce::Justification::centred);
        editor->setFont (lookAndFeel.getRajdhaniFont (juce::jmax (10.0f, 22.0f * sy)));
        editor->setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0c121d));
        editor->setColour (juce::TextEditor::textColourId, juce::Colour (0xffffffff));
        editor->setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff00d4ff));
        editor->setColour (juce::TextEditor::focusedOutlineColourId, juce::Colour (0xff00d4ff));

        juce::String initialText;
        if (tab == LaneTab::Pitch)
            initialText = juce::MidiMessage::getMidiNoteName (audioProcessor.getStepPitch (track, absStepIdx), true, true, 3);
        else if (tab == LaneTab::Velocity)
            initialText = juce::String (audioProcessor.getStepVelocity (track, absStepIdx));
        else if (tab == LaneTab::Gate)
            initialText = juce::String (static_cast<int> (std::round (audioProcessor.getStepGate (track, absStepIdx) * 100.0f)));
        else if (tab == LaneTab::Prob)
            initialText = juce::String (static_cast<int> (std::round (audioProcessor.getStepProb (track, absStepIdx) * 100.0f)));
        else if (tab == LaneTab::Cc1)
            initialText = juce::String (audioProcessor.getStepCc1 (track, absStepIdx));
        else if (tab == LaneTab::Cc2)
            initialText = juce::String (audioProcessor.getStepCc2 (track, absStepIdx));

        editor->setText (initialText, false);
        editor->selectAll();

        editingLane = laneIndex;
        editingTab = tab;
        editingTrack = track;
        editingStep = absStepIdx;

        editor->onReturnKey = [this] { closeValueEditor (true); };
        editor->onEscapeKey = [this] { closeValueEditor (false); };
        editor->onFocusLost = [this] { closeValueEditor (true); };

        addAndMakeVisible (*editor);
        editor->grabKeyboardFocus();
        valueEditor = std::move (editor);
        repaint();
    }

    void closeValueEditor (bool commitValue)
    {
        if (valueEditor == nullptr)
            return;

        auto editor = std::move (valueEditor);
        editor->onReturnKey = nullptr;
        editor->onEscapeKey = nullptr;
        editor->onFocusLost = nullptr;

        if (commitValue)
        {
            const juce::String raw = editor->getText().trim();
            if (raw.isNotEmpty())
            {
                if (editingTab == LaneTab::Pitch)
                {
                    const int parsedNote = parseNoteString (raw);
                    if (parsedNote >= 0)
                        audioProcessor.setStepPitch (editingTrack, editingStep, parsedNote);
                }
                else if (editingTab == LaneTab::Velocity)
                {
                    const int v = raw.removeCharacters ("%").getIntValue();
                    audioProcessor.setStepVelocity (editingTrack, editingStep, juce::jlimit (1, 127, v));
                }
                else if (editingTab == LaneTab::Gate)
                {
                    const bool hasPercent = raw.containsChar ('%');
                    double val = raw.removeCharacters ("%").getDoubleValue();
                    if (! hasPercent && val > 0.0 && val <= 1.0)
                        val *= 100.0;
                    audioProcessor.setStepGate (editingTrack, editingStep,
                                                juce::jlimit (0.05f, 1.0f, static_cast<float> (val / 100.0)));
                }
                else if (editingTab == LaneTab::Prob)
                {
                    const bool hasPercent = raw.containsChar ('%');
                    double val = raw.removeCharacters ("%").getDoubleValue();
                    if (! hasPercent && val > 0.0 && val <= 1.0)
                        val *= 100.0;
                    audioProcessor.setStepProb (editingTrack, editingStep,
                                                juce::jlimit (0.0f, 1.0f, static_cast<float> (val / 100.0)));
                }
                else if (editingTab == LaneTab::Cc1)
                {
                    const int cVal = raw.removeCharacters ("%").getIntValue();
                    audioProcessor.setStepCc1 (editingTrack, editingStep, juce::jlimit (0, 127, cVal));
                }
                else if (editingTab == LaneTab::Cc2)
                {
                    const int cVal = raw.removeCharacters ("%").getIntValue();
                    audioProcessor.setStepCc2 (editingTrack, editingStep, juce::jlimit (0, 127, cVal));
                }
            }
        }

        editingLane = 0;
        removeChildComponent (editor.get());
        repaint();
    }

    void paintSingleLane (juce::Graphics& g,
                          juce::Rectangle<float> panelRect,
                          LaneTab activeTab,
                          int track,
                          bool isPitchMode,
                          int totalTrackLength,
                          int stepOffset,
                          float sy,
                          int laneNumber)
    {
        juce::ignoreUnused (isPitchMode);

        const juce::Colour cyanCol  (0xff00d4ff);
        const juce::Colour amberCol (0xffffae00);
        const juce::Colour whiteCol (0xffffffff);
        const juce::Colour dimCol   (0xff6e7781);
        const juce::Colour barBg    (0xff141b26);

        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (10.0f, 24.0f * sy)));
        const auto tabs = getTabRects (panelRect, sy);

        for (size_t i = 0; i < allTabs.size(); ++i)
        {
            const auto tab = allTabs[i];
            const bool isSelected = (tab == activeTab);

            g.setColour (isSelected ? cyanCol : whiteCol);
            g.drawText (getTabName (tab), tabs[i], juce::Justification::centred, false);
        }

        const bool showRangeTag = (viewMode == StepGridOverlay::ViewMode::View2x16)
                               || (totalTrackLength > StepGridOverlay::stepsPerPage);
        if (showRangeTag)
        {
            const auto lastTab = tabs.back();
            juce::Rectangle<float> rangeTag (lastTab.getRight() + 14.0f * sy,
                                             lastTab.getY(),
                                             juce::jmax (40.0f, panelRect.getRight() - lastTab.getRight() - 26.0f * sy),
                                             lastTab.getHeight());
            g.setColour (amberCol);
            g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (10.0f, 20.0f * sy)));
            g.drawText (stepOffset >= StepGridOverlay::stepsPerPage ? "STEPS 17-32" : "STEPS 1-16",
                        rangeTag,
                        juce::Justification::centredRight,
                        false);
        }

        const auto barsRect = getBarsArea (panelRect, sy);
        const int visibleSteps = getVisibleStepCountForOffset (totalTrackLength, stepOffset);

        if (visibleSteps <= 0)
        {
            g.setColour (barBg.withAlpha (0.55f));
            g.fillRoundedRectangle (barsRect, 3.0f);
            g.setColour (dimCol);
            g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (10.0f, 20.0f * sy)));
            g.drawText ("STEPS 17-32 INACTIVE (TRACK LEN " + juce::String (totalTrackLength) + ")",
                        barsRect,
                        juce::Justification::centred,
                        false);
            return;
        }

        for (int col = 0; col < visibleSteps; ++col)
        {
            const int absStep = stepOffset + col;
            if (valueEditor != nullptr && editingLane == laneNumber && editingStep == absStep)
                continue;

            const auto cell = getStepCellRect (panelRect, sy, visibleSteps, col);
            const bool active = audioProcessor.isStepActive (track, absStep);

            g.setColour (barBg);
            g.fillRoundedRectangle (cell, 3.0f);

            float normVal = 0.0f;
            juce::String valueLabel;

            if (activeTab == LaneTab::Pitch)
            {
                const int note = audioProcessor.getStepPitch (track, absStep);
                normVal = juce::jlimit (0.0f, 1.0f, static_cast<float> (note) / 127.0f);
                valueLabel = juce::MidiMessage::getMidiNoteName (note, true, true, 3);
            }
            else if (activeTab == LaneTab::Gate)
            {
                const float gate = audioProcessor.getStepGate (track, absStep);
                normVal = juce::jlimit (0.0f, 1.0f, gate);
                valueLabel = juce::String (static_cast<int> (std::round (gate * 100.0f))) + "%";
            }
            else if (activeTab == LaneTab::Prob)
            {
                const float prob = audioProcessor.getStepProb (track, absStep);
                normVal = juce::jlimit (0.0f, 1.0f, prob);
                valueLabel = juce::String (static_cast<int> (std::round (prob * 100.0f))) + "%";
            }
            else if (activeTab == LaneTab::Velocity)
            {
                const int vel = audioProcessor.getStepVelocity (track, absStep);
                normVal = juce::jlimit (0.0f, 1.0f, static_cast<float> (vel) / 127.0f);
                valueLabel = juce::String (vel);
            }
            else if (activeTab == LaneTab::Cc1)
            {
                const int c1 = audioProcessor.getStepCc1 (track, absStep);
                normVal = juce::jlimit (0.0f, 1.0f, static_cast<float> (c1) / 127.0f);
                valueLabel = juce::String (c1);
            }
            else if (activeTab == LaneTab::Cc2)
            {
                const int c2 = audioProcessor.getStepCc2 (track, absStep);
                normVal = juce::jlimit (0.0f, 1.0f, static_cast<float> (c2) / 127.0f);
                valueLabel = juce::String (c2);
            }

            const float fillH = cell.getHeight() * normVal;
            const juce::Rectangle<float> fillRect (cell.getX(), cell.getBottom() - fillH, cell.getWidth(), fillH);
            g.setColour (active ? cyanCol.withAlpha (0.65f) : dimCol.withAlpha (0.30f));
            g.fillRoundedRectangle (fillRect, 3.0f);

            g.setColour (whiteCol);
            g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (10.0f, 24.0f * sy)));
            g.drawText (valueLabel, cell.reduced (2.0f), juce::Justification::centred, false);
        }
    }

    void handleLaneInteraction (juce::Rectangle<float> panelRect,
                               int laneNumber,
                               const juce::MouseEvent& e,
                               bool isClick)
    {
        const float sy = static_cast<float> (getHeight()) / NeostepLayout::baseHeight;
        const int track = audioProcessor.getSelectedTrack();
        LaneTab& targetTab = (viewMode == StepGridOverlay::ViewMode::View2x16 || laneNumber == 1)
                                ? lane1Tab
                                : lane2Tab;

        if (isClick)
        {
            const auto tabs = getTabRects (panelRect, sy);
            for (size_t i = 0; i < allTabs.size(); ++i)
            {
                const auto tab = allTabs[i];
                if (tabs[i].contains (e.position))
                {
                    targetTab = tab;
                    repaint();
                    return;
                }
            }
        }

        const int totalLen = juce::jlimit (1, StepGridOverlay::numSteps, audioProcessor.getTrackLength (track));
        const int laneOffset = getLaneStepOffset (laneNumber, totalLen);
        const int visibleSteps = getVisibleStepCountForOffset (totalLen, laneOffset);
        if (visibleSteps <= 0)
            return;

        const auto barsRect = getBarsArea (panelRect, sy);
        if (! barsRect.contains (e.position))
            return;

        const float stepW = barsRect.getWidth() / static_cast<float> (visibleSteps);
        const int localCol = juce::jlimit (0, visibleSteps - 1,
                                          static_cast<int> ((e.position.x - barsRect.getX()) / stepW));
        const int absStep = laneOffset + localCol;
        const float normY = juce::jlimit (0.0f, 1.0f,
                                          1.0f - ((e.position.y - barsRect.getY()) / barsRect.getHeight()));

        if (targetTab == LaneTab::Pitch)
        {
            const int note = juce::jlimit (24, 96, static_cast<int> (std::round (24.0f + normY * 72.0f)));
            audioProcessor.setStepPitch (track, absStep, note);
        }
        else if (targetTab == LaneTab::Gate)
        {
            audioProcessor.setStepGate (track, absStep, juce::jlimit (0.05f, 1.0f, normY));
        }
        else if (targetTab == LaneTab::Prob)
        {
            audioProcessor.setStepProb (track, absStep, normY);
        }
        else if (targetTab == LaneTab::Velocity)
        {
            const int vel = juce::jlimit (1, 127, static_cast<int> (std::round (normY * 127.0f)));
            audioProcessor.setStepVelocity (track, absStep, vel);
        }
        else if (targetTab == LaneTab::Cc1)
        {
            const int c1 = juce::jlimit (0, 127, static_cast<int> (std::round (normY * 127.0f)));
            audioProcessor.setStepCc1 (track, absStep, c1);
        }
        else if (targetTab == LaneTab::Cc2)
        {
            const int c2 = juce::jlimit (0, 127, static_cast<int> (std::round (normY * 127.0f)));
            audioProcessor.setStepCc2 (track, absStep, c2);
        }

        repaint();
    }

    NeostepX1AudioProcessor& audioProcessor;
    const NeostepLayout& layout;
    const NeostepLookAndFeel& lookAndFeel;

    StepGridOverlay::ViewMode viewMode = StepGridOverlay::ViewMode::View1x16;
    int pageOffset = 0;

    std::unique_ptr<juce::TextEditor> valueEditor;
    int editingLane = 0;
    LaneTab editingTab = LaneTab::Velocity;
    int editingTrack = 0;
    int editingStep = 0;

    LaneTab lane1Tab = LaneTab::Velocity;
    LaneTab lane2Tab = LaneTab::Gate;
    int activeDragLane = 0;

    int lastTrack = -1;
    bool lastTrackPitch = false;
    uint64_t lastRev = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParameterLanesOverlay)
};
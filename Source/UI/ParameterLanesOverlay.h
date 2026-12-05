#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <cmath>
#include "NeostepLayout.h"
#include "NeostepLookAndFeel.h"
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

    void refreshFromProcessor()
    {
        const int track = audioProcessor.getSelectedTrack();
        const bool isPitch = audioProcessor.isTrackPitchMode (track);
        const auto rev = audioProcessor.getStateRevision();

        if (! isPitch && lane1Tab == LaneTab::Pitch)
            lane1Tab = LaneTab::Velocity;
        if (! isPitch && lane2Tab == LaneTab::Pitch)
            lane2Tab = LaneTab::Gate;

        if (track != lastTrack || isPitch != lastTrackPitch || rev != lastRev)
        {
            lastTrack = track;
            lastTrackPitch = isPitch;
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
        const int stepCount = juce::jlimit (1, 16, audioProcessor.getTrackLength (track));

        paintSingleLane (g, layout.scaleRect (layout.lane1Panel, w, h), lane1Tab, track, isPitch, stepCount, sy);
        paintSingleLane (g, layout.scaleRect (layout.lane2Panel, w, h), lane2Tab, track, isPitch, stepCount, sy);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int w = getWidth();
        const int h = getHeight();
        const auto l1 = layout.scaleRect (layout.lane1Panel, w, h);
        const auto l2 = layout.scaleRect (layout.lane2Panel, w, h);

        if (l1.contains (e.position))
        {
            activeDragLane = 1;
            handleLaneInteraction (l1, lane1Tab, e, true);
        }
        else if (l2.contains (e.position))
        {
            activeDragLane = 2;
            handleLaneInteraction (l2, lane2Tab, e, true);
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const int w = getWidth();
        const int h = getHeight();
        if (activeDragLane == 1)
            handleLaneInteraction (layout.scaleRect (layout.lane1Panel, w, h), lane1Tab, e, false);
        else if (activeDragLane == 2)
            handleLaneInteraction (layout.scaleRect (layout.lane2Panel, w, h), lane2Tab, e, false);
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        activeDragLane = 0;
    }

private:
    static constexpr std::array<LaneTab, 6> allTabs {
        LaneTab::Pitch, LaneTab::Velocity, LaneTab::Gate, LaneTab::Prob, LaneTab::Cc1, LaneTab::Cc2
    };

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

    void paintSingleLane (juce::Graphics& g,
                          juce::Rectangle<float> panelRect,
                          LaneTab activeTab,
                          int track,
                          bool isPitchMode,
                          int stepCount,
                          float sy)
    {
        const juce::Colour cyanCol  (0xff00d4ff);
        const juce::Colour whiteCol (0xffffffff);
        const juce::Colour dimCol   (0xff6e7781);
        const juce::Colour barBg    (0xff141b26);

        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (10.0f, 24.0f * sy)));
        const auto tabs = getTabRects (panelRect, sy);

        for (size_t i = 0; i < allTabs.size(); ++i)
        {
            const auto tab = allTabs[i];
            const bool tabEnabled = (tab != LaneTab::Pitch) || isPitchMode;
            const bool isSelected = (tab == activeTab);

            g.setColour (isSelected ? cyanCol : (tabEnabled ? whiteCol : dimCol));
            g.drawText (getTabName (tab), tabs[i], juce::Justification::centred, false);
        }

        const auto barsRect = getBarsArea (panelRect, sy);
        const float stepW = barsRect.getWidth() / static_cast<float> (stepCount);

        for (int s = 0; s < stepCount; ++s)
        {
            const float sx = barsRect.getX() + static_cast<float> (s) * stepW;
            const juce::Rectangle<float> cell (sx + 2.0f, barsRect.getY(), juce::jmax (2.0f, stepW - 4.0f), barsRect.getHeight());
            const bool active = audioProcessor.isStepActive (track, s);

            g.setColour (barBg);
            g.fillRoundedRectangle (cell, 3.0f);

            float normVal = 0.0f;
            juce::String valueLabel;

            if (activeTab == LaneTab::Pitch && isPitchMode)
            {
                const int note = audioProcessor.getStepPitch (track, s);
                normVal = juce::jlimit (0.0f, 1.0f, static_cast<float> (note) / 127.0f);
                valueLabel = juce::MidiMessage::getMidiNoteName (note, true, true, 3);
            }
            else if (activeTab == LaneTab::Gate)
            {
                const float gate = audioProcessor.getStepGate (track, s);
                normVal = juce::jlimit (0.0f, 1.0f, gate);
                valueLabel = juce::String (static_cast<int> (std::round (gate * 100.0f))) + "%";
            }
            else if (activeTab == LaneTab::Prob)
            {
                const float prob = audioProcessor.getStepProb (track, s);
                normVal = juce::jlimit (0.0f, 1.0f, prob);
                valueLabel = juce::String (static_cast<int> (std::round (prob * 100.0f))) + "%";
            }
            else if (activeTab == LaneTab::Velocity)
            {
                const int vel = audioProcessor.getStepVelocity (track, s);
                normVal = juce::jlimit (0.0f, 1.0f, static_cast<float> (vel) / 127.0f);
                valueLabel = juce::String (vel);
            }
            else
            {
                normVal = 0.0f;
                valueLabel = "--";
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
                               LaneTab& targetTab,
                               const juce::MouseEvent& e,
                               bool isClick)
    {
        const float sy = static_cast<float> (getHeight()) / NeostepLayout::baseHeight;
        const int track = audioProcessor.getSelectedTrack();
        const bool isPitchMode = audioProcessor.isTrackPitchMode (track);

        if (isClick)
        {
            const auto tabs = getTabRects (panelRect, sy);
            for (size_t i = 0; i < allTabs.size(); ++i)
            {
                const auto tab = allTabs[i];
                if (tabs[i].contains (e.position))
                {
                    if (tab == LaneTab::Pitch && ! isPitchMode)
                        return;

                    targetTab = tab;
                    repaint();
                    return;
                }
            }
        }

        const int stepCount = juce::jlimit (1, 16, audioProcessor.getTrackLength (track));
        const auto barsRect = getBarsArea (panelRect, sy);
        if (! barsRect.contains (e.position))
            return;

        const float stepW = barsRect.getWidth() / static_cast<float> (stepCount);
        const int stepIdx = juce::jlimit (0, stepCount - 1,
                                         static_cast<int> ((e.position.x - barsRect.getX()) / stepW));
        const float normY = juce::jlimit (0.0f, 1.0f,
                                          1.0f - ((e.position.y - barsRect.getY()) / barsRect.getHeight()));

        if (targetTab == LaneTab::Pitch && isPitchMode)
        {
            const int note = juce::jlimit (24, 96, static_cast<int> (std::round (24.0f + normY * 72.0f)));
            audioProcessor.setStepPitch (track, stepIdx, note);
        }
        else if (targetTab == LaneTab::Gate)
        {
            audioProcessor.setStepGate (track, stepIdx, juce::jlimit (0.05f, 1.0f, normY));
        }
        else if (targetTab == LaneTab::Prob)
        {
            audioProcessor.setStepProb (track, stepIdx, normY);
        }
        else if (targetTab == LaneTab::Velocity)
        {
            const int vel = juce::jlimit (1, 127, static_cast<int> (std::round (normY * 127.0f)));
            audioProcessor.setStepVelocity (track, stepIdx, vel);
        }

        repaint();
    }

    NeostepX1AudioProcessor& audioProcessor;
    const NeostepLayout& layout;
    const NeostepLookAndFeel& lookAndFeel;

    LaneTab lane1Tab = LaneTab::Velocity;
    LaneTab lane2Tab = LaneTab::Gate;
    int activeDragLane = 0;

    int lastTrack = -1;
    bool lastTrackPitch = false;
    uint64_t lastRev = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParameterLanesOverlay)
};
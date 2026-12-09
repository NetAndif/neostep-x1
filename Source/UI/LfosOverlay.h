#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <cmath>
#include "NeostepLayout.h"
#include "NeostepLookAndFeel.h"
#include "../PluginProcessor.h"

class LfosOverlay : public juce::Component
{
public:
    LfosOverlay (NeostepX1AudioProcessor& proc,
                 const NeostepLayout& layoutRef,
                 const NeostepLookAndFeel& lookAndFeelRef)
        : audioProcessor (proc), layout (layoutRef), lookAndFeel (lookAndFeelRef)
    {
        setInterceptsMouseClicks (true, false);
    }

    void refreshFromProcessor()
    {
        const int track = audioProcessor.getSelectedTrack();
        const bool isPlaying = audioProcessor.getTransportState() == NeostepX1AudioProcessor::TransportState::Playing;
        const auto rev = audioProcessor.getStateRevision();
        const float p0 = audioProcessor.getTrackLfoPhase (track, 0);
        const float p1 = audioProcessor.getTrackLfoPhase (track, 1);

        if (track != lastTrack || rev != lastRev || isPlaying
            || std::abs (p0 - lastPhase0) > 0.002f || std::abs (p1 - lastPhase1) > 0.002f)
        {
            lastTrack = track;
            lastRev = rev;
            lastPhase0 = p0;
            lastPhase1 = p1;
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
        const auto c0 = getSvgControlRects (0, w, h);
        const auto c1 = getSvgControlRects (1, w, h);

        return c0.scope.contains (pt) || c0.rate.contains (pt) || c0.depth.contains (pt) || c0.dest.contains (pt)
            || c1.scope.contains (pt) || c1.rate.contains (pt) || c1.depth.contains (pt) || c1.dest.contains (pt);
    }

    void paint (juce::Graphics& g) override
    {
        const int w = getWidth();
        const int h = getHeight();
        if (w <= 0 || h <= 0)
            return;

        const float sx = static_cast<float> (w) / NeostepLayout::baseWidth;
        const float sy = static_cast<float> (h) / NeostepLayout::baseHeight;
        const int track = audioProcessor.getSelectedTrack();

        paintLfo (g, track, 0, w, h, sx, sy);
        paintLfo (g, track, 1, w, h, sx, sy);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int w = getWidth();
        const int h = getHeight();
        const int track = audioProcessor.getSelectedTrack();
        const int delta = e.mods.isPopupMenu() ? -1 : 1;

        for (int lfoIdx = 0; lfoIdx < 2; ++lfoIdx)
        {
            const auto c = getSvgControlRects (lfoIdx, w, h);

            if (c.scope.contains (e.position))
            {
                audioProcessor.cycleTrackLfoWaveform (track, lfoIdx, delta);
                repaint();
                return;
            }
            if (c.dest.contains (e.position))
            {
                audioProcessor.cycleTrackLfoDestination (track, lfoIdx, delta);
                repaint();
                return;
            }
            if (c.rate.contains (e.position))
            {
                dragLfoIndex = lfoIdx;
                dragParam = DragParam::Rate;
                dragStartY = e.position.y;
                startRateIndex = findNearestRateIndex (audioProcessor.getTrackLfoRate (track, lfoIdx));
                return;
            }
            if (c.depth.contains (e.position))
            {
                dragLfoIndex = lfoIdx;
                dragParam = DragParam::Depth;
                dragStartY = e.position.y;
                startDepth = audioProcessor.getTrackLfoDepth (track, lfoIdx);
                return;
            }
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragLfoIndex < 0 || dragParam == DragParam::None)
            return;

        const float sy = static_cast<float> (getHeight()) / NeostepLayout::baseHeight;
        const float dragRangePx = juce::jmax (45.0f, 120.0f * sy);
        const float deltaNorm = (dragStartY - e.position.y) / dragRangePx;
        const int track = audioProcessor.getSelectedTrack();

        if (dragParam == DragParam::Rate)
        {
            const int stepOffset = static_cast<int> (std::round (deltaNorm * static_cast<float> (rateSteps.size() - 1)));
            const int nextIdx = juce::jlimit (0, static_cast<int> (rateSteps.size() - 1), startRateIndex + stepOffset);
            audioProcessor.setTrackLfoRate (track, dragLfoIndex, rateSteps[static_cast<size_t> (nextIdx)]);
        }
        else if (dragParam == DragParam::Depth)
        {
            const float fine = e.mods.isShiftDown() ? 0.25f : 1.0f;
            const float nextDepth = juce::jlimit (0.0f, 1.0f, startDepth + deltaNorm * fine);
            audioProcessor.setTrackLfoDepth (track, dragLfoIndex, nextDepth);
        }

        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        dragLfoIndex = -1;
        dragParam = DragParam::None;
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int w = getWidth();
        const int h = getHeight();
        const int track = audioProcessor.getSelectedTrack();

        for (int lfoIdx = 0; lfoIdx < 2; ++lfoIdx)
        {
            const auto c = getSvgControlRects (lfoIdx, w, h);

            if (c.rate.contains (e.position))
            {
                audioProcessor.setTrackLfoRate (track, lfoIdx, 1.0f);
                repaint();
                return;
            }
            if (c.depth.contains (e.position))
            {
                audioProcessor.setTrackLfoDepth (track, lfoIdx, 0.0f);
                repaint();
                return;
            }
            if (c.dest.contains (e.position))
            {
                audioProcessor.setTrackLfoDestination (track, lfoIdx, NeostepX1AudioProcessor::LfoDestination::Off);
                repaint();
                return;
            }
        }
    }

private:
    enum class DragParam
    {
        None,
        Rate,
        Depth
    };

    struct SvgControlRects
    {
        juce::Rectangle<float> scope;
        juce::Rectangle<float> rate;
        juce::Rectangle<float> depth;
        juce::Rectangle<float> dest;
    };

    static constexpr std::array<float, 8> rateSteps {
        0.125f, 0.25f, 0.5f, 1.0f, 2.0f, 3.0f, 4.0f, 8.0f
    };

    static int findNearestRateIndex (float rate) noexcept
    {
        int bestIdx = 3;
        float bestDist = 999.0f;
        for (size_t i = 0; i < rateSteps.size(); ++i)
        {
            const float d = std::abs (rateSteps[i] - rate);
            if (d < bestDist)
            {
                bestDist = d;
                bestIdx = static_cast<int> (i);
            }
        }
        return bestIdx;
    }

    static juce::String formatRate (float cyclesPerBar)
    {
        if (std::abs (cyclesPerBar - 0.125f) < 0.01f) return "8B";
        if (std::abs (cyclesPerBar - 0.25f)  < 0.01f) return "4B";
        if (std::abs (cyclesPerBar - 0.5f)   < 0.01f) return "2B";
        if (std::abs (cyclesPerBar - 1.0f)   < 0.01f) return "1B";
        if (std::abs (cyclesPerBar - 2.0f)   < 0.01f) return "1/2";
        if (std::abs (cyclesPerBar - 3.0f)   < 0.01f) return "1/3";
        if (std::abs (cyclesPerBar - 4.0f)   < 0.01f) return "1/4";
        return "1/8";
    }

    static const char* getWaveName (NeostepX1AudioProcessor::LfoWaveform wf) noexcept
    {
        switch (wf)
        {
            case NeostepX1AudioProcessor::LfoWaveform::Sine:     return "SIN";
            case NeostepX1AudioProcessor::LfoWaveform::Triangle: return "TRI";
            case NeostepX1AudioProcessor::LfoWaveform::Saw:      return "SAW";
            case NeostepX1AudioProcessor::LfoWaveform::Square:   return "SQR";
            case NeostepX1AudioProcessor::LfoWaveform::Random:   return "RND";
        }
        return "SIN";
    }

    static const char* getDestName (NeostepX1AudioProcessor::LfoDestination d) noexcept
    {
        switch (d)
        {
            case NeostepX1AudioProcessor::LfoDestination::Off:      return "OFF";
            case NeostepX1AudioProcessor::LfoDestination::Pitch:    return "PITCH";
            case NeostepX1AudioProcessor::LfoDestination::Velocity: return "VEL";
            case NeostepX1AudioProcessor::LfoDestination::Gate:     return "GATE";
            case NeostepX1AudioProcessor::LfoDestination::Cc1:      return "CC1";
            case NeostepX1AudioProcessor::LfoDestination::Cc2:      return "CC2";
        }
        return "OFF";
    }

    SvgControlRects getSvgControlRects (int lfoIdx, int w, int h) const noexcept
    {
        const float yOff = (lfoIdx == 0) ? 0.0f : 276.0f;

        // Passend zu den SVG-Koordinaten (2752 x 1536)
        const juce::Rectangle<float> scopeBase { 2012.0f, 950.0f  + yOff, 260.0f, 196.0f };
        const juce::Rectangle<float> rateBase  { 2309.0f, 969.0f  + yOff,  72.0f,  72.0f };
        const juce::Rectangle<float> depthBase { 2419.0f, 969.0f  + yOff,  72.0f,  72.0f };
        const juce::Rectangle<float> destBase  { 2292.0f, 1086.0f + yOff, 216.0f,  48.0f };

        return {
            layout.scaleRect (scopeBase, w, h),
            layout.scaleRect (rateBase,  w, h),
            layout.scaleRect (depthBase, w, h),
            layout.scaleRect (destBase,  w, h)
        };
    }

    void paintLfo (juce::Graphics& g,
                   int trackIndex,
                   int lfoIndex,
                   int w,
                   int h,
                   float sx,
                   float sy) const
    {
        const auto wf     = audioProcessor.getTrackLfoWaveform (trackIndex, lfoIndex);
        const float rate  = audioProcessor.getTrackLfoRate (trackIndex, lfoIndex);
        const float depth = audioProcessor.getTrackLfoDepth (trackIndex, lfoIndex);
        const auto dest   = audioProcessor.getTrackLfoDestination (trackIndex, lfoIndex);
        const float phase = audioProcessor.getTrackLfoPhase (trackIndex, lfoIndex);

        const bool active = (dest != NeostepX1AudioProcessor::LfoDestination::Off) && (depth > 0.001f);
        const juce::Colour accentCol = (lfoIndex == 0) ? juce::Colour (0xff00d4ff) : juce::Colour (0xffffae00);

        const auto c = getSvgControlRects (lfoIndex, w, h);

        // Wellenform & Playhead-Cursor im Display
        const float midY = c.scope.getCentreY();
        g.setColour (juce::Colour (0x22ffffff));
        g.drawHorizontalLine (static_cast<int> (midY), c.scope.getX() + 6.0f * sx, c.scope.getRight() - 6.0f * sx);

        juce::Path wavePath;
        const int numPts = 56;
        const float amp = (c.scope.getHeight() * 0.36f) * juce::jmax (0.2f, depth);
        for (int i = 0; i <= numPts; ++i)
        {
            const float normX = static_cast<float> (i) / static_cast<float> (numPts);
            const float xPos = c.scope.getX() + 8.0f * sx + normX * (c.scope.getWidth() - 16.0f * sx);
            float sampleVal = 0.0f;

            if (wf == NeostepX1AudioProcessor::LfoWaveform::Sine)
                sampleVal = std::sin (normX * juce::MathConstants<float>::twoPi);
            else if (wf == NeostepX1AudioProcessor::LfoWaveform::Triangle)
                sampleVal = normX < 0.5f ? (normX * 4.0f - 1.0f) : (3.0f - normX * 4.0f);
            else if (wf == NeostepX1AudioProcessor::LfoWaveform::Saw)
                sampleVal = normX * 2.0f - 1.0f;
            else if (wf == NeostepX1AudioProcessor::LfoWaveform::Square)
                sampleVal = normX < 0.5f ? 1.0f : -1.0f;
            else
                sampleVal = (static_cast<int> (normX * 8.0f) % 2 == 0) ? 0.65f : -0.55f;

            const float yPos = midY - sampleVal * amp;
            if (i == 0)
                wavePath.startNewSubPath (xPos, yPos);
            else
                wavePath.lineTo (xPos, yPos);
        }

        g.setColour (active ? accentCol : juce::Colour (0x88ffffff));
        g.strokePath (wavePath, juce::PathStrokeType (juce::jmax (1.5f, 2.5f * sx)));

        const float cursorX = c.scope.getX() + 8.0f * sx + phase * (c.scope.getWidth() - 16.0f * sx);
        g.setColour (active ? juce::Colours::white : juce::Colour (0x55ffffff));
        g.drawVerticalLine (static_cast<int> (cursorX), c.scope.getY() + 4.0f * sy, c.scope.getBottom() - 4.0f * sy);

        g.setColour (juce::Colour (0xaaffffff));
        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (10.0f, 15.0f * sx)));
        g.drawText (getWaveName (wf),
                    c.scope.reduced (8.0f * sx, 4.0f * sy).removeFromTop (20.0f * sy),
                    juce::Justification::topLeft,
                    false);

        // Rate & Depth Werte im Reglerbereich
        g.setColour (juce::Colours::white);
        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (12.0f, 20.0f * sx)));
        g.drawText (formatRate (rate), c.rate, juce::Justification::centred, false);

        const int depthPct = static_cast<int> (std::round (depth * 100.0f));
        g.setColour (depth > 0.001f ? accentCol : juce::Colours::white);
        g.drawText (juce::String (depthPct) + "%", c.depth, juce::Justification::centred, false);

        // DEST: nur Text (ohne Kasten, Rand oder Overlay)
        g.setColour (dest != NeostepX1AudioProcessor::LfoDestination::Off ? accentCol : juce::Colour (0xdde6edf3));
        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (12.0f, 20.0f * sx)));
        g.drawText (getDestName (dest), c.dest, juce::Justification::centred, false);
    }

    NeostepX1AudioProcessor& audioProcessor;
    const NeostepLayout& layout;
    const NeostepLookAndFeel& lookAndFeel;

    int dragLfoIndex = -1;
    DragParam dragParam = DragParam::None;
    float dragStartY = 0.0f;
    int startRateIndex = 3;
    float startDepth = 0.0f;

    int lastTrack = -1;
    uint64_t lastRev = 0;
    float lastPhase0 = -1.0f;
    float lastPhase1 = -1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LfosOverlay)
};
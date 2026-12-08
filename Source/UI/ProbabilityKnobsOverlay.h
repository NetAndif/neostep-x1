#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include "NeostepLayout.h"
#include "NeostepLookAndFeel.h"
#include "../PluginProcessor.h"

class ProbabilityKnobsOverlay : public juce::Component
{
public:
    ProbabilityKnobsOverlay (NeostepX1AudioProcessor& proc,
                             const NeostepLayout& layoutRef,
                             const NeostepLookAndFeel& lookAndFeelRef)
        : audioProcessor (proc), layout (layoutRef), lookAndFeel (lookAndFeelRef)
    {
        setInterceptsMouseClicks (true, false);
    }

    void refreshFromProcessor()
    {
        const int track = audioProcessor.getSelectedTrack();
        const float pt = audioProcessor.getTrackProbTrig (track);
        const float pv = audioProcessor.getTrackProbVel (track);
        const float pg = audioProcessor.getTrackProbGate (track);
        const float po = audioProcessor.getTrackProbOct (track);
        const auto rev = audioProcessor.getStateRevision();

        if (track != lastTrack
            || std::abs (pt - lastTrig) > 0.0001f
            || std::abs (pv - lastVel) > 0.0001f
            || std::abs (pg - lastGate) > 0.0001f
            || std::abs (po - lastOct) > 0.0001f
            || rev != lastRev)
        {
            lastTrack = track;
            lastTrig = pt;
            lastVel = pv;
            lastGate = pg;
            lastOct = po;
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
        return layout.scaleRect (layout.probTrigKnob, w, h).contains (pt)
            || layout.scaleRect (layout.probVelKnob, w, h).contains (pt)
            || layout.scaleRect (layout.probGateKnob, w, h).contains (pt)
            || layout.scaleRect (layout.probOctKnob, w, h).contains (pt);
    }

    void paint (juce::Graphics& g) override
    {
        const int w = getWidth();
        const int h = getHeight();
        if (w <= 0 || h <= 0)
            return;

        const float sx = static_cast<float> (w) / NeostepLayout::baseWidth;
        const int track = audioProcessor.getSelectedTrack();

        const float pt = audioProcessor.getTrackProbTrig (track);
        const float pv = audioProcessor.getTrackProbVel (track);
        const float pg = audioProcessor.getTrackProbGate (track);
        const float po = audioProcessor.getTrackProbOct (track);

        drawProbKnob (g, layout.scaleRect (layout.probTrigKnob, w, h), pt, pt < 0.999f, juce::Colour (0xff00d4ff), sx);
        drawProbKnob (g, layout.scaleRect (layout.probVelKnob,  w, h), pv, pv > 0.001f, juce::Colour (0xff00d4ff), sx);
        drawProbKnob (g, layout.scaleRect (layout.probGateKnob, w, h), pg, pg > 0.001f, juce::Colour (0xffffae00), sx);
        drawProbKnob (g, layout.scaleRect (layout.probOctKnob,  w, h), po, po > 0.001f, juce::Colour (0xff00d4ff), sx);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int w = getWidth();
        const int h = getHeight();
        const int track = audioProcessor.getSelectedTrack();

        if (layout.scaleRect (layout.probTrigKnob, w, h).contains (e.position))
        {
            activeKnob = KnobId::Trig;
            dragStartY = e.position.y;
            startVal = audioProcessor.getTrackProbTrig (track);
        }
        else if (layout.scaleRect (layout.probVelKnob, w, h).contains (e.position))
        {
            activeKnob = KnobId::Vel;
            dragStartY = e.position.y;
            startVal = audioProcessor.getTrackProbVel (track);
        }
        else if (layout.scaleRect (layout.probGateKnob, w, h).contains (e.position))
        {
            activeKnob = KnobId::Gate;
            dragStartY = e.position.y;
            startVal = audioProcessor.getTrackProbGate (track);
        }
        else if (layout.scaleRect (layout.probOctKnob, w, h).contains (e.position))
        {
            activeKnob = KnobId::Oct;
            dragStartY = e.position.y;
            startVal = audioProcessor.getTrackProbOct (track);
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (activeKnob == KnobId::None)
            return;

        const float sy = static_cast<float> (getHeight()) / NeostepLayout::baseHeight;
        const float dragRangePx = juce::jmax (50.0f, 140.0f * sy);
        const float fine = e.mods.isShiftDown() ? 0.25f : 1.0f;
        const float nextVal = juce::jlimit (0.0f, 1.0f, startVal + ((dragStartY - e.position.y) / dragRangePx) * fine);
        const int track = audioProcessor.getSelectedTrack();

        if (activeKnob == KnobId::Trig)
            audioProcessor.setTrackProbTrig (track, nextVal);
        else if (activeKnob == KnobId::Vel)
            audioProcessor.setTrackProbVel (track, nextVal);
        else if (activeKnob == KnobId::Gate)
            audioProcessor.setTrackProbGate (track, nextVal);
        else if (activeKnob == KnobId::Oct)
            audioProcessor.setTrackProbOct (track, nextVal);

        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        activeKnob = KnobId::None;
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int w = getWidth();
        const int h = getHeight();
        const int track = audioProcessor.getSelectedTrack();

        if (layout.scaleRect (layout.probTrigKnob, w, h).contains (e.position))
            audioProcessor.setTrackProbTrig (track, 1.0f);
        else if (layout.scaleRect (layout.probVelKnob, w, h).contains (e.position))
            audioProcessor.setTrackProbVel (track, 0.0f);
        else if (layout.scaleRect (layout.probGateKnob, w, h).contains (e.position))
            audioProcessor.setTrackProbGate (track, 0.0f);
        else if (layout.scaleRect (layout.probOctKnob, w, h).contains (e.position))
            audioProcessor.setTrackProbOct (track, 0.0f);

        repaint();
    }

private:
    enum class KnobId
    {
        None,
        Trig,
        Vel,
        Gate,
        Oct
    };

    void drawProbKnob (juce::Graphics& g,
                       juce::Rectangle<float> rect,
                       float normValue,
                       bool modified,
                       juce::Colour accentCol,
                       float sx) const
    {
        const float stroke = juce::jmax (2.5f, 4.5f * sx);
        const auto arcBounds = rect.reduced (stroke * 1.8f);
        const float startAngle = juce::MathConstants<float>::pi * 1.2f;
        const float endAngle   = juce::MathConstants<float>::pi * 2.8f;
        const float valAngle   = startAngle + (endAngle - startAngle) * juce::jlimit (0.0f, 1.0f, normValue);

        juce::Path bgArc;
        bgArc.addCentredArc (arcBounds.getCentreX(), arcBounds.getCentreY(),
                             arcBounds.getWidth() * 0.5f, arcBounds.getHeight() * 0.5f,
                             0.0f, startAngle, endAngle, true);
        g.setColour (juce::Colour (0x33ffffff));
        g.strokePath (bgArc, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path valArc;
        valArc.addCentredArc (arcBounds.getCentreX(), arcBounds.getCentreY(),
                              arcBounds.getWidth() * 0.5f, arcBounds.getHeight() * 0.5f,
                              0.0f, startAngle, valAngle, true);
        g.setColour (modified ? accentCol : juce::Colour (0x77ffffff));
        g.strokePath (valArc, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const int pct = static_cast<int> (std::round (normValue * 100.0f));
        g.setColour (modified ? juce::Colours::white : juce::Colour (0xccffffff));
        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (13.0f, 22.0f * sx)));
        g.drawText (juce::String (pct) + "%", rect, juce::Justification::centred, false);
    }

    NeostepX1AudioProcessor& audioProcessor;
    const NeostepLayout& layout;
    const NeostepLookAndFeel& lookAndFeel;

    KnobId activeKnob = KnobId::None;
    float dragStartY = 0.0f;
    float startVal = 0.0f;

    int lastTrack = -1;
    float lastTrig = -1.0f;
    float lastVel = -1.0f;
    float lastGate = -1.0f;
    float lastOct = -1.0f;
    uint64_t lastRev = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ProbabilityKnobsOverlay)
};
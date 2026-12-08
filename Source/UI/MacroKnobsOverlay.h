#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include "NeostepLayout.h"
#include "NeostepLookAndFeel.h"
#include "../PluginProcessor.h"

class MacroKnobsOverlay : public juce::Component
{
public:
    MacroKnobsOverlay (NeostepX1AudioProcessor& proc,
                       const NeostepLayout& layoutRef,
                       const NeostepLookAndFeel& lookAndFeelRef)
        : audioProcessor (proc), layout (layoutRef), lookAndFeel (lookAndFeelRef)
    {
        setInterceptsMouseClicks (true, false);
    }

    void refreshFromProcessor()
    {
        const int track = audioProcessor.getSelectedTrack();
        const int mp = audioProcessor.getTrackMacroPitchSemitones (track);
        const int mv = audioProcessor.getTrackMacroVelocityDelta (track);
        const float mg = audioProcessor.getTrackMacroGateScale (track);
        const auto rev = audioProcessor.getStateRevision();

        if (track != lastTrack || mp != lastPitch || mv != lastVel
            || std::abs (mg - lastGate) > 0.0001f || rev != lastRev)
        {
            lastTrack = track;
            lastPitch = mp;
            lastVel = mv;
            lastGate = mg;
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
        return layout.scaleRect (layout.pitchKnob, w, h).contains (pt)
            || layout.scaleRect (layout.velocityKnob, w, h).contains (pt)
            || layout.scaleRect (layout.gateKnob, w, h).contains (pt);
    }

    void paint (juce::Graphics& g) override
    {
        const int w = getWidth();
        const int h = getHeight();
        if (w <= 0 || h <= 0)
            return;

        const float sx = static_cast<float> (w) / NeostepLayout::baseWidth;
        const int track = audioProcessor.getSelectedTrack();

        const int pitchSemi = audioProcessor.getTrackMacroPitchSemitones (track);
        const int velDelta  = audioProcessor.getTrackMacroVelocityDelta (track);
        const float gateSc  = audioProcessor.getTrackMacroGateScale (track);

        const float pitchNorm = juce::jlimit (0.0f, 1.0f, 0.5f + static_cast<float> (pitchSemi) / 48.0f);
        const juce::String pitchText = (pitchSemi > 0 ? "+" : "") + juce::String (pitchSemi) + " st";

        const float velNorm = juce::jlimit (0.0f, 1.0f, 0.5f + static_cast<float> (velDelta) / 128.0f);
        const juce::String velText = (velDelta > 0 ? "+" : "") + juce::String (velDelta);

        const float gateNorm = juce::jlimit (0.0f, 1.0f, (gateSc - 0.25f) / 1.75f);
        const juce::String gateText = juce::String (gateSc, 2) + "x";

        drawBipolarKnob (g, layout.scaleRect (layout.pitchKnob, w, h), pitchNorm, std::abs (pitchSemi) > 0, pitchText, sx);
        drawBipolarKnob (g, layout.scaleRect (layout.velocityKnob, w, h), velNorm, std::abs (velDelta) > 0, velText, sx);
        drawGateKnob    (g, layout.scaleRect (layout.gateKnob, w, h), gateNorm, std::abs (gateSc - 1.0f) > 0.01f, gateText, sx);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int w = getWidth();
        const int h = getHeight();
        const int track = audioProcessor.getSelectedTrack();

        if (layout.scaleRect (layout.pitchKnob, w, h).contains (e.position))
        {
            activeKnob = KnobId::Pitch;
            dragStartY = e.position.y;
            startPitch = audioProcessor.getTrackMacroPitchSemitones (track);
        }
        else if (layout.scaleRect (layout.velocityKnob, w, h).contains (e.position))
        {
            activeKnob = KnobId::Velocity;
            dragStartY = e.position.y;
            startVel = audioProcessor.getTrackMacroVelocityDelta (track);
        }
        else if (layout.scaleRect (layout.gateKnob, w, h).contains (e.position))
        {
            activeKnob = KnobId::Gate;
            dragStartY = e.position.y;
            startGate = audioProcessor.getTrackMacroGateScale (track);
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (activeKnob == KnobId::None)
            return;

        const float sy = static_cast<float> (getHeight()) / NeostepLayout::baseHeight;
        const float dragRangePx = juce::jmax (50.0f, 140.0f * sy);
        const float fine = e.mods.isShiftDown() ? 0.25f : 1.0f;
        const float deltaNorm = ((dragStartY - e.position.y) / dragRangePx) * fine;
        const int track = audioProcessor.getSelectedTrack();

        if (activeKnob == KnobId::Pitch)
        {
            const int nextSemi = juce::jlimit (-24, 24, startPitch + static_cast<int> (std::round (deltaNorm * 48.0f)));
            audioProcessor.setTrackMacroPitchSemitones (track, nextSemi);
        }
        else if (activeKnob == KnobId::Velocity)
        {
            const int nextVel = juce::jlimit (-64, 64, startVel + static_cast<int> (std::round (deltaNorm * 128.0f)));
            audioProcessor.setTrackMacroVelocityDelta (track, nextVel);
        }
        else if (activeKnob == KnobId::Gate)
        {
            const float nextGate = juce::jlimit (0.25f, 2.0f, startGate + deltaNorm * 1.75f);
            audioProcessor.setTrackMacroGateScale (track, nextGate);
        }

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

        if (layout.scaleRect (layout.pitchKnob, w, h).contains (e.position))
            audioProcessor.setTrackMacroPitchSemitones (track, 0);
        else if (layout.scaleRect (layout.velocityKnob, w, h).contains (e.position))
            audioProcessor.setTrackMacroVelocityDelta (track, 0);
        else if (layout.scaleRect (layout.gateKnob, w, h).contains (e.position))
            audioProcessor.setTrackMacroGateScale (track, 1.0f);

        repaint();
    }

private:
    enum class KnobId
    {
        None,
        Pitch,
        Velocity,
        Gate
    };

    void drawBipolarKnob (juce::Graphics& g,
                          juce::Rectangle<float> rect,
                          float normValue,
                          bool modified,
                          const juce::String& label,
                          float sx) const
    {
        const float stroke = juce::jmax (3.0f, 5.0f * sx);
        const auto arcBounds = rect.reduced (stroke * 2.0f);
        const float startAngle = juce::MathConstants<float>::pi * 1.2f;
        const float endAngle   = juce::MathConstants<float>::pi * 2.8f;
        const float midAngle   = 0.5f * (startAngle + endAngle);
        const float valAngle   = startAngle + (endAngle - startAngle) * juce::jlimit (0.0f, 1.0f, normValue);

        juce::Path bgArc;
        bgArc.addCentredArc (arcBounds.getCentreX(), arcBounds.getCentreY(),
                             arcBounds.getWidth() * 0.5f, arcBounds.getHeight() * 0.5f,
                             0.0f, startAngle, endAngle, true);
        g.setColour (juce::Colour (0x33ffffff));
        g.strokePath (bgArc, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (modified)
        {
            juce::Path activeArc;
            activeArc.addCentredArc (arcBounds.getCentreX(), arcBounds.getCentreY(),
                                   arcBounds.getWidth() * 0.5f, arcBounds.getHeight() * 0.5f,
                                   0.0f, juce::jmin (midAngle, valAngle), juce::jmax (midAngle, valAngle), true);
            g.setColour (juce::Colour (0xff00d4ff));
            g.strokePath (activeArc, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        g.setColour (modified ? juce::Colours::white : juce::Colour (0xccffffff));
        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (14.0f, 24.0f * sx)));
        g.drawText (label, rect, juce::Justification::centred, false);
    }

    void drawGateKnob (juce::Graphics& g,
                       juce::Rectangle<float> rect,
                       float normValue,
                       bool modified,
                       const juce::String& label,
                       float sx) const
    {
        const float stroke = juce::jmax (3.0f, 5.0f * sx);
        const auto arcBounds = rect.reduced (stroke * 2.0f);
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
        g.setColour (modified ? juce::Colour (0xffffae00) : juce::Colour (0x77ffffff));
        g.strokePath (valArc, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setColour (modified ? juce::Colours::white : juce::Colour (0xccffffff));
        g.setFont (lookAndFeel.getRajdhaniFont (juce::jmax (14.0f, 24.0f * sx)));
        g.drawText (label, rect, juce::Justification::centred, false);
    }

    NeostepX1AudioProcessor& audioProcessor;
    const NeostepLayout& layout;
    const NeostepLookAndFeel& lookAndFeel;

    KnobId activeKnob = KnobId::None;
    float dragStartY = 0.0f;
    int startPitch = 0;
    int startVel = 0;
    float startGate = 1.0f;

    int lastTrack = -1;
    int lastPitch = 0;
    int lastVel = 0;
    float lastGate = 1.0f;
    uint64_t lastRev = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MacroKnobsOverlay)
};
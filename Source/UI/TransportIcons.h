#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace TransportIcons
{
    inline void drawPlay (juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
    {
        auto box = bounds.reduced (bounds.getWidth() * 0.30f, bounds.getHeight() * 0.25f);
        box.translate (box.getWidth() * 0.06f, 0.0f);

        juce::Path p;
        p.addTriangle (box.getX(),     box.getY(),
                       box.getX(),     box.getBottom(),
                       box.getRight(), box.getCentreY());

        g.setColour (colour);
        g.fillPath (p);
    }

    inline void drawStop (juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
    {
        const float side   = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.44f;
        const auto box     = bounds.withSizeKeepingCentre (side, side);
        const float radius = juce::jmax (1.5f, side * 0.14f);

        g.setColour (colour);
        g.fillRoundedRectangle (box, radius);
    }

    inline void drawLoop (juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
    {
        const auto box = bounds.reduced (bounds.getWidth() * 0.27f, bounds.getHeight() * 0.28f);
        const float r  = juce::jmax (2.0f, juce::jmin (box.getWidth(), box.getHeight()) * 0.22f);

        juce::Path p;
        p.addRoundedRectangle (box, r);

        const float tipX = box.getRight() - box.getWidth() * 0.18f;
        const float tipY = box.getY();
        const float head = juce::jmax (3.5f, box.getHeight() * 0.26f);

        juce::Path arrow;
        arrow.addTriangle (tipX - head * 0.7f, tipY - head * 0.55f,
                           tipX - head * 0.7f, tipY + head * 0.55f,
                           tipX + head * 0.45f, tipY);

        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (juce::jmax (1.5f, box.getHeight() * 0.14f)));
        g.fillPath (arrow);
    }

    inline void drawRecord (juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
    {
        const float dia = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.44f;
        const auto box  = bounds.withSizeKeepingCentre (dia, dia);

        g.setColour (colour);
        g.fillEllipse (box);
    }
}
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <initializer_list>

namespace UiCursorHelper
{
    inline bool containsAny (const std::initializer_list<juce::Rectangle<float>>& rects,
                             const juce::Point<float>& pos) noexcept
    {
        for (const auto& r : rects)
            if (r.contains (pos))
                return true;
        return false;
    }

    inline juce::MouseCursor resolveCursor (const juce::Point<float>& pos,
                                            const std::initializer_list<juce::Rectangle<float>>& handRects,
                                            const std::initializer_list<juce::Rectangle<float>>& dragRects = {}) noexcept
    {
        if (containsAny (dragRects, pos))
            return juce::MouseCursor::UpDownResizeCursor;

        if (containsAny (handRects, pos))
            return juce::MouseCursor::PointingHandCursor;

        return juce::MouseCursor::NormalCursor;
    }
}

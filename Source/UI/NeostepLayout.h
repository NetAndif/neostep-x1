#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

struct NeostepLayout
{
    static constexpr float baseWidth  = 2752.0f;
    static constexpr float baseHeight = 1536.0f;

    struct TrackRow
    {
        juce::Rectangle<float> panel;
        juce::Rectangle<float> trackSelect;
        juce::Rectangle<float> modePitchDrum;
        juce::Rectangle<float> channel;
        juce::Rectangle<float> mute;
        juce::Rectangle<float> solo;
        juce::Rectangle<float> length;
        juce::Rectangle<float> grooveSelect;
        juce::Rectangle<float> grooveKnob;
        std::array<juce::Rectangle<float>, 16> steps;
    };

    // Top-Bar
    juce::Rectangle<float> topBarPanel { 32.0f, 32.0f, 2688.0f, 120.0f };
    juce::Rectangle<float> titleBox    { 48.0f, 48.0f, 320.0f, 88.0f };

    juce::Rectangle<float> playButton { 398.0f, 64.0f, 64.0f, 56.0f };
    juce::Rectangle<float> stopButton { 472.0f, 64.0f, 64.0f, 56.0f };
    juce::Rectangle<float> pausButton { 546.0f, 64.0f, 64.0f, 56.0f };
    juce::Rectangle<float> recButton  { 620.0f, 64.0f, 68.0f, 56.0f };

    juce::Rectangle<float> recStepButton { 734.0f, 78.0f, 70.0f, 44.0f };
    juce::Rectangle<float> recLiveButton { 808.0f, 78.0f, 70.0f, 44.0f };
    juce::Rectangle<float> recDubButton  { 892.0f, 78.0f, 70.0f, 44.0f };
    juce::Rectangle<float> recOvwrButton { 966.0f, 78.0f, 70.0f, 44.0f };

    juce::Rectangle<float> bpmBox     { 1080.0f, 64.0f, 130.0f, 56.0f };
    juce::Rectangle<float> tapButton  { 1222.0f, 64.0f, 72.0f, 56.0f };
    juce::Rectangle<float> syncButton { 1306.0f, 64.0f, 126.0f, 56.0f };

    juce::Rectangle<float> trigImmButton    { 1476.0f, 78.0f, 78.0f, 44.0f };
    juce::Rectangle<float> trigPhaseButton  { 1560.0f, 78.0f, 84.0f, 44.0f };
    juce::Rectangle<float> trig16thButton   { 1650.0f, 78.0f, 76.0f, 44.0f };
    juce::Rectangle<float> trigQuarterButton{ 1732.0f, 78.0f, 76.0f, 44.0f };
    juce::Rectangle<float> trigBarButton    { 1814.0f, 78.0f, 84.0f, 44.0f };
    juce::Rectangle<float> latchButton      { 1930.0f, 64.0f, 110.0f, 56.0f };
    juce::Rectangle<float> legatoButton     { 2056.0f, 78.0f, 112.0f, 44.0f };
    juce::Rectangle<float> rst1Button       { 2174.0f, 78.0f, 112.0f, 44.0f };

    juce::Rectangle<float> presetBox { 2334.0f, 80.0f, 354.0f, 44.0f };

    // Header-Leiste über Tracks (inkl. View 1x16 / 2x16)
    juce::Rectangle<float> trackHeaderPanel { 32.0f, 168.0f, 2688.0f, 44.0f };
    juce::Rectangle<float> view1x16Button   { 2420.0f, 174.0f, 136.0f, 32.0f };
    juce::Rectangle<float> view2x16Button   { 2564.0f, 174.0f, 136.0f, 32.0f };

    // 4 Track-Zeilen
    std::array<TrackRow, 4> tracks;

    // Unterer Bereich: Lanes, Macros, Probability, LFOs, Encoders
    juce::Rectangle<float> bottomPanel { 32.0f, 888.0f, 2688.0f, 568.0f };

    juce::Rectangle<float> lane1Panel { 48.0f, 904.0f, 1332.0f, 260.0f };
    juce::Rectangle<float> lane2Panel { 48.0f, 1180.0f, 1332.0f, 260.0f };

    juce::Rectangle<float> macroPanel { 1396.0f, 904.0f, 584.0f, 536.0f };
    juce::Rectangle<float> pitchKnob    { 1456.0f, 976.0f, 108.0f, 108.0f };
    juce::Rectangle<float> velocityKnob { 1634.0f, 976.0f, 108.0f, 108.0f };
    juce::Rectangle<float> gateKnob     { 1812.0f, 976.0f, 108.0f, 108.0f };

    juce::Rectangle<float> probPanel { 1416.0f, 1160.0f, 544.0f, 260.0f };
    juce::Rectangle<float> probTrigKnob { 1448.0f, 1243.0f, 84.0f, 84.0f };
    juce::Rectangle<float> probVelKnob  { 1580.0f, 1243.0f, 84.0f, 84.0f };
    juce::Rectangle<float> probGateKnob { 1712.0f, 1243.0f, 84.0f, 84.0f };
    juce::Rectangle<float> probOctKnob  { 1844.0f, 1243.0f, 84.0f, 84.0f };

    juce::Rectangle<float> lfo1Panel     { 1996.0f, 904.0f, 530.0f, 260.0f };
    juce::Rectangle<float> lfo1WaveBox   { 2012.0f, 950.0f, 260.0f, 196.0f };
    juce::Rectangle<float> lfo1RateKnob  { 2309.0f, 969.0f, 72.0f, 72.0f };
    juce::Rectangle<float> lfo1DepthKnob { 2419.0f, 969.0f, 72.0f, 72.0f };
    juce::Rectangle<float> lfo1DestBox   { 2292.0f, 1086.0f, 216.0f, 48.0f };

    juce::Rectangle<float> lfo2Panel     { 1996.0f, 1180.0f, 530.0f, 260.0f };
    juce::Rectangle<float> lfo2WaveBox   { 2012.0f, 1226.0f, 260.0f, 196.0f };
    juce::Rectangle<float> lfo2RateKnob  { 2309.0f, 1245.0f, 72.0f, 72.0f };
    juce::Rectangle<float> lfo2DepthKnob { 2419.0f, 1245.0f, 72.0f, 72.0f };
    juce::Rectangle<float> lfo2DestBox   { 2292.0f, 1362.0f, 216.0f, 48.0f };

    juce::Rectangle<float> encPanel { 2542.0f, 904.0f, 162.0f, 536.0f };
    std::array<juce::Rectangle<float>, 4> encoders;

    juce::Rectangle<float> statusPanel { 32.0f, 1468.0f, 2688.0f, 40.0f };

    NeostepLayout()
    {
        static constexpr float trackPanelY[4] = { 220.0f, 384.0f, 548.0f, 712.0f };
        static constexpr float trackBoxY[4]   = { 236.0f, 400.0f, 564.0f, 728.0f };
        static constexpr float trackLowY[4]   = { 304.0f, 468.0f, 632.0f, 796.0f };
        static constexpr float knobCy[4]      = { 298.0f, 462.0f, 626.0f, 790.0f };
        static constexpr float stepY[4]       = { 246.0f, 410.0f, 574.0f, 738.0f };

        for (int t = 0; t < 4; ++t)
        {
            auto& row = tracks[static_cast<size_t> (t)];
            row.panel        = { 32.0f, trackPanelY[t], 2688.0f, 156.0f };
            row.trackSelect  = { 48.0f, trackBoxY[t], 84.0f, 124.0f };
            row.modePitchDrum= { 148.0f, trackBoxY[t], 110.0f, 56.0f };
            row.channel      = { 268.0f, trackBoxY[t], 90.0f, 56.0f };
            row.mute         = { 368.0f, trackBoxY[t], 52.0f, 56.0f };
            row.solo         = { 428.0f, trackBoxY[t], 52.0f, 56.0f };
            row.length       = { 148.0f, trackLowY[t], 130.0f, 56.0f };
            row.grooveSelect = { 288.0f, trackLowY[t], 192.0f, 56.0f };
            row.grooveKnob   = { 498.0f, knobCy[t] - 38.0f, 76.0f, 76.0f };

            for (int s = 0; s < 16; ++s)
            {
                const float stepX = 608.0f + static_cast<float> (s) * 131.0f;
                row.steps[static_cast<size_t> (s)] = { stepX, stepY[t], 116.0f, 114.0f };
            }
        }

        static constexpr float encCy[4] = { 968.0f, 1098.0f, 1228.0f, 1358.0f };
        for (int e = 0; e < 4; ++e)
        {
            encoders[static_cast<size_t> (e)] = { 2623.0f - 36.0f, encCy[e] - 36.0f, 72.0f, 72.0f };
        }
    }

    juce::Rectangle<float> scaleRect (juce::Rectangle<float> baseRect,
                                      int currentWidth,
                                      int currentHeight) const noexcept
    {
        const float sx = static_cast<float> (currentWidth)  / baseWidth;
        const float sy = static_cast<float> (currentHeight) / baseHeight;
        return { baseRect.getX() * sx,
                 baseRect.getY() * sy,
                 baseRect.getWidth() * sx,
                 baseRect.getHeight() * sy };
    }
};
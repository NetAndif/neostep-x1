#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdint>
#include "PluginProcessor.h"
#include "UI/NeostepLayout.h"
#include "UI/NeostepLookAndFeel.h"
#include "UI/StepGridOverlay.h"
#include "UI/TransportOverlay.h"
#include "UI/ParameterLanesOverlay.h"
#include "UI/MacroKnobsOverlay.h"
#include "UI/ProbabilityKnobsOverlay.h"
#include "UI/LfosOverlay.h"
#include "UI/HeaderOverlay.h"
#include "UI/EncodersOverlay.h"
#include "UI/SettingsOverlay.h"
#include "UI/AboutOverlay.h"

class NeostepX1AudioProcessorEditor : public juce::AudioProcessorEditor,
                                      private juce::Timer
{
public:
    explicit NeostepX1AudioProcessorEditor (NeostepX1AudioProcessor&);
    ~NeostepX1AudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    NeostepX1AudioProcessor& audioProcessor;
    NeostepLayout layout;
    NeostepLookAndFeel lookAndFeel;
    StepGridOverlay stepGridOverlay;
    TransportOverlay transportOverlay;
    ParameterLanesOverlay parameterLanesOverlay;
    MacroKnobsOverlay macroKnobsOverlay;
    ProbabilityKnobsOverlay probabilityKnobsOverlay;
    LfosOverlay lfosOverlay;
    HeaderOverlay headerOverlay;
    EncodersOverlay encodersOverlay;
    SettingsOverlay settingsOverlay;
    juce::Image backgroundImage;
    AboutOverlay aboutOverlay { layout, lookAndFeel };

    uint64_t lastSyncedRevision = 0;
    int blinkTicks = 0;
    bool blinkPhase = true;

    static constexpr int baseWidth  = 2752;
    static constexpr int baseHeight = 1536;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NeostepX1AudioProcessorEditor)
};
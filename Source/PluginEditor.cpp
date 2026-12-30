#include "PluginEditor.h"

#if __has_include("BinaryData.h")
 #include "BinaryData.h"
#endif

NeostepX1AudioProcessorEditor::NeostepX1AudioProcessorEditor (NeostepX1AudioProcessor& p)
    : AudioProcessorEditor (&p),
      audioProcessor (p),
      stepGridOverlay (layout, lookAndFeel),
      transportOverlay (audioProcessor, layout, lookAndFeel),
      parameterLanesOverlay (audioProcessor, layout, lookAndFeel),
      macroKnobsOverlay (audioProcessor, layout, lookAndFeel),
      probabilityKnobsOverlay (audioProcessor, layout, lookAndFeel),
      lfosOverlay (audioProcessor, layout, lookAndFeel),
      headerOverlay (audioProcessor, layout, lookAndFeel),
      encodersOverlay (audioProcessor, layout, lookAndFeel),
      settingsOverlay (audioProcessor, layout, lookAndFeel)
{
    setLookAndFeel (&lookAndFeel);

    #if JUCE_MODULE_AVAILABLE_juce_gui_basics && __has_include("BinaryData.h")
        if (BinaryData::background_main_png != nullptr && BinaryData::background_main_pngSize > 0)
        {
            backgroundImage = juce::ImageCache::getFromMemory (BinaryData::background_main_png,
                                                           BinaryData::background_main_pngSize);
        }
    #endif

    addAndMakeVisible (stepGridOverlay);
    addAndMakeVisible (parameterLanesOverlay);
    addAndMakeVisible (macroKnobsOverlay);
    addAndMakeVisible (probabilityKnobsOverlay);
    addAndMakeVisible (lfosOverlay);
    addAndMakeVisible (encodersOverlay);
    addAndMakeVisible (transportOverlay);
    addAndMakeVisible (headerOverlay);
    addChildComponent (settingsOverlay);
    settingsOverlay.setVisible (audioProcessor.isSettingsOverlayOpen());
    stepGridOverlay.setSelectedTrack (audioProcessor.getSelectedTrack());

    addAndMakeVisible (aboutOverlay);
    aboutOverlay.setVisible (false);

    for (int t = 0; t < StepGridOverlay::numTracks; ++t)
    {
        stepGridOverlay.setTrackPitchMode (t, audioProcessor.isTrackPitchMode (t));
        stepGridOverlay.setTrackMidiChannel (t, audioProcessor.getTrackMidiChannel (t));
        stepGridOverlay.setTrackMute (t, audioProcessor.isTrackMute (t));
        stepGridOverlay.setTrackSolo (t, audioProcessor.isTrackSolo (t));
        stepGridOverlay.setTrackGroove (t, audioProcessor.getTrackGrooveMode (t), audioProcessor.getTrackGrooveAmount (t));
        stepGridOverlay.setTrackLength (t, audioProcessor.getTrackLength (t));

        for (int s = 0; s < StepGridOverlay::numSteps; ++s)
            stepGridOverlay.setStepActive (t, s, audioProcessor.isStepActive (t, s));
    }

    stepGridOverlay.setOnStepToggled ([this] (int trackIndex, int stepIndex, bool isActive)
    {
        audioProcessor.setStepActive (trackIndex, stepIndex, isActive);
    });

    stepGridOverlay.setOnTrackSelected ([this] (int trackIndex)
    {
        audioProcessor.setSelectedTrack (trackIndex);
    });

    stepGridOverlay.setOnPitchModeToggled ([this] (int trackIndex, bool isPitchMode)
    {
        audioProcessor.setTrackPitchMode (trackIndex, isPitchMode);
    });

    stepGridOverlay.setOnTrackChannelChanged ([this] (int trackIndex, int newChannel)
    {
        audioProcessor.setTrackMidiChannel (trackIndex, newChannel);
    });

    stepGridOverlay.setOnTrackMuteChanged ([this] (int trackIndex, bool isMuted)
    {
        audioProcessor.setTrackMute (trackIndex, isMuted);
    });

    stepGridOverlay.setOnTrackSoloChanged ([this] (int trackIndex, bool isSoloed)
    {
        audioProcessor.setTrackSolo (trackIndex, isSoloed);
    });

    stepGridOverlay.setOnTrackGrooveChanged ([this] (int trackIndex,
                                                    NeostepX1AudioProcessor::GrooveMode mode,
                                                    float amount)
    {
        audioProcessor.setTrackGrooveMode (trackIndex, mode);
        audioProcessor.setTrackGrooveAmount (trackIndex, amount);
    });

    stepGridOverlay.setOnTrackLengthChanged ([this] (int trackIndex, int newLength)
    {
        audioProcessor.setTrackLength (trackIndex, newLength);
    });

    stepGridOverlay.setOnViewChanged ([this] (StepGridOverlay::ViewMode mode, int pageOffset)
    {
        parameterLanesOverlay.setGridViewState (mode, pageOffset);
    });

    headerOverlay.onAboutRequested = [this]()
    {
        if (!settingsOverlay.isVisible())
            aboutOverlay.show();
    };

    aboutOverlay.toFront (false);

    settingsOverlay.getUiScale = []()
    {
        return NeostepX1AudioProcessor::getSharedUiScale();
    };

    settingsOverlay.onUiScaleChanged = [this] (float newScale)
    {
        const float clamped = juce::jlimit (0.5f, 1.75f, newScale);
        NeostepX1AudioProcessor::setSharedUiScale (clamped);

        const int targetW = static_cast<int> (std::round (NeostepLayout::baseWidth * clamped));
        const int targetH = static_cast<int> (std::round (NeostepLayout::baseHeight * clamped));
        setSize (targetW, targetH);
    };

    setResizable (true, true);
    const int minW = static_cast<int> (std::round (NeostepLayout::baseWidth * 0.5f));
    const int minH = static_cast<int> (std::round (NeostepLayout::baseHeight * 0.5f));
    const int maxW = static_cast<int> (std::round (NeostepLayout::baseWidth * 1.75f));
    const int maxH = static_cast<int> (std::round (NeostepLayout::baseHeight * 1.75f));
    setResizeLimits (minW, minH, maxW, maxH);
    getConstrainer()->setFixedAspectRatio (static_cast<double> (NeostepLayout::baseWidth) / static_cast<double> (NeostepLayout::baseHeight));

    const float initialScale = juce::jlimit (0.5f, 1.75f, NeostepX1AudioProcessor::getSharedUiScale());
    setSize (static_cast<int> (std::round (NeostepLayout::baseWidth * initialScale)),
             static_cast<int> (std::round (NeostepLayout::baseHeight * initialScale)));

    startTimerHz (30);
}

NeostepX1AudioProcessorEditor::~NeostepX1AudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void NeostepX1AudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0c1018));

    if (backgroundImage.isValid())
    {
        g.drawImageWithin (backgroundImage,
                           0, 0, getWidth(), getHeight(),
                           juce::RectanglePlacement::stretchToFit);
    }
}

void NeostepX1AudioProcessorEditor::resized()
{
    const auto bounds = getLocalBounds();
    stepGridOverlay.setBounds (bounds);
    parameterLanesOverlay.setBounds (bounds);
    macroKnobsOverlay.setBounds (bounds);
    probabilityKnobsOverlay.setBounds (bounds);
    lfosOverlay.setBounds (bounds);
    encodersOverlay.setBounds (bounds);
    transportOverlay.setBounds (bounds);
    headerOverlay.setBounds (bounds);
    settingsOverlay.setBounds (bounds);
    aboutOverlay.setBounds (bounds);
    aboutOverlay.toFront (false);
}

void NeostepX1AudioProcessorEditor::timerCallback()
{
    for (int t = 0; t < StepGridOverlay::numTracks; ++t)
        stepGridOverlay.setPlayheadStep (t, audioProcessor.getPlayheadStep (t));

    const auto rev = audioProcessor.getStateRevision();
    if (rev != lastSyncedRevision)
    {
        lastSyncedRevision = rev;
        stepGridOverlay.setSelectedTrack (audioProcessor.getSelectedTrack());

        for (int t = 0; t < StepGridOverlay::numTracks; ++t)
        {
            stepGridOverlay.setTrackPitchMode (t, audioProcessor.isTrackPitchMode (t));
            stepGridOverlay.setTrackMidiChannel (t, audioProcessor.getTrackMidiChannel (t));
            stepGridOverlay.setTrackMute (t, audioProcessor.isTrackMute (t));
            stepGridOverlay.setTrackSolo (t, audioProcessor.isTrackSolo (t));
            stepGridOverlay.setTrackGroove (t, audioProcessor.getTrackGrooveMode (t), audioProcessor.getTrackGrooveAmount (t));
            stepGridOverlay.setTrackLength (t, audioProcessor.getTrackLength (t));

            for (int s = 0; s < StepGridOverlay::numSteps; ++s)
                stepGridOverlay.setStepActive (t, s, audioProcessor.isStepActive (t, s));
        }
    }

    const auto state      = audioProcessor.getTransportState();
    const bool needsBlink = (state == NeostepX1AudioProcessor::TransportState::Paused)
                         || audioProcessor.isRecArmed();

    if (needsBlink)
    {
        ++blinkTicks;
        if (blinkTicks >= 14)
        {
            blinkTicks = 0;
            blinkPhase = ! blinkPhase;
        }
    }
    else
    {
        blinkTicks = 0;
        blinkPhase = true;
    }

    transportOverlay.setBlinkOn (blinkPhase);
    transportOverlay.refreshFromProcessor();
    parameterLanesOverlay.refreshFromProcessor();
    macroKnobsOverlay.refreshFromProcessor();
    probabilityKnobsOverlay.refreshFromProcessor();
    lfosOverlay.refreshFromProcessor();
    encodersOverlay.refreshFromProcessor();
    headerOverlay.refreshFromProcessor();
    settingsOverlay.refreshFromProcessor();
}
#include "PluginProcessor.h"
#include "PluginEditor.h"

NeostepX1AudioProcessor::NeostepX1AudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
     : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      #endif
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     #endif
                       )
#endif
{
    for (auto& track : stepActive)
        for (auto& s : track)
            s.store (false, std::memory_order_relaxed);

    for (auto& track : stepFiredInCycle)
        for (auto& f : track)
            f.store (false, std::memory_order_relaxed);

    for (auto& p : playheadStep)
        p.store (-1, std::memory_order_relaxed);

    for (auto& len : trackLength)
        len.store (16, std::memory_order_relaxed);
}

NeostepX1AudioProcessor::~NeostepX1AudioProcessor() = default;

const juce::String NeostepX1AudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool NeostepX1AudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool NeostepX1AudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool NeostepX1AudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double NeostepX1AudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int NeostepX1AudioProcessor::getNumPrograms()
{
    return 1;
}

int NeostepX1AudioProcessor::getCurrentProgram()
{
    return 0;
}

void NeostepX1AudioProcessor::setCurrentProgram (int)
{
}

const juce::String NeostepX1AudioProcessor::getProgramName (int)
{
    return {};
}

void NeostepX1AudioProcessor::changeProgramName (int, const juce::String&)
{
}

void NeostepX1AudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    stepProgressSamples = 0.0;
    lastHostPlaying = false;
    lastHostPpq = 0.0;
    lastHostTimeSec = 0.0;
    lastHostTimeSamples = 0;
}

void NeostepX1AudioProcessor::releaseResources()
{
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool NeostepX1AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
  #endif
}
#endif

void NeostepX1AudioProcessor::resetSequenceToStart (int initialPlayheadValue) noexcept
{
    for (auto& p : playheadStep)
        p.store (initialPlayheadValue, std::memory_order_relaxed);

    for (auto& track : stepFiredInCycle)
        for (auto& f : track)
            f.store (false, std::memory_order_relaxed);

    stepProgressSamples = 0.0;
    hasStartedOnce = false;
}

void NeostepX1AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                              juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    midiMessages.clear();

    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return;

    const bool useHostSync = hostSyncEnabled.load (std::memory_order_acquire);
    double effectiveBpm = internalBpm.load (std::memory_order_relaxed);
    bool hostIsPlaying = false;
    bool hasHostPosition = false;

    double currentPpq = 0.0;
    bool hasPpq = false;

    double currentTimeSec = 0.0;
    bool hasTimeSec = false;

    int64_t currentTimeSamples = 0;
    bool hasTimeSamples = false;

    if (auto* playHead = getPlayHead())
    {
        if (const auto pos = playHead->getPosition())
        {
            hasHostPosition = true;
            hostIsPlaying = pos->getIsPlaying();

            if (pos->getBpm().hasValue() && *pos->getBpm() > 20.0)
                effectiveBpm = *pos->getBpm();

            if (pos->getPpqPosition().hasValue())
            {
                currentPpq = *pos->getPpqPosition();
                hasPpq = true;
            }

            if (pos->getTimeInSeconds().hasValue())
            {
                currentTimeSec = *pos->getTimeInSeconds();
                hasTimeSec = true;
            }

            if (pos->getTimeInSamples().hasValue())
            {
                currentTimeSamples = *pos->getTimeInSamples();
                hasTimeSamples = true;
            }
        }
    }

    displayBpm.store (effectiveBpm, std::memory_order_release);

    auto currentState = transportState.load (std::memory_order_acquire);

    if (useHostSync && hasHostPosition)
    {
        const bool ppqAtZero     = hasPpq && (currentPpq <= 0.001);
        const bool secAtZero     = hasTimeSec && (currentTimeSec <= 0.001);
        const bool samplesAtZero = hasTimeSamples && (currentTimeSamples <= 64);

        const bool isAtStart = ppqAtZero || secAtZero || samplesAtZero;

        const bool movedBackToStart =
            (hasPpq && ppqAtZero && lastHostPpq > 0.001)
         || (hasTimeSec && secAtZero && lastHostTimeSec > 0.001)
         || (hasTimeSamples && samplesAtZero && lastHostTimeSamples > 64);

        // 1. Rücksprung auf Anfang
        if (movedBackToStart || (! hostIsPlaying && isAtStart && currentState == TransportState::Paused))
        {
            resetSequenceToStart (-1);

            if (! hostIsPlaying)
            {
                currentState = TransportState::Stopped;
                transportState.store (TransportState::Stopped, std::memory_order_release);
                recordingActive.store (false, std::memory_order_release);
            }
            else
            {
                hasStartedOnce = true;
            }
        }
        // 2. Host läuft bzw. wechselt auf Play -> sauber auf Playing setzen
        else if (hostIsPlaying && (! lastHostPlaying || currentState != TransportState::Playing))
        {
            if (! hasStartedOnce || isAtStart || currentState == TransportState::Stopped)
            {
                resetSequenceToStart (-1);
                hasStartedOnce = true;
            }

            currentState = TransportState::Playing;
            transportState.store (TransportState::Playing, std::memory_order_release);

            if (recArmed.load (std::memory_order_acquire))
                recordingActive.store (true, std::memory_order_release);
        }
        // 3. Host pausiert Wiedergabe
        else if (! hostIsPlaying && lastHostPlaying)
        {
            recordingActive.store (false, std::memory_order_release);

            if (currentState == TransportState::Playing)
            {
                currentState = TransportState::Paused;
                transportState.store (TransportState::Paused, std::memory_order_release);
            }
        }

        lastHostPlaying = hostIsPlaying;
        if (hasPpq)         lastHostPpq = currentPpq;
        if (hasTimeSec)     lastHostTimeSec = currentTimeSec;
        if (hasTimeSamples) lastHostTimeSamples = currentTimeSamples;
    }

    const bool shouldAdvance = useHostSync
        ? (hostIsPlaying && currentState == TransportState::Playing)
        : (currentState == TransportState::Playing);

    if (! shouldAdvance)
        return;

    const double samplesPerBeat = (currentSampleRate * 60.0) / juce::jmax (20.0, effectiveBpm);
    const double samplesPerStep = juce::jmax (1.0, samplesPerBeat * 0.25);
    const bool isLoop = loopEnabled.load (std::memory_order_acquire);

    for (int sample = 0; sample < numSamples; ++sample)
    {
        if (stepProgressSamples <= 0.0)
        {
            bool anyTrackStillRunning = false;

            for (int t = 0; t < numTracks; ++t)
            {
                const auto st = static_cast<size_t> (t);
                const int activeLength = juce::jlimit (1, numSteps, trackLength[st].load (std::memory_order_relaxed));
                const int curStep = playheadStep[st].load (std::memory_order_relaxed);

                int nextStep = curStep + 1;
                if (nextStep >= activeLength)
                {
                    if (isLoop)
                    {
                        nextStep = 0;
                        for (auto& f : stepFiredInCycle[st])
                            f.store (false, std::memory_order_relaxed);
                        anyTrackStillRunning = true;
                    }
                    else
                    {
                        nextStep = activeLength - 1;
                        continue;
                    }
                }
                else
                {
                    anyTrackStillRunning = true;
                }

                const auto ss = static_cast<size_t> (nextStep);
                playheadStep[st].store (nextStep, std::memory_order_relaxed);

                const bool alreadyFired = stepFiredInCycle[st][ss].load (std::memory_order_relaxed);
                if (! alreadyFired && stepActive[st][ss].load (std::memory_order_relaxed))
                {
                    stepFiredInCycle[st][ss].store (true, std::memory_order_relaxed);
                    const int noteNumber  = 36 + t;
                    const int midiChannel = t + 1;
                    midiMessages.addEvent (juce::MidiMessage::noteOn (midiChannel, noteNumber, (juce::uint8) 100), sample);
                    midiMessages.addEvent (juce::MidiMessage::noteOff (midiChannel, noteNumber),
                                          juce::jmin (numSamples - 1, sample + 128));
                }
            }

            if (! isLoop && ! anyTrackStillRunning)
            {
                transportState.store (TransportState::Stopped, std::memory_order_release);
                recordingActive.store (false, std::memory_order_release);
                break;
            }

            stepProgressSamples += samplesPerStep;
        }

        stepProgressSamples -= 1.0;
    }
}

bool NeostepX1AudioProcessor::hasEditor() const
{
    return true;
}

juce::AudioProcessorEditor* NeostepX1AudioProcessor::createEditor()
{
    return new NeostepX1AudioProcessorEditor (*this);
}

void NeostepX1AudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree state ("NeostepX1State");
    state.setProperty ("version", 1, nullptr);
    state.setProperty ("selectedTrack", getSelectedTrack(), nullptr);
    state.setProperty ("loopEnabled", isLoopEnabled(), nullptr);
    state.setProperty ("hostSyncEnabled", isHostSyncEnabled(), nullptr);
    state.setProperty ("internalBpm", internalBpm.load (std::memory_order_relaxed), nullptr);

    for (int t = 0; t < numTracks; ++t)
    {
        juce::String mask;
        mask.preallocateBytes (numSteps);

        for (int s = 0; s < numSteps; ++s)
            mask << (isStepActive (t, s) ? "1" : "0");

        const juce::String prefix = "track_" + juce::String (t) + "_";
        state.setProperty (prefix + "steps", mask, nullptr);
        state.setProperty (prefix + "length", getTrackLength (t), nullptr);
    }

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void NeostepX1AudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0)
        return;

    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        const auto state = juce::ValueTree::fromXml (*xml);
        if (! state.isValid() || ! state.hasType ("NeostepX1State"))
            return;

        setSelectedTrack (static_cast<int> (state.getProperty ("selectedTrack", 0)));
        loopEnabled.store (static_cast<bool> (state.getProperty ("loopEnabled", true)), std::memory_order_release);
        hostSyncEnabled.store (static_cast<bool> (state.getProperty ("hostSyncEnabled", true)), std::memory_order_release);

        const double loadedBpm = juce::jlimit (20.0, 300.0, static_cast<double> (state.getProperty ("internalBpm", 120.0)));
        internalBpm.store (loadedBpm, std::memory_order_release);
        displayBpm.store (loadedBpm, std::memory_order_release);

        for (int t = 0; t < numTracks; ++t)
        {
            const juce::String prefix = "track_" + juce::String (t) + "_";

            const int loadedLen = static_cast<int> (state.getProperty (prefix + "length", 16));
            setTrackLength (t, loadedLen);

            const auto mask = state.getProperty (prefix + "steps", "").toString();
            for (int s = 0; s < numSteps; ++s)
            {
                const bool active = (s < mask.length()) && (mask[s] == juce::juce_wchar ('1'));
                setStepActive (t, s, active);
            }
        }

        bumpStateRevision();
    }
}

void NeostepX1AudioProcessor::bumpStateRevision() noexcept
{
    stateRevision.fetch_add (1, std::memory_order_release);
}

uint64_t NeostepX1AudioProcessor::getStateRevision() const noexcept
{
    return stateRevision.load (std::memory_order_acquire);
}

void NeostepX1AudioProcessor::setTrackLength (int trackIndex, int length) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks)
    {
        const int clampedLen = juce::jlimit (1, numSteps, length);
        trackLength[static_cast<size_t> (trackIndex)].store (clampedLen, std::memory_order_relaxed);
        bumpStateRevision();
    }
}

int NeostepX1AudioProcessor::getTrackLength (int trackIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks)
        return 16;

    return trackLength[static_cast<size_t> (trackIndex)].load (std::memory_order_relaxed);
}

void NeostepX1AudioProcessor::setStepActive (int trackIndex, int stepIndex, bool active) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks && stepIndex >= 0 && stepIndex < numSteps)
    {
        const auto st = static_cast<size_t> (trackIndex);
        const auto ss = static_cast<size_t> (stepIndex);
        stepActive[st][ss].store (active, std::memory_order_relaxed);
        if (! active)
            stepFiredInCycle[st][ss].store (false, std::memory_order_relaxed);
        bumpStateRevision();
    }
}

bool NeostepX1AudioProcessor::isStepActive (int trackIndex, int stepIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks || stepIndex < 0 || stepIndex >= numSteps)
        return false;

    return stepActive[static_cast<size_t> (trackIndex)][static_cast<size_t> (stepIndex)]
        .load (std::memory_order_relaxed);
}

void NeostepX1AudioProcessor::setSelectedTrack (int trackIndex) noexcept
{
    const int clamped = juce::jlimit (0, numTracks - 1, trackIndex);
    selectedTrack.store (clamped, std::memory_order_relaxed);
    bumpStateRevision();
}

int NeostepX1AudioProcessor::getSelectedTrack() const noexcept
{
    return selectedTrack.load (std::memory_order_relaxed);
}

int NeostepX1AudioProcessor::getPlayheadStep (int trackIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks)
        return -1;

    return playheadStep[static_cast<size_t> (trackIndex)].load (std::memory_order_relaxed);
}

void NeostepX1AudioProcessor::pressPlay() noexcept
{
    const auto current = transportState.load (std::memory_order_acquire);

    if (current == TransportState::Playing)
    {
        transportState.store (TransportState::Paused, std::memory_order_release);
        recordingActive.store (false, std::memory_order_release);
    }
    else
    {
        if (! hasStartedOnce)
        {
            resetSequenceToStart (-1);
            hasStartedOnce = true;
        }

        transportState.store (TransportState::Playing, std::memory_order_release);
        if (recArmed.load (std::memory_order_acquire))
            recordingActive.store (true, std::memory_order_release);
    }
}

void NeostepX1AudioProcessor::pressStop() noexcept
{
    const auto current = transportState.load (std::memory_order_acquire);

    if (current == TransportState::Playing)
    {
        transportState.store (TransportState::Paused, std::memory_order_release);
        recordingActive.store (false, std::memory_order_release);
    }
    else
    {
        transportState.store (TransportState::Stopped, std::memory_order_release);
        recordingActive.store (false, std::memory_order_release);
        resetSequenceToStart (-1);
    }
}

void NeostepX1AudioProcessor::toggleLoop() noexcept
{
    const bool next = ! loopEnabled.load (std::memory_order_acquire);
    loopEnabled.store (next, std::memory_order_release);
}

void NeostepX1AudioProcessor::pressRec() noexcept
{
    const auto current = transportState.load (std::memory_order_acquire);

    if (current == TransportState::Stopped)
    {
        const bool nextArmed = ! recArmed.load (std::memory_order_acquire);
        recArmed.store (nextArmed, std::memory_order_release);
    }
    else
    {
        const bool nextRec = ! recordingActive.load (std::memory_order_acquire);
        recordingActive.store (nextRec, std::memory_order_release);
        if (! nextRec)
            recArmed.store (false, std::memory_order_release);
    }
}

void NeostepX1AudioProcessor::toggleHostSync() noexcept
{
    const bool next = ! hostSyncEnabled.load (std::memory_order_acquire);
    hostSyncEnabled.store (next, std::memory_order_release);

    if (! next)
        displayBpm.store (internalBpm.load (std::memory_order_relaxed), std::memory_order_release);
}

void NeostepX1AudioProcessor::tapTempo() noexcept
{
    const int64_t nowMs = juce::Time::currentTimeMillis();

    if (lastTapTimeMs > 0)
    {
        const double deltaMs = static_cast<double> (nowMs - lastTapTimeMs);
        if (deltaMs >= 250.0 && deltaMs <= 2000.0)
        {
            const double tappedBpm = juce::jlimit (30.0, 240.0, 60000.0 / deltaMs);
            internalBpm.store (tappedBpm, std::memory_order_release);
            if (! hostSyncEnabled.load (std::memory_order_acquire))
                displayBpm.store (tappedBpm, std::memory_order_release);
        }
    }

    lastTapTimeMs = nowMs;
    hostSyncEnabled.store (false, std::memory_order_release);
    displayBpm.store (internalBpm.load (std::memory_order_relaxed), std::memory_order_release);
}

void NeostepX1AudioProcessor::setInternalBpm (double newBpm) noexcept
{
    const double clamped = juce::jlimit (20.0, 300.0, newBpm);
    internalBpm.store (clamped, std::memory_order_release);
    hostSyncEnabled.store (false, std::memory_order_release);
    displayBpm.store (clamped, std::memory_order_release);
}

double NeostepX1AudioProcessor::getInternalBpm() const noexcept
{
    return internalBpm.load (std::memory_order_acquire);
}

NeostepX1AudioProcessor::TransportState NeostepX1AudioProcessor::getTransportState() const noexcept
{
    return transportState.load (std::memory_order_acquire);
}

bool NeostepX1AudioProcessor::isLoopEnabled() const noexcept
{
    return loopEnabled.load (std::memory_order_acquire);
}

bool NeostepX1AudioProcessor::isRecArmed() const noexcept
{
    return recArmed.load (std::memory_order_acquire);
}

bool NeostepX1AudioProcessor::isRecording() const noexcept
{
    return recordingActive.load (std::memory_order_acquire);
}

bool NeostepX1AudioProcessor::isHostSyncEnabled() const noexcept
{
    return hostSyncEnabled.load (std::memory_order_acquire);
}

double NeostepX1AudioProcessor::getDisplayBpm() const noexcept
{
    return displayBpm.load (std::memory_order_acquire);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NeostepX1AudioProcessor();
}
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace
{
    juce::String buildIntCsv (const std::array<std::atomic<int>, NeostepX1AudioProcessor::numSteps>& arr)
    {
        juce::StringArray tokens;
        tokens.ensureStorageAllocated (NeostepX1AudioProcessor::numSteps);
        for (int s = 0; s < NeostepX1AudioProcessor::numSteps; ++s)
            tokens.add (juce::String (arr[static_cast<size_t> (s)].load (std::memory_order_relaxed)));
        return tokens.joinIntoString (",");
    }

    juce::String buildFloatCsv (const std::array<std::atomic<float>, NeostepX1AudioProcessor::numSteps>& arr)
    {
        juce::StringArray tokens;
        tokens.ensureStorageAllocated (NeostepX1AudioProcessor::numSteps);
        for (int s = 0; s < NeostepX1AudioProcessor::numSteps; ++s)
            tokens.add (juce::String (arr[static_cast<size_t> (s)].load (std::memory_order_relaxed), 3));
        return tokens.joinIntoString (",");
    }
}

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

    for (int t = 0; t < numTracks; ++t)
    {
        const int defaultDrumNote = getDefaultNoteForTrack (t, false);
        for (int s = 0; s < numSteps; ++s)
            stepPitch[static_cast<size_t> (t)][static_cast<size_t> (s)].store (defaultDrumNote, std::memory_order_relaxed);
    }

    for (auto& track : stepVelocity)
        for (auto& v : track)
            v.store (100, std::memory_order_relaxed);

    for (auto& track : stepGate)
        for (auto& g : track)
            g.store (0.5f, std::memory_order_relaxed);

    for (auto& track : stepProb)
        for (auto& pr : track)
            pr.store (1.0f, std::memory_order_relaxed);

    for (auto& track : stepCc1)
        for (auto& c : track)
            c.store (0, std::memory_order_relaxed);

    for (auto& track : stepCc2)
        for (auto& c : track)
            c.store (0, std::memory_order_relaxed);

    for (auto& p : playheadStep)
        p.store (-1, std::memory_order_relaxed);

    for (auto& len : trackLength)
        len.store (16, std::memory_order_relaxed);

    for (auto& pm : trackPitchMode)
        pm.store (false, std::memory_order_relaxed);

    for (auto& ch : trackMidiChannel)
        ch.store (0, std::memory_order_relaxed); // 0 = DEF

    for (auto& c : liveClearedTrackInCycle)
        c.store (false, std::memory_order_relaxed);
}

NeostepX1AudioProcessor::~NeostepX1AudioProcessor() = default;

int NeostepX1AudioProcessor::getDefaultNoteForTrack (int trackIndex, bool pitchMode) noexcept
{
    if (pitchMode)
        return 60;

    return juce::jlimit (0, 127, 36 + juce::jlimit (0, numTracks - 1, trackIndex));
}

void NeostepX1AudioProcessor::applyModeNoteDefaultsOnSwitch (int trackIndex, bool newPitchMode) noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks)
        return;

    const auto t = static_cast<size_t> (trackIndex);
    const int oldDefault = getDefaultNoteForTrack (trackIndex, ! newPitchMode);
    const int newDefault = getDefaultNoteForTrack (trackIndex, newPitchMode);

    if (oldDefault == newDefault)
        return;

    for (int s = 0; s < numSteps; ++s)
    {
        const auto ss = static_cast<size_t> (s);
        if (stepPitch[t][ss].load (std::memory_order_relaxed) == oldDefault)
            stepPitch[t][ss].store (newDefault, std::memory_order_relaxed);
    }
}

const juce::String NeostepX1AudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool NeostepX1AudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return true;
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

    for (auto& c : liveClearedTrackInCycle)
        c.store (false, std::memory_order_relaxed);

    for (auto& p : pendingNoteOffs)
        p.active = false;

    needsAllNotesOff.store (false, std::memory_order_relaxed);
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

void NeostepX1AudioProcessor::flushPendingNoteOffs (juce::MidiBuffer& midiMessages, int sampleOffset) noexcept
{
    for (auto& p : pendingNoteOffs)
    {
        if (p.active)
        {
            midiMessages.addEvent (juce::MidiMessage::noteOff (p.channel, p.noteNumber), sampleOffset);
            p.active = false;
        }
    }
}

int NeostepX1AudioProcessor::resolveTrackOutputChannel (int trackIndex, bool isPitchMode) const noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks)
    {
        const int ch = trackMidiChannel[static_cast<size_t> (trackIndex)].load (std::memory_order_acquire);
        if (ch >= 1 && ch <= 16)
            return ch;
    }

    const int fallback = isPitchMode
        ? defaultPitchOutputChannel.load (std::memory_order_acquire)
        : defaultDrumOutputChannel.load (std::memory_order_acquire);
    return juce::jlimit (1, 16, fallback);
}

void NeostepX1AudioProcessor::resetSequenceToStart (int initialPlayheadValue) noexcept
{
    for (auto& p : playheadStep)
        p.store (initialPlayheadValue, std::memory_order_relaxed);

    for (auto& track : stepFiredInCycle)
        for (auto& f : track)
            f.store (false, std::memory_order_relaxed);

    for (auto& c : liveClearedTrackInCycle)
        c.store (false, std::memory_order_relaxed);

    stepRecordCursor.store (0, std::memory_order_relaxed);
    stepProgressSamples = 0.0;
    hasStartedOnce = false;
    needsAllNotesOff.store (true, std::memory_order_release);
}

void NeostepX1AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                              juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    juce::MidiBuffer incomingMidi;
    incomingMidi.swapWith (midiMessages);
    midiMessages.clear();

    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return;

    if (needsAllNotesOff.exchange (false, std::memory_order_acq_rel))
        flushPendingNoteOffs (midiMessages, 0);

    for (auto& p : pendingNoteOffs)
    {
        if (! p.active)
            continue;

        if (p.remainingSamples < numSamples)
        {
            midiMessages.addEvent (juce::MidiMessage::noteOff (p.channel, p.noteNumber),
                                  juce::jmax (0, p.remainingSamples));
            p.active = false;
        }
        else
        {
            p.remainingSamples -= numSamples;
        }
    }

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

        if (movedBackToStart || (! hostIsPlaying && isAtStart && currentState == TransportState::Paused))
        {
            resetSequenceToStart (-1);
            flushPendingNoteOffs (midiMessages, 0);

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
        else if (hostIsPlaying && (! lastHostPlaying || currentState != TransportState::Playing))
        {
            if (! hasStartedOnce || isAtStart || currentState == TransportState::Stopped)
            {
                resetSequenceToStart (-1);
                flushPendingNoteOffs (midiMessages, 0);
                hasStartedOnce = true;
            }

            currentState = TransportState::Playing;
            transportState.store (TransportState::Playing, std::memory_order_release);

            if (recArmed.load (std::memory_order_acquire))
                recordingActive.store (true, std::memory_order_release);
        }
        else if (! hostIsPlaying && lastHostPlaying)
        {
            recordingActive.store (false, std::memory_order_release);
            flushPendingNoteOffs (midiMessages, 0);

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

    const auto activeMode    = recordMode.load (std::memory_order_acquire);
    const bool isRecNow      = recordingActive.load (std::memory_order_acquire);
    const int targetTrack    = juce::jlimit (0, numTracks - 1, selectedTrack.load (std::memory_order_acquire));
    const auto stTarget      = static_cast<size_t> (targetTrack);
    const int targetLen      = juce::jlimit (1, numSteps, trackLength[stTarget].load (std::memory_order_relaxed));
    const bool isPitchTarget = trackPitchMode[stTarget].load (std::memory_order_acquire);
    const int recInChannel   = recordingInputChannel.load (std::memory_order_acquire);

    for (const auto metadata : incomingMidi)
    {
        const auto msg = metadata.getMessage();
        if (! msg.isNoteOn())
            continue;

        if (recInChannel >= 1 && recInChannel <= 16 && msg.getChannel() != recInChannel)
            continue;

        const int incomingNote = juce::jlimit (0, 127, msg.getNoteNumber());
        const int incomingVel  = juce::jlimit (1, 127, static_cast<int> (msg.getVelocity()));

        if (activeMode == RecordMode::Step)
        {
            const int cursor = juce::jlimit (0, targetLen - 1, stepRecordCursor.load (std::memory_order_relaxed));
            const auto ss = static_cast<size_t> (cursor);

            stepActive[stTarget][ss].store (true, std::memory_order_relaxed);
            stepFiredInCycle[stTarget][ss].store (true, std::memory_order_relaxed);
            if (isPitchTarget)
                stepPitch[stTarget][ss].store (incomingNote, std::memory_order_relaxed);
            stepVelocity[stTarget][ss].store (incomingVel, std::memory_order_relaxed);

            playheadStep[stTarget].store (cursor, std::memory_order_relaxed);
            stepRecordCursor.store ((cursor + 1) % targetLen, std::memory_order_relaxed);
            bumpStateRevision();
        }
        else if (shouldAdvance && isRecNow)
        {
            int targetStep = playheadStep[stTarget].load (std::memory_order_relaxed);
            if (targetStep < 0)
                targetStep = 0;
            targetStep = juce::jlimit (0, targetLen - 1, targetStep);
            const auto ss = static_cast<size_t> (targetStep);

            if (activeMode == RecordMode::Live && ! liveClearedTrackInCycle[stTarget].load (std::memory_order_relaxed))
            {
                for (int s = 0; s < targetLen; ++s)
                    stepActive[stTarget][static_cast<size_t> (s)].store (false, std::memory_order_relaxed);

                liveClearedTrackInCycle[stTarget].store (true, std::memory_order_relaxed);
            }

            stepActive[stTarget][ss].store (true, std::memory_order_relaxed);
            stepFiredInCycle[stTarget][ss].store (true, std::memory_order_relaxed);
            if (isPitchTarget)
                stepPitch[stTarget][ss].store (incomingNote, std::memory_order_relaxed);
            stepVelocity[stTarget][ss].store (incomingVel, std::memory_order_relaxed);

            bumpStateRevision();
        }
    }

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
                        liveClearedTrackInCycle[st].store (false, std::memory_order_relaxed);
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

                    const float prob = juce::jlimit (0.0f, 1.0f, stepProb[st][ss].load (std::memory_order_relaxed));
                    if (prob <= 0.0f || (prob < 1.0f && stepRandom.nextFloat() >= prob))
                        continue;

                    const bool isPitch = trackPitchMode[st].load (std::memory_order_acquire);
                    const int noteNumber = juce::jlimit (0, 127, stepPitch[st][ss].load (std::memory_order_relaxed));
                    const int velocity = juce::jlimit (1, 127, stepVelocity[st][ss].load (std::memory_order_relaxed));
                    const float gateRatio = juce::jlimit (0.05f, 1.0f, stepGate[st][ss].load (std::memory_order_relaxed));
                    const int gateSamples = juce::jmax (1, static_cast<int> (std::round (samplesPerStep * gateRatio)));
                    const int midiChannel = resolveTrackOutputChannel (t, isPitch);

                    for (auto& p : pendingNoteOffs)
                    {
                        if (p.active && p.channel == midiChannel && p.noteNumber == noteNumber)
                        {
                            midiMessages.addEvent (juce::MidiMessage::noteOff (p.channel, p.noteNumber), sample);
                            p.active = false;
                        }
                    }

                    midiMessages.addEvent (juce::MidiMessage::noteOn (midiChannel, noteNumber, static_cast<juce::uint8> (velocity)), sample);

                    const int noteOffSample = sample + gateSamples;
                    if (noteOffSample < numSamples)
                    {
                        midiMessages.addEvent (juce::MidiMessage::noteOff (midiChannel, noteNumber), noteOffSample);
                    }
                    else
                    {
                        for (auto& p : pendingNoteOffs)
                        {
                            if (! p.active)
                            {
                                p.active = true;
                                p.channel = midiChannel;
                                p.noteNumber = noteNumber;
                                p.remainingSamples = noteOffSample - numSamples;
                                break;
                            }
                        }
                    }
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
    state.setProperty ("version", 5, nullptr);
    state.setProperty ("selectedTrack", getSelectedTrack(), nullptr);
    state.setProperty ("loopEnabled", isLoopEnabled(), nullptr);
    state.setProperty ("hostSyncEnabled", isHostSyncEnabled(), nullptr);
    state.setProperty ("internalBpm", internalBpm.load (std::memory_order_relaxed), nullptr);
    state.setProperty ("recordMode", static_cast<int> (getRecordMode()), nullptr);
    state.setProperty ("recordingInputChannel", getRecordingInputChannel(), nullptr);
    state.setProperty ("defaultPitchOutputChannel", getDefaultPitchOutputChannel(), nullptr);
    state.setProperty ("defaultDrumOutputChannel", getDefaultDrumOutputChannel(), nullptr);

    for (int t = 0; t < numTracks; ++t)
    {
        const auto st = static_cast<size_t> (t);
        juce::String mask;
        mask.preallocateBytes (numSteps);

        for (int s = 0; s < numSteps; ++s)
            mask << (isStepActive (t, s) ? "1" : "0");

        const juce::String prefix = "track_" + juce::String (t) + "_";
        state.setProperty (prefix + "steps", mask, nullptr);
        state.setProperty (prefix + "length", getTrackLength (t), nullptr);
        state.setProperty (prefix + "pitchMode", isTrackPitchMode (t), nullptr);
        state.setProperty (prefix + "midiChannel", getTrackMidiChannel (t), nullptr);
        state.setProperty (prefix + "pitches", buildIntCsv (stepPitch[st]), nullptr);
        state.setProperty (prefix + "velocities", buildIntCsv (stepVelocity[st]), nullptr);
        state.setProperty (prefix + "gates", buildFloatCsv (stepGate[st]), nullptr);
        state.setProperty (prefix + "probs", buildFloatCsv (stepProb[st]), nullptr);
        state.setProperty (prefix + "cc1", buildIntCsv (stepCc1[st]), nullptr);
        state.setProperty (prefix + "cc2", buildIntCsv (stepCc2[st]), nullptr);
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

        const int loadedMode = juce::jlimit (0, 2, static_cast<int> (state.getProperty ("recordMode", static_cast<int> (RecordMode::Live))));
        recordMode.store (static_cast<RecordMode> (loadedMode), std::memory_order_release);

        setRecordingInputChannel (static_cast<int> (state.getProperty ("recordingInputChannel", 0)));
        setDefaultPitchOutputChannel (static_cast<int> (state.getProperty ("defaultPitchOutputChannel", 1)));
        setDefaultDrumOutputChannel (static_cast<int> (state.getProperty ("defaultDrumOutputChannel", 10)));

        const double loadedBpm = juce::jlimit (20.0, 300.0, static_cast<double> (state.getProperty ("internalBpm", 120.0)));
        internalBpm.store (loadedBpm, std::memory_order_release);
        displayBpm.store (loadedBpm, std::memory_order_release);

        for (int t = 0; t < numTracks; ++t)
        {
            const auto st = static_cast<size_t> (t);
            const juce::String prefix = "track_" + juce::String (t) + "_";

            const int loadedLen = static_cast<int> (state.getProperty (prefix + "length", 16));
            setTrackLength (t, loadedLen);

            const bool loadedPitch = static_cast<bool> (state.getProperty (prefix + "pitchMode", false));
            trackPitchMode[st].store (loadedPitch, std::memory_order_release);

            setTrackMidiChannel (t, static_cast<int> (state.getProperty (prefix + "midiChannel", 0)));

            const auto mask = state.getProperty (prefix + "steps", "").toString();
            for (int s = 0; s < numSteps; ++s)
            {
                const bool active = (s < mask.length()) && (mask[s] == juce::juce_wchar ('1'));
                setStepActive (t, s, active);
            }

            const int fallbackNote = getDefaultNoteForTrack (t, loadedPitch);
            juce::StringArray pitchTokens;
            pitchTokens.addTokens (state.getProperty (prefix + "pitches", "").toString(), ",", "");
            for (int s = 0; s < numSteps; ++s)
            {
                const int pVal = (s < pitchTokens.size()) ? pitchTokens[s].getIntValue() : fallbackNote;
                stepPitch[st][static_cast<size_t> (s)].store (juce::jlimit (0, 127, pVal), std::memory_order_relaxed);
            }

            juce::StringArray velTokens;
            velTokens.addTokens (state.getProperty (prefix + "velocities", "").toString(), ",", "");
            for (int s = 0; s < numSteps; ++s)
            {
                const int vVal = (s < velTokens.size()) ? velTokens[s].getIntValue() : 100;
                stepVelocity[st][static_cast<size_t> (s)].store (juce::jlimit (1, 127, vVal), std::memory_order_relaxed);
            }

            juce::StringArray gateTokens;
            gateTokens.addTokens (state.getProperty (prefix + "gates", "").toString(), ",", "");
            for (int s = 0; s < numSteps; ++s)
            {
                const float gVal = (s < gateTokens.size()) ? gateTokens[s].getFloatValue() : 0.5f;
                stepGate[st][static_cast<size_t> (s)].store (juce::jlimit (0.05f, 1.0f, gVal), std::memory_order_relaxed);
            }

            juce::StringArray probTokens;
            probTokens.addTokens (state.getProperty (prefix + "probs", "").toString(), ",", "");
            for (int s = 0; s < numSteps; ++s)
            {
                const float prVal = (s < probTokens.size()) ? probTokens[s].getFloatValue() : 1.0f;
                stepProb[st][static_cast<size_t> (s)].store (juce::jlimit (0.0f, 1.0f, prVal), std::memory_order_relaxed);
            }

            juce::StringArray cc1Tokens;
            cc1Tokens.addTokens (state.getProperty (prefix + "cc1", "").toString(), ",", "");
            for (int s = 0; s < numSteps; ++s)
            {
                const int c1Val = (s < cc1Tokens.size()) ? cc1Tokens[s].getIntValue() : 0;
                stepCc1[st][static_cast<size_t> (s)].store (juce::jlimit (0, 127, c1Val), std::memory_order_relaxed);
            }

            juce::StringArray cc2Tokens;
            cc2Tokens.addTokens (state.getProperty (prefix + "cc2", "").toString(), ",", "");
            for (int s = 0; s < numSteps; ++s)
            {
                const int c2Val = (s < cc2Tokens.size()) ? cc2Tokens[s].getIntValue() : 0;
                stepCc2[st][static_cast<size_t> (s)].store (juce::jlimit (0, 127, c2Val), std::memory_order_relaxed);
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
    return selectedTrack.load (std::memory_order_acquire);
}

void NeostepX1AudioProcessor::setTrackPitchMode (int trackIndex, bool pitchMode) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks)
    {
        const auto st = static_cast<size_t> (trackIndex);
        const bool prev = trackPitchMode[st].load (std::memory_order_acquire);
        if (prev != pitchMode)
        {
            trackPitchMode[st].store (pitchMode, std::memory_order_release);
            applyModeNoteDefaultsOnSwitch (trackIndex, pitchMode);
            bumpStateRevision();
        }
    }
}

void NeostepX1AudioProcessor::toggleTrackPitchMode (int trackIndex) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks)
    {
        const auto st = static_cast<size_t> (trackIndex);
        const bool next = ! trackPitchMode[st].load (std::memory_order_acquire);
        trackPitchMode[st].store (next, std::memory_order_release);
        applyModeNoteDefaultsOnSwitch (trackIndex, next);
        bumpStateRevision();
    }
}

bool NeostepX1AudioProcessor::isTrackPitchMode (int trackIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks)
        return false;

    return trackPitchMode[static_cast<size_t> (trackIndex)].load (std::memory_order_acquire);
}

void NeostepX1AudioProcessor::setTrackMidiChannel (int trackIndex, int channel) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks)
    {
        const int clamped = juce::jlimit (0, 16, channel);
        trackMidiChannel[static_cast<size_t> (trackIndex)].store (clamped, std::memory_order_release);
        bumpStateRevision();
    }
}

int NeostepX1AudioProcessor::getTrackMidiChannel (int trackIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks)
        return 0;

    return trackMidiChannel[static_cast<size_t> (trackIndex)].load (std::memory_order_acquire);
}

void NeostepX1AudioProcessor::setRecordingInputChannel (int channel) noexcept
{
    recordingInputChannel.store (juce::jlimit (0, 16, channel), std::memory_order_release);
}

int NeostepX1AudioProcessor::getRecordingInputChannel() const noexcept
{
    return recordingInputChannel.load (std::memory_order_acquire);
}

void NeostepX1AudioProcessor::setDefaultPitchOutputChannel (int channel) noexcept
{
    defaultPitchOutputChannel.store (juce::jlimit (1, 16, channel), std::memory_order_release);
}

int NeostepX1AudioProcessor::getDefaultPitchOutputChannel() const noexcept
{
    return defaultPitchOutputChannel.load (std::memory_order_acquire);
}

void NeostepX1AudioProcessor::setDefaultDrumOutputChannel (int channel) noexcept
{
    defaultDrumOutputChannel.store (juce::jlimit (1, 16, channel), std::memory_order_release);
}

int NeostepX1AudioProcessor::getDefaultDrumOutputChannel() const noexcept
{
    return defaultDrumOutputChannel.load (std::memory_order_acquire);
}

void NeostepX1AudioProcessor::setStepPitch (int trackIndex, int stepIndex, int midiNote) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks && stepIndex >= 0 && stepIndex < numSteps)
    {
        stepPitch[static_cast<size_t> (trackIndex)][static_cast<size_t> (stepIndex)]
            .store (juce::jlimit (0, 127, midiNote), std::memory_order_relaxed);
        bumpStateRevision();
    }
}

int NeostepX1AudioProcessor::getStepPitch (int trackIndex, int stepIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks || stepIndex < 0 || stepIndex >= numSteps)
        return 60;

    return stepPitch[static_cast<size_t> (trackIndex)][static_cast<size_t> (stepIndex)]
        .load (std::memory_order_relaxed);
}

void NeostepX1AudioProcessor::setStepVelocity (int trackIndex, int stepIndex, int velocity) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks && stepIndex >= 0 && stepIndex < numSteps)
    {
        stepVelocity[static_cast<size_t> (trackIndex)][static_cast<size_t> (stepIndex)]
            .store (juce::jlimit (1, 127, velocity), std::memory_order_relaxed);
        bumpStateRevision();
    }
}

int NeostepX1AudioProcessor::getStepVelocity (int trackIndex, int stepIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks || stepIndex < 0 || stepIndex >= numSteps)
        return 100;

    return stepVelocity[static_cast<size_t> (trackIndex)][static_cast<size_t> (stepIndex)]
        .load (std::memory_order_relaxed);
}

void NeostepX1AudioProcessor::setStepGate (int trackIndex, int stepIndex, float gate) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks && stepIndex >= 0 && stepIndex < numSteps)
    {
        stepGate[static_cast<size_t> (trackIndex)][static_cast<size_t> (stepIndex)]
            .store (juce::jlimit (0.05f, 1.0f, gate), std::memory_order_relaxed);
        bumpStateRevision();
    }
}

float NeostepX1AudioProcessor::getStepGate (int trackIndex, int stepIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks || stepIndex < 0 || stepIndex >= numSteps)
        return 0.5f;

    return stepGate[static_cast<size_t> (trackIndex)][static_cast<size_t> (stepIndex)]
        .load (std::memory_order_relaxed);
}

void NeostepX1AudioProcessor::setStepProb (int trackIndex, int stepIndex, float prob) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks && stepIndex >= 0 && stepIndex < numSteps)
    {
        stepProb[static_cast<size_t> (trackIndex)][static_cast<size_t> (stepIndex)]
            .store (juce::jlimit (0.0f, 1.0f, prob), std::memory_order_relaxed);
        bumpStateRevision();
    }
}

float NeostepX1AudioProcessor::getStepProb (int trackIndex, int stepIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks || stepIndex < 0 || stepIndex >= numSteps)
        return 1.0f;

    return stepProb[static_cast<size_t> (trackIndex)][static_cast<size_t> (stepIndex)]
        .load (std::memory_order_relaxed);
}

void NeostepX1AudioProcessor::setStepCc1 (int trackIndex, int stepIndex, int value) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks && stepIndex >= 0 && stepIndex < numSteps)
    {
        stepCc1[static_cast<size_t> (trackIndex)][static_cast<size_t> (stepIndex)]
            .store (juce::jlimit (0, 127, value), std::memory_order_relaxed);
        bumpStateRevision();
    }
}

int NeostepX1AudioProcessor::getStepCc1 (int trackIndex, int stepIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks || stepIndex < 0 || stepIndex >= numSteps)
        return 0;

    return stepCc1[static_cast<size_t> (trackIndex)][static_cast<size_t> (stepIndex)]
        .load (std::memory_order_relaxed);
}

void NeostepX1AudioProcessor::setStepCc2 (int trackIndex, int stepIndex, int value) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks && stepIndex >= 0 && stepIndex < numSteps)
    {
        stepCc2[static_cast<size_t> (trackIndex)][static_cast<size_t> (stepIndex)]
            .store (juce::jlimit (0, 127, value), std::memory_order_relaxed);
        bumpStateRevision();
    }
}

int NeostepX1AudioProcessor::getStepCc2 (int trackIndex, int stepIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks || stepIndex < 0 || stepIndex >= numSteps)
        return 0;

    return stepCc2[static_cast<size_t> (trackIndex)][static_cast<size_t> (stepIndex)]
        .load (std::memory_order_relaxed);
}

void NeostepX1AudioProcessor::clearSelectedTrack (bool resetParametersToDefaults) noexcept
{
    clearTrack (getSelectedTrack(), resetParametersToDefaults);
}

void NeostepX1AudioProcessor::clearTrack (int trackIndex, bool resetParametersToDefaults) noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks)
        return;

    const auto t = static_cast<size_t> (trackIndex);
    const int defaultNote = getDefaultNoteForTrack (trackIndex, isTrackPitchMode (trackIndex));

    for (int s = 0; s < numSteps; ++s)
    {
        const auto ss = static_cast<size_t> (s);
        stepActive[t][ss].store (false, std::memory_order_relaxed);
        stepFiredInCycle[t][ss].store (false, std::memory_order_relaxed);

        if (resetParametersToDefaults)
        {
            stepPitch[t][ss].store (defaultNote, std::memory_order_relaxed);
            stepVelocity[t][ss].store (100, std::memory_order_relaxed);
            stepGate[t][ss].store (0.5f, std::memory_order_relaxed);
            stepProb[t][ss].store (1.0f, std::memory_order_relaxed);
            stepCc1[t][ss].store (0, std::memory_order_relaxed);
            stepCc2[t][ss].store (0, std::memory_order_relaxed);
        }
    }

    if (resetParametersToDefaults)
        trackMidiChannel[t].store (0, std::memory_order_release);

    liveClearedTrackInCycle[t].store (false, std::memory_order_relaxed);
    if (trackIndex == getSelectedTrack())
        stepRecordCursor.store (0, std::memory_order_relaxed);

    bumpStateRevision();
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
        needsAllNotesOff.store (true, std::memory_order_release);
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
        needsAllNotesOff.store (true, std::memory_order_release);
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

void NeostepX1AudioProcessor::setRecordMode (RecordMode mode) noexcept
{
    recordMode.store (mode, std::memory_order_release);
    bumpStateRevision();
}

void NeostepX1AudioProcessor::cycleRecordMode() noexcept
{
    const int next = (static_cast<int> (recordMode.load (std::memory_order_acquire)) + 1) % 3;
    recordMode.store (static_cast<RecordMode> (next), std::memory_order_release);
    bumpStateRevision();
}

NeostepX1AudioProcessor::RecordMode NeostepX1AudioProcessor::getRecordMode() const noexcept
{
    return recordMode.load (std::memory_order_acquire);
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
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

    const char* grooveModeToName (NeostepX1AudioProcessor::GrooveMode mode) noexcept
    {
        switch (mode)
        {
            case NeostepX1AudioProcessor::GrooveMode::Off:     return "OFF";
            case NeostepX1AudioProcessor::GrooveMode::Swing:   return "SWING";
            case NeostepX1AudioProcessor::GrooveMode::Shuffle: return "SHUFFLE";
            case NeostepX1AudioProcessor::GrooveMode::Human:   return "HUMAN";
            case NeostepX1AudioProcessor::GrooveMode::Drunk:   return "DRUNK";
        }
        return "OFF";
    }

    NeostepX1AudioProcessor::GrooveMode grooveModeFromString (const juce::String& raw) noexcept
    {
        const juce::String s = raw.trim().toUpperCase();
        if (s == "SWING")   return NeostepX1AudioProcessor::GrooveMode::Swing;
        if (s == "SHUFFLE") return NeostepX1AudioProcessor::GrooveMode::Shuffle;
        if (s == "HUMAN")   return NeostepX1AudioProcessor::GrooveMode::Human;
        if (s == "DRUNK")   return NeostepX1AudioProcessor::GrooveMode::Drunk;
        return NeostepX1AudioProcessor::GrooveMode::Off;
    }

    const char* lfoWaveformToName (NeostepX1AudioProcessor::LfoWaveform wf) noexcept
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

    NeostepX1AudioProcessor::LfoWaveform lfoWaveformFromString (const juce::String& raw) noexcept
    {
        const juce::String s = raw.trim().toUpperCase();
        if (s == "TRI") return NeostepX1AudioProcessor::LfoWaveform::Triangle;
        if (s == "SAW") return NeostepX1AudioProcessor::LfoWaveform::Saw;
        if (s == "SQR") return NeostepX1AudioProcessor::LfoWaveform::Square;
        if (s == "RND") return NeostepX1AudioProcessor::LfoWaveform::Random;
        return NeostepX1AudioProcessor::LfoWaveform::Sine;
    }

    const char* lfoDestinationToName (NeostepX1AudioProcessor::LfoDestination d) noexcept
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

    NeostepX1AudioProcessor::LfoDestination lfoDestinationFromString (const juce::String& raw) noexcept
    {
        const juce::String s = raw.trim().toUpperCase();
        if (s == "PITCH") return NeostepX1AudioProcessor::LfoDestination::Pitch;
        if (s == "VEL")   return NeostepX1AudioProcessor::LfoDestination::Velocity;
        if (s == "GATE")  return NeostepX1AudioProcessor::LfoDestination::Gate;
        if (s == "CC1")   return NeostepX1AudioProcessor::LfoDestination::Cc1;
        if (s == "CC2")   return NeostepX1AudioProcessor::LfoDestination::Cc2;
        return NeostepX1AudioProcessor::LfoDestination::Off;
    }

    double deterministicStepNoise (int64_t stepTick, int trackIdx, int stepIdx) noexcept
    {
        uint64_t x = static_cast<uint64_t> (stepTick + 1) * 0x9e3779b97f4a7c15ULL;
        x ^= static_cast<uint64_t> (trackIdx + 1) * 0xbf58476d1ce4e5b9ULL;
        x ^= static_cast<uint64_t> (stepIdx + 1) * 0x94d049bb133111ebULL;
        x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
        x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
        x = x ^ (x >> 31);
        const double u = static_cast<double> (x & 0x001fffffffffffffULL) / static_cast<double> (0x0020000000000000ULL);
        return (u * 2.0) - 1.0;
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

    for (auto& track : liveClearedStepInCycle)
        for (auto& c : track)
            c.store (false, std::memory_order_relaxed);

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
        ch.store (0, std::memory_order_relaxed);

    for (auto& m : trackMute)
        m.store (false, std::memory_order_relaxed);

    for (auto& so : trackSolo)
        so.store (false, std::memory_order_relaxed);

    for (auto& gm : trackGrooveMode)
        gm.store (GrooveMode::Off, std::memory_order_relaxed);

    for (auto& ga : trackGrooveAmount)
        ga.store (0.0f, std::memory_order_relaxed);

    for (auto& mp : trackMacroPitchSemitones)
        mp.store (0, std::memory_order_relaxed);

    for (auto& mv : trackMacroVelocityDelta)
        mv.store (0, std::memory_order_relaxed);

    for (auto& mg : trackMacroGateScale)
        mg.store (1.0f, std::memory_order_relaxed);

    for (auto& pt : trackProbTrig)
        pt.store (1.0f, std::memory_order_relaxed);

    for (auto& pv : trackProbVel)
        pv.store (0.0f, std::memory_order_relaxed);

    for (auto& pg : trackProbGate)
        pg.store (0.0f, std::memory_order_relaxed);

    for (auto& po : trackProbOct)
        po.store (0.0f, std::memory_order_relaxed);

    for (auto& c : liveClearedTrackInCycle)
        c.store (false, std::memory_order_relaxed);

    for (int t = 0; t < numTracks; ++t)
    {
        const auto st = static_cast<size_t> (t);
        for (int i = 0; i < 2; ++i)
        {
            const auto idx = static_cast<size_t> (i);
            trackLfoWaveform[st][idx].store (LfoWaveform::Sine, std::memory_order_relaxed);
            trackLfoRate[st][idx].store (1.0f, std::memory_order_relaxed);
            trackLfoDepth[st][idx].store (0.0f, std::memory_order_relaxed);
            trackLfoDestination[st][idx].store (LfoDestination::Off, std::memory_order_relaxed);
            trackLfoPhaseVisual[st][idx].store (0.0f, std::memory_order_relaxed);
            trackLfoValueVisual[st][idx].store (0.0f, std::memory_order_relaxed);
            trackLfoPhase[st][idx] = 0.0;
            trackLfoHoldValue[st][idx] = 0.0f;
            trackLfoLastHoldBucket[st][idx] = -1;
        }
    }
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
    masterStepCounter = -1;
    lastHostPlaying = false;
    lastHostPpq = 0.0;
    lastHostTimeSec = 0.0;
    lastHostTimeSamples = 0;

    for (int t = 0; t < numTracks; ++t)
    {
        const auto st = static_cast<size_t> (t);
        for (int i = 0; i < 2; ++i)
        {
            const auto idx = static_cast<size_t> (i);
            trackLfoPhase[st][idx] = 0.0;
            trackLfoHoldValue[st][idx] = 0.0f;
            trackLfoLastHoldBucket[st][idx] = -1;
            trackLfoPhaseVisual[st][idx].store (0.0f, std::memory_order_relaxed);
            trackLfoValueVisual[st][idx].store (0.0f, std::memory_order_relaxed);
        }
    }

    for (auto& c : liveClearedTrackInCycle)
        c.store (false, std::memory_order_relaxed);

    for (auto& track : liveClearedStepInCycle)
        for (auto& c : track)
            c.store (false, std::memory_order_relaxed);

    for (auto& p : pendingNoteOffs)
        p.active = false;

    clearPendingGrooveNotes();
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

void NeostepX1AudioProcessor::clearPendingGrooveNotes() noexcept
{
    for (auto& g : pendingGrooveNotes)
        g.active = false;
}

void NeostepX1AudioProcessor::triggerNoteNow (juce::MidiBuffer& midiMessages,
                                             int sampleOffset,
                                             int midiChannel,
                                             int noteNumber,
                                             int velocity,
                                             int gateSamples) noexcept
{
    const int clampedOffset = juce::jlimit (0, juce::jmax (0, sampleOffset), sampleOffset);

    for (auto& p : pendingNoteOffs)
    {
        if (p.active && p.channel == midiChannel && p.noteNumber == noteNumber)
        {
            midiMessages.addEvent (juce::MidiMessage::noteOff (p.channel, p.noteNumber), clampedOffset);
            p.active = false;
        }
    }

    midiMessages.addEvent (juce::MidiMessage::noteOn (midiChannel, noteNumber, static_cast<juce::uint8> (velocity)),
                           clampedOffset);

    for (auto& p : pendingNoteOffs)
    {
        if (! p.active)
        {
            p.active = true;
            p.channel = midiChannel;
            p.noteNumber = noteNumber;
            p.remainingSamples = juce::jmax (1, gateSamples);
            break;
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

bool NeostepX1AudioProcessor::shouldTrackPlay (int trackIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks)
        return false;

    const auto st = static_cast<size_t> (trackIndex);
    if (trackMute[st].load (std::memory_order_acquire))
        return false;

    if (hasAnySoloTrack())
        return trackSolo[st].load (std::memory_order_acquire);

    return true;
}

int NeostepX1AudioProcessor::computeGrooveDelaySamples (int trackIndex,
                                                      int stepIndex,
                                                      double samplesPerStep) noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks)
        return 0;

    const auto st = static_cast<size_t> (trackIndex);
    const auto mode = trackGrooveMode[st].load (std::memory_order_acquire);
    const float amt = juce::jlimit (0.0f, 1.0f, trackGrooveAmount[st].load (std::memory_order_relaxed));

    if (mode == GrooveMode::Off || amt <= 0.0001f)
        return 0;

    const bool isOffBeat = ((stepIndex % 2) == 1);
    double ratio = 0.0;

    switch (mode)
    {
        case GrooveMode::Off:
            ratio = 0.0;
            break;

        case GrooveMode::Swing:
            if (isOffBeat)
                ratio = 0.45 * static_cast<double> (amt);
            break;

        case GrooveMode::Shuffle:
            if (isOffBeat)
                ratio = 0.60 * static_cast<double> (amt);
            else
                ratio = -0.05 * static_cast<double> (amt);
            break;

        case GrooveMode::Human:
        {
            const double n = deterministicStepNoise (masterStepCounter, trackIndex, stepIndex);
            ratio = n * 0.12 * static_cast<double> (amt);
            break;
        }

        case GrooveMode::Drunk:
        {
            const double n = deterministicStepNoise (masterStepCounter, trackIndex, stepIndex);
            const double baseLag = (isOffBeat ? 0.34 : 0.16) * static_cast<double> (amt);
            const double sluggishWobble = ((n + 1.0) * 0.5) * 0.14 * static_cast<double> (amt);
            ratio = juce::jlimit (0.0, 0.72, baseLag + sluggishWobble);
            break;
        }
    }

    const int delay = static_cast<int> (std::round (samplesPerStep * ratio));
    return juce::jlimit (0, juce::jmax (0, static_cast<int> (samplesPerStep) - 2), delay);
}

float NeostepX1AudioProcessor::evaluateLfoWaveform (int trackIndex, int lfoIndex, LfoWaveform wf, double phase) noexcept
{
    const double p = phase - std::floor (phase);
    const auto st = static_cast<size_t> (juce::jlimit (0, numTracks - 1, trackIndex));
    const auto idx = static_cast<size_t> (juce::jlimit (0, 1, lfoIndex));

    switch (wf)
    {
        case LfoWaveform::Sine:
            return static_cast<float> (std::sin (p * juce::MathConstants<double>::twoPi));

        case LfoWaveform::Triangle:
            return static_cast<float> (p < 0.5 ? (p * 4.0 - 1.0) : (3.0 - p * 4.0));

        case LfoWaveform::Saw:
            return static_cast<float> (p * 2.0 - 1.0);

        case LfoWaveform::Square:
            return (p < 0.5) ? 1.0f : -1.0f;

        case LfoWaveform::Random:
        {
            const float rateVal = juce::jmax (0.125f, trackLfoRate[st][idx].load (std::memory_order_relaxed));
            const int bucket = static_cast<int> (std::floor (phase * static_cast<double> (rateVal * 4.0f)));
            if (bucket != trackLfoLastHoldBucket[st][idx])
            {
                trackLfoLastHoldBucket[st][idx] = bucket;
                trackLfoHoldValue[st][idx] = stepRandom.nextFloat() * 2.0f - 1.0f;
            }
            return trackLfoHoldValue[st][idx];
        }
    }

    return 0.0f;
}

void NeostepX1AudioProcessor::resetSequenceToStart (int initialPlayheadValue) noexcept
{
    for (auto& p : playheadStep)
        p.store (initialPlayheadValue, std::memory_order_relaxed);

    for (auto& track : stepFiredInCycle)
        for (auto& f : track)
            f.store (false, std::memory_order_relaxed);

    for (auto& track : liveClearedStepInCycle)
        for (auto& c : track)
            c.store (false, std::memory_order_relaxed);

    for (auto& c : liveClearedTrackInCycle)
        c.store (false, std::memory_order_relaxed);

    for (int t = 0; t < numTracks; ++t)
    {
        const auto st = static_cast<size_t> (t);
        for (int i = 0; i < 2; ++i)
        {
            const auto idx = static_cast<size_t> (i);
            trackLfoPhase[st][idx] = 0.0;
            trackLfoHoldValue[st][idx] = 0.0f;
            trackLfoLastHoldBucket[st][idx] = -1;
            trackLfoPhaseVisual[st][idx].store (0.0f, std::memory_order_relaxed);
            trackLfoValueVisual[st][idx].store (0.0f, std::memory_order_relaxed);
        }
    }

    clearPendingGrooveNotes();
    stepRecordCursor.store (0, std::memory_order_relaxed);
    stepProgressSamples = 0.0;
    masterStepCounter = -1;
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
    {
        flushPendingNoteOffs (midiMessages, 0);
        clearPendingGrooveNotes();
    }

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
        const bool samplesAtZero = hasTimeSamples && (currentTimeSamples <= 256);

        const bool isAtStart = ppqAtZero || secAtZero || samplesAtZero;

        const bool movedBackToStart =
            (hasPpq && ppqAtZero && lastHostPpq > 0.001)
         || (hasTimeSec && secAtZero && lastHostTimeSec > 0.001)
         || (hasTimeSamples && samplesAtZero && lastHostTimeSamples > 256);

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
                {
                    stepActive[stTarget][static_cast<size_t> (s)].store (false, std::memory_order_relaxed);
                    liveClearedStepInCycle[stTarget][static_cast<size_t> (s)].store (false, std::memory_order_relaxed);
                }

                liveClearedTrackInCycle[stTarget].store (true, std::memory_order_relaxed);
            }

            if (activeMode == RecordMode::Live && ! liveClearedStepInCycle[stTarget][ss].load (std::memory_order_relaxed))
            {
                stepActive[stTarget][ss].store (false, std::memory_order_relaxed);
                liveClearedStepInCycle[stTarget][ss].store (true, std::memory_order_relaxed);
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
    const double samplesPerBar  = juce::jmax (1.0, samplesPerBeat * 4.0);
    const bool isLoop = loopEnabled.load (std::memory_order_acquire);

    for (int sample = 0; sample < numSamples; ++sample)
    {
        for (int t = 0; t < numTracks; ++t)
        {
            const auto st = static_cast<size_t> (t);
            for (int i = 0; i < 2; ++i)
            {
                const auto idx = static_cast<size_t> (i);
                const double r = static_cast<double> (juce::jlimit (0.125f, 8.0f, trackLfoRate[st][idx].load (std::memory_order_relaxed)));
                trackLfoPhase[st][idx] += r / samplesPerBar;
                if (trackLfoPhase[st][idx] >= 1024.0)
                    trackLfoPhase[st][idx] -= 1024.0;
            }
        }

        for (auto& g : pendingGrooveNotes)
        {
            if (! g.active)
                continue;

            if (g.delaySamples <= 0)
            {
                triggerNoteNow (midiMessages, sample, g.channel, g.noteNumber, g.velocity, g.gateSamples);
                g.active = false;
            }
            else
            {
                --g.delaySamples;
            }
        }

        if (stepProgressSamples <= 0.0)
        {
            ++masterStepCounter;
            bool anyTrackStillRunning = false;

            for (int t = 0; t < numTracks; ++t)
            {
                const auto st = static_cast<size_t> (t);
                const int activeLength = juce::jlimit (1, numSteps, trackLength[st].load (std::memory_order_relaxed));
                const int curStep = playheadStep[st].load (std::memory_order_relaxed);

                int nextStep = 0;
                if (isLoop)
                {
                    nextStep = static_cast<int> (masterStepCounter % static_cast<int64_t> (activeLength));
                    if (nextStep == 0)
                    {
                        for (auto& f : stepFiredInCycle[st])
                            f.store (false, std::memory_order_relaxed);
                        for (auto& c : liveClearedStepInCycle[st])
                            c.store (false, std::memory_order_relaxed);
                        liveClearedTrackInCycle[st].store (false, std::memory_order_relaxed);
                    }
                    anyTrackStillRunning = true;
                }
                else
                {
                    nextStep = curStep + 1;
                    if (nextStep >= activeLength)
                    {
                        nextStep = activeLength - 1;
                        continue;
                    }
                    anyTrackStillRunning = true;
                }

                const auto ss = static_cast<size_t> (nextStep);
                playheadStep[st].store (nextStep, std::memory_order_relaxed);

                const bool alreadyFired = stepFiredInCycle[st][ss].load (std::memory_order_relaxed);
                if (! alreadyFired && stepActive[st][ss].load (std::memory_order_relaxed))
                {
                    stepFiredInCycle[st][ss].store (true, std::memory_order_relaxed);

                    if (! shouldTrackPlay (t))
                        continue;

                    const float stepP     = juce::jlimit (0.0f, 1.0f, stepProb[st][ss].load (std::memory_order_relaxed));
                    const float trigScale = juce::jlimit (0.0f, 1.0f, trackProbTrig[st].load (std::memory_order_relaxed));
                    const float prob      = stepP * trigScale;
                    if (prob <= 0.0f || (prob < 1.0f && stepRandom.nextFloat() >= prob))
                        continue;

                    const bool isPitch    = trackPitchMode[st].load (std::memory_order_acquire);
                    const int midiChannel = resolveTrackOutputChannel (t, isPitch);

                    const int basePitch  = stepPitch[st][ss].load (std::memory_order_relaxed);
                    const int macroPitch = trackMacroPitchSemitones[st].load (std::memory_order_relaxed);
                    const float octProb  = juce::jlimit (0.0f, 1.0f, trackProbOct[st].load (std::memory_order_relaxed));
                    const int octShift   = (octProb > 0.0f && stepRandom.nextFloat() < octProb) ? 12 : 0;

                    const int baseVel    = stepVelocity[st][ss].load (std::memory_order_relaxed);
                    const int macroVel   = trackMacroVelocityDelta[st].load (std::memory_order_relaxed);
                    const float velProb  = juce::jlimit (0.0f, 1.0f, trackProbVel[st].load (std::memory_order_relaxed));
                    int velMod = 0;
                    if (velProb > 0.0f && stepRandom.nextFloat() < velProb)
                    {
                        const float span = 24.0f * velProb;
                        velMod = static_cast<int> (std::round ((stepRandom.nextFloat() * 2.0f - 1.0f) * span));
                    }

                    const float baseGate  = stepGate[st][ss].load (std::memory_order_relaxed);
                    const float macroGate = trackMacroGateScale[st].load (std::memory_order_relaxed);
                    const float gateProb  = juce::jlimit (0.0f, 1.0f, trackProbGate[st].load (std::memory_order_relaxed));
                    float gateMod = 1.0f;
                    if (gateProb > 0.0f && stepRandom.nextFloat() < gateProb)
                    {
                        const float deltaGate = (stepRandom.nextFloat() * 2.0f - 1.0f) * 0.45f * gateProb;
                        gateMod = juce::jlimit (0.25f, 1.85f, 1.0f + deltaGate);
                    }

                    int lfoPitchMod = 0;
                    int lfoVelMod   = 0;
                    float lfoGateMul = 1.0f;

                    for (int i = 0; i < 2; ++i)
                    {
                        const auto idx = static_cast<size_t> (i);
                        const auto dest = trackLfoDestination[st][idx].load (std::memory_order_acquire);
                        const float depth = juce::jlimit (0.0f, 1.0f, trackLfoDepth[st][idx].load (std::memory_order_relaxed));
                        if (dest == LfoDestination::Off || depth <= 0.0001f)
                            continue;

                        const float val = evaluateLfoWaveform (t, i, trackLfoWaveform[st][idx].load (std::memory_order_acquire), trackLfoPhase[st][idx]);

                        if (dest == LfoDestination::Pitch)
                            lfoPitchMod += static_cast<int> (std::round (val * depth * 12.0f));
                        else if (dest == LfoDestination::Velocity)
                            lfoVelMod += static_cast<int> (std::round (val * depth * 48.0f));
                        else if (dest == LfoDestination::Gate)
                            lfoGateMul *= juce::jlimit (0.25f, 2.0f, 1.0f + val * depth * 0.6f);
                        else if (dest == LfoDestination::Cc1 || dest == LfoDestination::Cc2)
                        {
                            const int ccNum = (dest == LfoDestination::Cc1) ? 1 : 74;
                            const float norm01 = juce::jlimit (0.0f, 1.0f, 0.5f + 0.5f * val * depth);
                            const int ccVal = juce::jlimit (0, 127, static_cast<int> (std::round (norm01 * 127.0f)));
                            midiMessages.addEvent (juce::MidiMessage::controllerEvent (midiChannel, ccNum, ccVal), sample);
                        }
                    }

                    const int noteNumber = juce::jlimit (0, 127, basePitch + macroPitch + octShift + lfoPitchMod);
                    const int velocity   = juce::jlimit (1, 127, baseVel + macroVel + velMod + lfoVelMod);
                    const float gateRatio = juce::jlimit (0.05f, 1.0f, baseGate * macroGate * gateMod);
                    const int gateSamples = juce::jmax (1, static_cast<int> (std::round (samplesPerStep * gateRatio * lfoGateMul)));
                    const int delaySamples = computeGrooveDelaySamples (t, nextStep, samplesPerStep);

                    if (delaySamples <= 0)
                    {
                        triggerNoteNow (midiMessages, sample, midiChannel, noteNumber, velocity, gateSamples);
                    }
                    else
                    {
                        bool queued = false;
                        for (auto& g : pendingGrooveNotes)
                        {
                            if (! g.active)
                            {
                                g.active = true;
                                g.channel = midiChannel;
                                g.noteNumber = noteNumber;
                                g.velocity = velocity;
                                g.gateSamples = gateSamples;
                                g.delaySamples = delaySamples;
                                queued = true;
                                break;
                            }
                        }

                        if (! queued)
                            triggerNoteNow (midiMessages, sample, midiChannel, noteNumber, velocity, gateSamples);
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

        for (int t = 0; t < numTracks; ++t)
        {
            const auto st = static_cast<size_t> (t);
            for (int i = 0; i < 2; ++i)
            {
                const auto idx = static_cast<size_t> (i);
                const auto wf = trackLfoWaveform[st][idx].load (std::memory_order_acquire);
                const float val = evaluateLfoWaveform (t, i, wf, trackLfoPhase[st][idx]);
                const double wrappedPhase = trackLfoPhase[st][idx] - std::floor (trackLfoPhase[st][idx]);
                trackLfoPhaseVisual[st][idx].store (static_cast<float> (wrappedPhase), std::memory_order_relaxed);
                trackLfoValueVisual[st][idx].store (val, std::memory_order_relaxed);
            }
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
    state.setProperty ("version", 8, nullptr);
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
        state.setProperty (prefix + "mute", isTrackMute (t), nullptr);
        state.setProperty (prefix + "solo", isTrackSolo (t), nullptr);
        state.setProperty (prefix + "grooveMode", grooveModeToName (getTrackGrooveMode (t)), nullptr);
        state.setProperty (prefix + "grooveAmount", getTrackGrooveAmount (t), nullptr);
        state.setProperty (prefix + "macroPitch", getTrackMacroPitchSemitones (t), nullptr);
        state.setProperty (prefix + "macroVel", getTrackMacroVelocityDelta (t), nullptr);
        state.setProperty (prefix + "macroGate", getTrackMacroGateScale (t), nullptr);
        state.setProperty (prefix + "probTrig", getTrackProbTrig (t), nullptr);
        state.setProperty (prefix + "probVel",  getTrackProbVel (t),  nullptr);
        state.setProperty (prefix + "probGate", getTrackProbGate (t), nullptr);
        state.setProperty (prefix + "probOct",  getTrackProbOct (t),  nullptr);

        for (int i = 0; i < 2; ++i)
        {
            const juce::String lfoPfx = prefix + "lfo" + juce::String (i + 1) + "_";
            state.setProperty (lfoPfx + "wave",  lfoWaveformToName (getTrackLfoWaveform (t, i)), nullptr);
            state.setProperty (lfoPfx + "rate",  getTrackLfoRate (t, i), nullptr);
            state.setProperty (lfoPfx + "depth", getTrackLfoDepth (t, i), nullptr);
            state.setProperty (lfoPfx + "dest",  lfoDestinationToName (getTrackLfoDestination (t, i)), nullptr);
        }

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

        // Legacy-Fallback aus v7 (falls global gespeichert)
        const float legacyProbTrig = static_cast<float> (state.getProperty ("probTrig", 1.0f));
        const float legacyProbVel  = static_cast<float> (state.getProperty ("probVel",  0.0f));
        const float legacyProbGate = static_cast<float> (state.getProperty ("probGate", 0.0f));
        const float legacyProbOct  = static_cast<float> (state.getProperty ("probOct",  0.0f));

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
            setTrackMute (t, static_cast<bool> (state.getProperty (prefix + "mute", false)));
            setTrackSolo (t, static_cast<bool> (state.getProperty (prefix + "solo", false)));
            setTrackGrooveMode (t, grooveModeFromString (state.getProperty (prefix + "grooveMode", "OFF").toString()));
            setTrackGrooveAmount (t, static_cast<float> (state.getProperty (prefix + "grooveAmount", 0.0f)));
            setTrackMacroPitchSemitones (t, static_cast<int> (state.getProperty (prefix + "macroPitch", 0)));
            setTrackMacroVelocityDelta (t, static_cast<int> (state.getProperty (prefix + "macroVel", 0)));
            setTrackMacroGateScale (t, static_cast<float> (state.getProperty (prefix + "macroGate", 1.0f)));

            setTrackProbTrig (t, static_cast<float> (state.getProperty (prefix + "probTrig", legacyProbTrig)));
            setTrackProbVel  (t, static_cast<float> (state.getProperty (prefix + "probVel",  legacyProbVel)));
            setTrackProbGate (t, static_cast<float> (state.getProperty (prefix + "probGate", legacyProbGate)));
            setTrackProbOct  (t, static_cast<float> (state.getProperty (prefix + "probOct",  legacyProbOct)));

            for (int i = 0; i < 2; ++i)
            {
                const juce::String legacyPfx = "lfo" + juce::String (i + 1) + "_";
                const juce::String lfoPfx    = prefix + legacyPfx;

                setTrackLfoWaveform (t, i, lfoWaveformFromString (state.getProperty (lfoPfx + "wave",
                                                                                     state.getProperty (legacyPfx + "wave", "SIN")).toString()));
                setTrackLfoRate (t, i, static_cast<float> (state.getProperty (lfoPfx + "rate",
                                                                              state.getProperty (legacyPfx + "rate", 1.0f))));
                setTrackLfoDepth (t, i, static_cast<float> (state.getProperty (lfoPfx + "depth",
                                                                               state.getProperty (legacyPfx + "depth", 0.0f))));
                setTrackLfoDestination (t, i, lfoDestinationFromString (state.getProperty (lfoPfx + "dest",
                                                                                           state.getProperty (legacyPfx + "dest", "OFF")).toString()));
            }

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

void NeostepX1AudioProcessor::setTrackMute (int trackIndex, bool muted) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks)
    {
        trackMute[static_cast<size_t> (trackIndex)].store (muted, std::memory_order_release);
        bumpStateRevision();
    }
}

void NeostepX1AudioProcessor::toggleTrackMute (int trackIndex) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks)
    {
        const auto st = static_cast<size_t> (trackIndex);
        trackMute[st].store (! trackMute[st].load (std::memory_order_acquire), std::memory_order_release);
        bumpStateRevision();
    }
}

bool NeostepX1AudioProcessor::isTrackMute (int trackIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks)
        return false;

    return trackMute[static_cast<size_t> (trackIndex)].load (std::memory_order_acquire);
}

void NeostepX1AudioProcessor::setTrackSolo (int trackIndex, bool soloed) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks)
    {
        trackSolo[static_cast<size_t> (trackIndex)].store (soloed, std::memory_order_release);
        bumpStateRevision();
    }
}

void NeostepX1AudioProcessor::toggleTrackSolo (int trackIndex) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks)
    {
        const auto st = static_cast<size_t> (trackIndex);
        trackSolo[st].store (! trackSolo[st].load (std::memory_order_acquire), std::memory_order_release);
        bumpStateRevision();
    }
}

bool NeostepX1AudioProcessor::isTrackSolo (int trackIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks)
        return false;

    return trackSolo[static_cast<size_t> (trackIndex)].load (std::memory_order_acquire);
}

bool NeostepX1AudioProcessor::hasAnySoloTrack() const noexcept
{
    for (int t = 0; t < numTracks; ++t)
    {
        if (trackSolo[static_cast<size_t> (t)].load (std::memory_order_acquire))
            return true;
    }
    return false;
}

bool NeostepX1AudioProcessor::isTrackAudible (int trackIndex) const noexcept
{
    return shouldTrackPlay (trackIndex);
}

void NeostepX1AudioProcessor::setTrackGrooveMode (int trackIndex, GrooveMode mode) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks)
    {
        trackGrooveMode[static_cast<size_t> (trackIndex)].store (mode, std::memory_order_release);
        bumpStateRevision();
    }
}

void NeostepX1AudioProcessor::cycleTrackGrooveMode (int trackIndex, int delta) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks)
    {
        const auto st = static_cast<size_t> (trackIndex);
        constexpr int modeCount = 5;
        const int cur = static_cast<int> (trackGrooveMode[st].load (std::memory_order_acquire));
        const int next = ((cur + delta) % modeCount + modeCount) % modeCount;
        trackGrooveMode[st].store (static_cast<GrooveMode> (next), std::memory_order_release);
        bumpStateRevision();
    }
}

NeostepX1AudioProcessor::GrooveMode NeostepX1AudioProcessor::getTrackGrooveMode (int trackIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks)
        return GrooveMode::Off;

    return trackGrooveMode[static_cast<size_t> (trackIndex)].load (std::memory_order_acquire);
}

void NeostepX1AudioProcessor::setTrackGrooveAmount (int trackIndex, float amount) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks)
    {
        trackGrooveAmount[static_cast<size_t> (trackIndex)]
            .store (juce::jlimit (0.0f, 1.0f, amount), std::memory_order_release);
        bumpStateRevision();
    }
}

float NeostepX1AudioProcessor::getTrackGrooveAmount (int trackIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks)
        return 0.0f;

    return trackGrooveAmount[static_cast<size_t> (trackIndex)].load (std::memory_order_relaxed);
}

void NeostepX1AudioProcessor::setTrackMacroPitchSemitones (int trackIndex, int semitones) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks)
    {
        trackMacroPitchSemitones[static_cast<size_t> (trackIndex)]
            .store (juce::jlimit (-24, 24, semitones), std::memory_order_release);
        bumpStateRevision();
    }
}

int NeostepX1AudioProcessor::getTrackMacroPitchSemitones (int trackIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks)
        return 0;

    return trackMacroPitchSemitones[static_cast<size_t> (trackIndex)].load (std::memory_order_relaxed);
}

void NeostepX1AudioProcessor::setTrackMacroVelocityDelta (int trackIndex, int delta) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks)
    {
        trackMacroVelocityDelta[static_cast<size_t> (trackIndex)]
            .store (juce::jlimit (-64, 64, delta), std::memory_order_release);
        bumpStateRevision();
    }
}

int NeostepX1AudioProcessor::getTrackMacroVelocityDelta (int trackIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks)
        return 0;

    return trackMacroVelocityDelta[static_cast<size_t> (trackIndex)].load (std::memory_order_relaxed);
}

void NeostepX1AudioProcessor::setTrackMacroGateScale (int trackIndex, float scale) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks)
    {
        trackMacroGateScale[static_cast<size_t> (trackIndex)]
            .store (juce::jlimit (0.25f, 2.0f, scale), std::memory_order_release);
        bumpStateRevision();
    }
}

float NeostepX1AudioProcessor::getTrackMacroGateScale (int trackIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks)
        return 1.0f;

    return trackMacroGateScale[static_cast<size_t> (trackIndex)].load (std::memory_order_relaxed);
}

void NeostepX1AudioProcessor::setTrackProbTrig (int trackIndex, float prob) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks)
    {
        trackProbTrig[static_cast<size_t> (trackIndex)]
            .store (juce::jlimit (0.0f, 1.0f, prob), std::memory_order_release);
        bumpStateRevision();
    }
}

float NeostepX1AudioProcessor::getTrackProbTrig (int trackIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks)
        return 1.0f;

    return trackProbTrig[static_cast<size_t> (trackIndex)].load (std::memory_order_relaxed);
}

void NeostepX1AudioProcessor::setTrackProbVel (int trackIndex, float prob) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks)
    {
        trackProbVel[static_cast<size_t> (trackIndex)]
            .store (juce::jlimit (0.0f, 1.0f, prob), std::memory_order_release);
        bumpStateRevision();
    }
}

float NeostepX1AudioProcessor::getTrackProbVel (int trackIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks)
        return 0.0f;

    return trackProbVel[static_cast<size_t> (trackIndex)].load (std::memory_order_relaxed);
}

void NeostepX1AudioProcessor::setTrackProbGate (int trackIndex, float prob) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks)
    {
        trackProbGate[static_cast<size_t> (trackIndex)]
            .store (juce::jlimit (0.0f, 1.0f, prob), std::memory_order_release);
        bumpStateRevision();
    }
}

float NeostepX1AudioProcessor::getTrackProbGate (int trackIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks)
        return 0.0f;

    return trackProbGate[static_cast<size_t> (trackIndex)].load (std::memory_order_relaxed);
}

void NeostepX1AudioProcessor::setTrackProbOct (int trackIndex, float prob) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks)
    {
        trackProbOct[static_cast<size_t> (trackIndex)]
            .store (juce::jlimit (0.0f, 1.0f, prob), std::memory_order_release);
        bumpStateRevision();
    }
}

float NeostepX1AudioProcessor::getTrackProbOct (int trackIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks)
        return 0.0f;

    return trackProbOct[static_cast<size_t> (trackIndex)].load (std::memory_order_relaxed);
}

void NeostepX1AudioProcessor::setTrackLfoWaveform (int trackIndex, int lfoIndex, LfoWaveform waveform) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks && lfoIndex >= 0 && lfoIndex < 2)
    {
        trackLfoWaveform[static_cast<size_t> (trackIndex)][static_cast<size_t> (lfoIndex)]
            .store (waveform, std::memory_order_release);
        bumpStateRevision();
    }
}

void NeostepX1AudioProcessor::cycleTrackLfoWaveform (int trackIndex, int lfoIndex, int delta) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks && lfoIndex >= 0 && lfoIndex < 2)
    {
        const auto st = static_cast<size_t> (trackIndex);
        const auto idx = static_cast<size_t> (lfoIndex);
        constexpr int count = 5;
        const int cur = static_cast<int> (trackLfoWaveform[st][idx].load (std::memory_order_acquire));
        const int next = ((cur + delta) % count + count) % count;
        trackLfoWaveform[st][idx].store (static_cast<LfoWaveform> (next), std::memory_order_release);
        bumpStateRevision();
    }
}

NeostepX1AudioProcessor::LfoWaveform NeostepX1AudioProcessor::getTrackLfoWaveform (int trackIndex, int lfoIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks || lfoIndex < 0 || lfoIndex >= 2)
        return LfoWaveform::Sine;

    return trackLfoWaveform[static_cast<size_t> (trackIndex)][static_cast<size_t> (lfoIndex)].load (std::memory_order_acquire);
}

void NeostepX1AudioProcessor::setTrackLfoRate (int trackIndex, int lfoIndex, float cyclesPerBar) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks && lfoIndex >= 0 && lfoIndex < 2)
    {
        trackLfoRate[static_cast<size_t> (trackIndex)][static_cast<size_t> (lfoIndex)]
            .store (juce::jlimit (0.125f, 8.0f, cyclesPerBar), std::memory_order_release);
        bumpStateRevision();
    }
}

float NeostepX1AudioProcessor::getTrackLfoRate (int trackIndex, int lfoIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks || lfoIndex < 0 || lfoIndex >= 2)
        return 1.0f;

    return trackLfoRate[static_cast<size_t> (trackIndex)][static_cast<size_t> (lfoIndex)].load (std::memory_order_relaxed);
}

void NeostepX1AudioProcessor::setTrackLfoDepth (int trackIndex, int lfoIndex, float depth) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks && lfoIndex >= 0 && lfoIndex < 2)
    {
        trackLfoDepth[static_cast<size_t> (trackIndex)][static_cast<size_t> (lfoIndex)]
            .store (juce::jlimit (0.0f, 1.0f, depth), std::memory_order_release);
        bumpStateRevision();
    }
}

float NeostepX1AudioProcessor::getTrackLfoDepth (int trackIndex, int lfoIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks || lfoIndex < 0 || lfoIndex >= 2)
        return 0.0f;

    return trackLfoDepth[static_cast<size_t> (trackIndex)][static_cast<size_t> (lfoIndex)].load (std::memory_order_relaxed);
}

void NeostepX1AudioProcessor::setTrackLfoDestination (int trackIndex, int lfoIndex, LfoDestination dest) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks && lfoIndex >= 0 && lfoIndex < 2)
    {
        trackLfoDestination[static_cast<size_t> (trackIndex)][static_cast<size_t> (lfoIndex)]
            .store (dest, std::memory_order_release);
        bumpStateRevision();
    }
}

void NeostepX1AudioProcessor::cycleTrackLfoDestination (int trackIndex, int lfoIndex, int delta) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks && lfoIndex >= 0 && lfoIndex < 2)
    {
        const auto st = static_cast<size_t> (trackIndex);
        const auto idx = static_cast<size_t> (lfoIndex);
        constexpr int count = 6;
        const int cur = static_cast<int> (trackLfoDestination[st][idx].load (std::memory_order_acquire));
        const int next = ((cur + delta) % count + count) % count;
        trackLfoDestination[st][idx].store (static_cast<LfoDestination> (next), std::memory_order_release);
        bumpStateRevision();
    }
}

NeostepX1AudioProcessor::LfoDestination NeostepX1AudioProcessor::getTrackLfoDestination (int trackIndex, int lfoIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks || lfoIndex < 0 || lfoIndex >= 2)
        return LfoDestination::Off;

    return trackLfoDestination[static_cast<size_t> (trackIndex)][static_cast<size_t> (lfoIndex)].load (std::memory_order_acquire);
}

float NeostepX1AudioProcessor::getTrackLfoPhase (int trackIndex, int lfoIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks || lfoIndex < 0 || lfoIndex >= 2)
        return 0.0f;

    return trackLfoPhaseVisual[static_cast<size_t> (trackIndex)][static_cast<size_t> (lfoIndex)].load (std::memory_order_relaxed);
}

float NeostepX1AudioProcessor::getTrackLfoCurrentValue (int trackIndex, int lfoIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= numTracks || lfoIndex < 0 || lfoIndex >= 2)
        return 0.0f;

    return trackLfoValueVisual[static_cast<size_t> (trackIndex)][static_cast<size_t> (lfoIndex)].load (std::memory_order_relaxed);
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
        liveClearedStepInCycle[t][ss].store (false, std::memory_order_relaxed);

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
    {
        trackMidiChannel[t].store (0, std::memory_order_release);
        trackMute[t].store (false, std::memory_order_release);
        trackSolo[t].store (false, std::memory_order_release);
        trackGrooveMode[t].store (GrooveMode::Off, std::memory_order_release);
        trackGrooveAmount[t].store (0.0f, std::memory_order_release);
        trackMacroPitchSemitones[t].store (0, std::memory_order_release);
        trackMacroVelocityDelta[t].store (0, std::memory_order_release);
        trackMacroGateScale[t].store (1.0f, std::memory_order_release);
        trackProbTrig[t].store (1.0f, std::memory_order_release);
        trackProbVel[t].store (0.0f, std::memory_order_release);
        trackProbGate[t].store (0.0f, std::memory_order_release);
        trackProbOct[t].store (0.0f, std::memory_order_release);

        for (int i = 0; i < 2; ++i)
        {
            const auto idx = static_cast<size_t> (i);
            trackLfoWaveform[t][idx].store (LfoWaveform::Sine, std::memory_order_release);
            trackLfoRate[t][idx].store (1.0f, std::memory_order_release);
            trackLfoDepth[t][idx].store (0.0f, std::memory_order_release);
            trackLfoDestination[t][idx].store (LfoDestination::Off, std::memory_order_release);
        }
    }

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
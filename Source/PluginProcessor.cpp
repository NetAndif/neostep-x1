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

    for (auto& p : playheadStep)
        p.store (-1, std::memory_order_relaxed);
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

void NeostepX1AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                              juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    midiMessages.clear();

    bool isPlaying = false;
    if (auto* playHead = getPlayHead())
    {
        if (const auto pos = playHead->getPosition())
        {
            isPlaying = pos->getIsPlaying();
            if (pos->getBpm().hasValue() && *pos->getBpm() > 20.0)
                bpm = *pos->getBpm();
        }
    }

    if (! isPlaying)
    {
        for (auto& p : playheadStep)
            p.store (-1, std::memory_order_relaxed);
        stepProgressSamples = 0.0;
        return;
    }

    const double samplesPerBeat = (currentSampleRate * 60.0) / bpm;
    const double samplesPerStep = samplesPerBeat * 0.25;

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        if (stepProgressSamples <= 0.0)
        {
            for (int t = 0; t < numTracks; ++t)
            {
                const auto st = static_cast<size_t> (t);
                int nextStep = playheadStep[st].load (std::memory_order_relaxed) + 1;
                if (nextStep < 0 || nextStep >= 16)
                    nextStep = 0;

                playheadStep[st].store (nextStep, std::memory_order_relaxed);

                if (stepActive[st][static_cast<size_t> (nextStep)].load (std::memory_order_relaxed))
                {
                    const int noteNumber = 36 + t;
                    const int midiChannel = t + 1;
                    midiMessages.addEvent (juce::MidiMessage::noteOn (midiChannel, noteNumber, (juce::uint8) 100), sample);
                    midiMessages.addEvent (juce::MidiMessage::noteOff (midiChannel, noteNumber),
                                          juce::jmin (buffer.getNumSamples() - 1, sample + 128));
                }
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

    for (int t = 0; t < numTracks; ++t)
    {
        juce::String mask;
        for (int s = 0; s < numSteps; ++s)
            mask << (isStepActive (t, s) ? "1" : "0");

        state.setProperty ("track_" + juce::String (t) + "_steps", mask, nullptr);
    }

    state.setProperty ("selectedTrack", getSelectedTrack(), nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void NeostepX1AudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        const auto state = juce::ValueTree::fromXml (*xml);
        if (state.isValid())
        {
            setSelectedTrack (static_cast<int> (state.getProperty ("selectedTrack", 0)));

            for (int t = 0; t < numTracks; ++t)
            {
                const auto mask = state.getProperty ("track_" + juce::String (t) + "_steps", "").toString();
                for (int s = 0; s < numSteps && s < mask.length(); ++s)
                    setStepActive (t, s, mask[s] == juce::juce_wchar ('1'));
            }
        }
    }
}

void NeostepX1AudioProcessor::setStepActive (int trackIndex, int stepIndex, bool active) noexcept
{
    if (trackIndex >= 0 && trackIndex < numTracks && stepIndex >= 0 && stepIndex < numSteps)
        stepActive[static_cast<size_t> (trackIndex)][static_cast<size_t> (stepIndex)]
            .store (active, std::memory_order_relaxed);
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

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NeostepX1AudioProcessor();
}
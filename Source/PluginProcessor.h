#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>

class NeostepX1AudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numTracks = 4;
    static constexpr int numSteps  = 32;

    NeostepX1AudioProcessor();
    ~NeostepX1AudioProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    //==============================================================================
    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    //==============================================================================
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    //==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    // Sequencer-Zustand für UI & Audio-/MIDI-Thread
    void setStepActive (int trackIndex, int stepIndex, bool active) noexcept;
    bool isStepActive (int trackIndex, int stepIndex) const noexcept;

    void setSelectedTrack (int trackIndex) noexcept;
    int getSelectedTrack() const noexcept;

    int getPlayheadStep (int trackIndex) const noexcept;

private:
    //==============================================================================
    std::array<std::array<std::atomic<bool>, numSteps>, numTracks> stepActive;
    std::array<std::atomic<int>, numTracks> playheadStep;
    std::atomic<int> selectedTrack { 0 };

    double currentSampleRate = 44100.0;
    double bpm = 120.0;
    double stepProgressSamples = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NeostepX1AudioProcessor)
};
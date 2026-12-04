#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <cstdint>

class NeostepX1AudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numTracks = 4;
    static constexpr int numSteps  = 32;

    enum class TransportState
    {
        Stopped,
        Playing,
        Paused
    };

    NeostepX1AudioProcessor();
    ~NeostepX1AudioProcessor() override;

    uint64_t getStateRevision() const noexcept;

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

    void setTrackLength (int trackIndex, int length) noexcept;
    int getTrackLength (int trackIndex) const noexcept;

    void setSelectedTrack (int trackIndex) noexcept;
    int getSelectedTrack() const noexcept;

    int getPlayheadStep (int trackIndex) const noexcept;

    // Transport, Sync & Tempo
    void pressPlay() noexcept;
    void pressStop() noexcept;
    void toggleLoop() noexcept;
    void pressRec() noexcept;
    void toggleHostSync() noexcept;
    void tapTempo() noexcept;
    void setInternalBpm (double newBpm) noexcept;
    double getInternalBpm() const noexcept;

    TransportState getTransportState() const noexcept;
    bool isLoopEnabled() const noexcept;
    bool isRecArmed() const noexcept;
    bool isRecording() const noexcept;
    bool isHostSyncEnabled() const noexcept;
    double getDisplayBpm() const noexcept;

private:
    void bumpStateRevision() noexcept;
    void resetSequenceToStart (int initialPlayheadValue) noexcept;

    //==============================================================================
    std::array<std::array<std::atomic<bool>, numSteps>, numTracks> stepActive;
    std::array<std::array<std::atomic<bool>, numSteps>, numTracks> stepFiredInCycle;
    std::array<std::atomic<int>, numTracks> trackLength;
    std::array<std::atomic<int>, numTracks> playheadStep;
    std::atomic<int> selectedTrack { 0 };
    std::atomic<uint64_t> stateRevision { 1 };

    std::atomic<TransportState> transportState { TransportState::Stopped };
    std::atomic<bool> loopEnabled { true };
    std::atomic<bool> recArmed { false };
    std::atomic<bool> recordingActive { false };
    std::atomic<bool> hostSyncEnabled { true };
    std::atomic<double> internalBpm { 120.0 };
    std::atomic<double> displayBpm { 120.0 };

    double currentSampleRate = 44100.0;
    double stepProgressSamples = 0.0;
    bool hasStartedOnce = false;
    int64_t lastTapTimeMs = 0;

    bool lastHostPlaying = false;
    double lastHostPpq = 0.0;
    double lastHostTimeSec = 0.0;
    int64_t lastHostTimeSamples = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NeostepX1AudioProcessor)
};
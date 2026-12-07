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

    enum class RecordMode
    {
        Step,
        Live,
        Dub
    };

    enum class GrooveMode
    {
        Off,
        Swing,
        Shuffle,
        Human,
        Drunk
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

    void setTrackPitchMode (int trackIndex, bool pitchMode) noexcept;
    void toggleTrackPitchMode (int trackIndex) noexcept;
    bool isTrackPitchMode (int trackIndex) const noexcept;

    // 0 = DEF (nutzt Default-Ausgangskanal je nach PITCH/DRUM), 1..16 = fester Ausgangskanal
    void setTrackMidiChannel (int trackIndex, int channel) noexcept;
    int getTrackMidiChannel (int trackIndex) const noexcept;

    void setTrackMute (int trackIndex, bool muted) noexcept;
    void toggleTrackMute (int trackIndex) noexcept;
    bool isTrackMute (int trackIndex) const noexcept;

    void setTrackSolo (int trackIndex, bool soloed) noexcept;
    void toggleTrackSolo (int trackIndex) noexcept;
    bool isTrackSolo (int trackIndex) const noexcept;
    bool hasAnySoloTrack() const noexcept;
    bool isTrackAudible (int trackIndex) const noexcept;

    void setTrackGrooveMode (int trackIndex, GrooveMode mode) noexcept;
    void cycleTrackGrooveMode (int trackIndex, int delta = 1) noexcept;
    GrooveMode getTrackGrooveMode (int trackIndex) const noexcept;

    void setTrackGrooveAmount (int trackIndex, float amount) noexcept;
    float getTrackGrooveAmount (int trackIndex) const noexcept;

    // 0 = ALL (alle Kanäle beim Recording annehmen), 1..16 = gezielt filtern
    void setRecordingInputChannel (int channel) noexcept;
    int getRecordingInputChannel() const noexcept;

    void setDefaultPitchOutputChannel (int channel) noexcept;
    int getDefaultPitchOutputChannel() const noexcept;

    void setDefaultDrumOutputChannel (int channel) noexcept;
    int getDefaultDrumOutputChannel() const noexcept;

    static int getDefaultNoteForTrack (int trackIndex, bool pitchMode) noexcept;

    void setStepPitch (int trackIndex, int stepIndex, int midiNote) noexcept;
    int getStepPitch (int trackIndex, int stepIndex) const noexcept;

    void setStepVelocity (int trackIndex, int stepIndex, int velocity) noexcept;
    int getStepVelocity (int trackIndex, int stepIndex) const noexcept;

    void setStepGate (int trackIndex, int stepIndex, float gate) noexcept;
    float getStepGate (int trackIndex, int stepIndex) const noexcept;

    void setStepProb (int trackIndex, int stepIndex, float prob) noexcept;
    float getStepProb (int trackIndex, int stepIndex) const noexcept;

    void setStepCc1 (int trackIndex, int stepIndex, int value) noexcept;
    int getStepCc1 (int trackIndex, int stepIndex) const noexcept;

    void setStepCc2 (int trackIndex, int stepIndex, int value) noexcept;
    int getStepCc2 (int trackIndex, int stepIndex) const noexcept;

    void clearSelectedTrack (bool resetParametersToDefaults) noexcept;
    void clearTrack (int trackIndex, bool resetParametersToDefaults) noexcept;

    int getPlayheadStep (int trackIndex) const noexcept;

    // Transport, Sync, Tempo & Recording-Modi
    void pressPlay() noexcept;
    void pressStop() noexcept;
    void toggleLoop() noexcept;
    void pressRec() noexcept;
    void toggleHostSync() noexcept;
    void tapTempo() noexcept;
    void setInternalBpm (double newBpm) noexcept;
    double getInternalBpm() const noexcept;

    void setRecordMode (RecordMode mode) noexcept;
    void cycleRecordMode() noexcept;
    RecordMode getRecordMode() const noexcept;

    TransportState getTransportState() const noexcept;
    bool isLoopEnabled() const noexcept;
    bool isRecArmed() const noexcept;
    bool isRecording() const noexcept;
    bool isHostSyncEnabled() const noexcept;
    double getDisplayBpm() const noexcept;

private:
    struct PendingNoteOff
    {
        bool active = false;
        int channel = 1;
        int noteNumber = 60;
        int remainingSamples = 0;
    };

    struct PendingGrooveNote
    {
        bool active = false;
        int channel = 1;
        int noteNumber = 60;
        int velocity = 100;
        int gateSamples = 1;
        int delaySamples = 0;
    };

    void bumpStateRevision() noexcept;
    void resetSequenceToStart (int initialPlayheadValue) noexcept;
    void flushPendingNoteOffs (juce::MidiBuffer& midiMessages, int sampleOffset) noexcept;
    void clearPendingGrooveNotes() noexcept;
    int resolveTrackOutputChannel (int trackIndex, bool isPitchMode) const noexcept;
    void applyModeNoteDefaultsOnSwitch (int trackIndex, bool newPitchMode) noexcept;
    bool shouldTrackPlay (int trackIndex) const noexcept;
    int computeGrooveDelaySamples (int trackIndex, int stepIndex, double samplesPerStep) noexcept;
    void triggerNoteNow (juce::MidiBuffer& midiMessages,
                         int sampleOffset,
                         int midiChannel,
                         int noteNumber,
                         int velocity,
                         int gateSamples) noexcept;

    //==============================================================================
    std::array<std::array<std::atomic<bool>, numSteps>, numTracks> stepActive;
    std::array<std::array<std::atomic<bool>, numSteps>, numTracks> stepFiredInCycle;
    std::array<std::array<std::atomic<int>, numSteps>, numTracks> stepPitch;
    std::array<std::array<std::atomic<int>, numSteps>, numTracks> stepVelocity;
    std::array<std::array<std::atomic<float>, numSteps>, numTracks> stepGate;
    std::array<std::array<std::atomic<float>, numSteps>, numTracks> stepProb;
    std::array<std::array<std::atomic<int>, numSteps>, numTracks> stepCc1;
    std::array<std::array<std::atomic<int>, numSteps>, numTracks> stepCc2;

    std::array<std::array<std::atomic<bool>, numSteps>, numTracks> liveClearedStepInCycle;

    std::array<std::atomic<int>, numTracks> trackLength;
    std::array<std::atomic<bool>, numTracks> trackPitchMode;
    std::array<std::atomic<int>, numTracks> trackMidiChannel;
    std::array<std::atomic<bool>, numTracks> trackMute;
    std::array<std::atomic<bool>, numTracks> trackSolo;
    std::array<std::atomic<GrooveMode>, numTracks> trackGrooveMode;
    std::array<std::atomic<float>, numTracks> trackGrooveAmount;
    std::array<std::atomic<bool>, numTracks> liveClearedTrackInCycle;
    std::array<std::atomic<int>, numTracks> playheadStep;

    std::array<PendingNoteOff, 32> pendingNoteOffs {};
    std::array<PendingGrooveNote, 32> pendingGrooveNotes {};
    std::atomic<bool> needsAllNotesOff { false };
    juce::Random stepRandom;

    std::atomic<int> recordingInputChannel { 0 }; // 0 = ALL
    std::atomic<int> defaultPitchOutputChannel { 1 };
    std::atomic<int> defaultDrumOutputChannel { 10 };

    std::atomic<int> selectedTrack { 0 };
    std::atomic<uint64_t> stateRevision { 1 };

    std::atomic<TransportState> transportState { TransportState::Stopped };
    std::atomic<RecordMode> recordMode { RecordMode::Live };
    std::atomic<int> stepRecordCursor { 0 };
    std::atomic<bool> loopEnabled { true };
    std::atomic<bool> recArmed { false };
    std::atomic<bool> recordingActive { false };
    std::atomic<bool> hostSyncEnabled { true };
    std::atomic<double> internalBpm { 120.0 };
    std::atomic<double> displayBpm { 120.0 };

    double currentSampleRate = 44100.0;
    double stepProgressSamples = 0.0;
    int64_t masterStepCounter = -1;
    bool hasStartedOnce = false;
    int64_t lastTapTimeMs = 0;

    bool lastHostPlaying = false;
    double lastHostPpq = 0.0;
    double lastHostTimeSec = 0.0;
    int64_t lastHostTimeSamples = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NeostepX1AudioProcessor)
};
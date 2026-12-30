#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <cstdint>
#include "PresetManager.h"

class NeostepX1AudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numTracks = 4;
    static constexpr int numSteps  = 32;
    static constexpr int numLearnableParams = 25;
    static float getSharedUiScale();
    static void setSharedUiScale (float newScale);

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

    enum class LfoWaveform
    {
        Sine,
        Triangle,
        Saw,
        Square,
        Random
    };

    enum class LfoDestination
    {
        Off,
        Pitch,
        Velocity,
        Gate,
        Cc1,
        Cc2
    };

    enum class MidiThruMode
    {
        Off,
        Rec,
        On
    };

    enum class EncoderTarget
    {
        Off,
        MacroPitch,
        MacroVelocity,
        MacroGate,
        ProbTrig,
        ProbVel,
        ProbGate,
        ProbOct,
        GrooveAmount,
        Lfo1Rate,
        Lfo1Depth,
        Lfo2Rate,
        Lfo2Depth
    };

    enum class EncoderCcMode
    {
        Absolute,
        RelativeTwosComp,
        RelativeBinOffset
    };

    enum class MidiLearnableParam
    {
        None,
        Enc1,
        Enc2,
        Enc3,
        Enc4,
        MacroPitch,
        MacroVelocity,
        MacroGate,
        ProbTrig,
        ProbVel,
        ProbGate,
        ProbOct,
        GrooveAmount,
        Lfo1Depth,
        Lfo2Depth,
        Metronome,
        TransportPlayPause,
        TransportStop,
        TransportLoop,
        TransportRec,
        TransportTap,
        TempoInc,
        TempoDec,
        PresetNext,
        PresetPrev
    };

    NeostepX1AudioProcessor();
    ~NeostepX1AudioProcessor() override;

    uint64_t getStateRevision() const noexcept;
    void bumpStateRevision() noexcept;

    PresetManager& getPresetManager() noexcept { return presetManager; }
    const PresetManager& getPresetManager() const noexcept { return presetManager; }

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
    void changeProgramName (int, const juce::String&) override;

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

    // Macro-Offsets / Skalierungen pro Track (nicht-destruktiv beim Abspielen)
    void setTrackMacroPitchSemitones (int trackIndex, int semitones) noexcept;
    int getTrackMacroPitchSemitones (int trackIndex) const noexcept;

    void setTrackMacroVelocityDelta (int trackIndex, int delta) noexcept;
    int getTrackMacroVelocityDelta (int trackIndex) const noexcept;

    void setTrackMacroGateScale (int trackIndex, float scale) noexcept;
    float getTrackMacroGateScale (int trackIndex) const noexcept;

    // Track-bezogene Probability-Regler (0.0f .. 1.0f)
    void setTrackProbTrig (int trackIndex, float prob) noexcept;
    float getTrackProbTrig (int trackIndex) const noexcept;

    void setTrackProbVel (int trackIndex, float prob) noexcept;
    float getTrackProbVel (int trackIndex) const noexcept;

    void setTrackProbGate (int trackIndex, float prob) noexcept;
    float getTrackProbGate (int trackIndex) const noexcept;

    void setTrackProbOct (int trackIndex, float prob) noexcept;
    float getTrackProbOct (int trackIndex) const noexcept;

    // LFO 1 & 2 pro Track (trackIndex 0..3, lfoIndex 0..1)
    void setTrackLfoWaveform (int trackIndex, int lfoIndex, LfoWaveform waveform) noexcept;
    void cycleTrackLfoWaveform (int trackIndex, int lfoIndex, int delta = 1) noexcept;
    LfoWaveform getTrackLfoWaveform (int trackIndex, int lfoIndex) const noexcept;

    void setTrackLfoRate (int trackIndex, int lfoIndex, float cyclesPerBar) noexcept;
    float getTrackLfoRate (int trackIndex, int lfoIndex) const noexcept;

    void setTrackLfoDepth (int trackIndex, int lfoIndex, float depth) noexcept;
    float getTrackLfoDepth (int trackIndex, int lfoIndex) const noexcept;

    void setTrackLfoDestination (int trackIndex, int lfoIndex, LfoDestination dest) noexcept;
    void cycleTrackLfoDestination (int trackIndex, int lfoIndex, int delta = 1) noexcept;
    LfoDestination getTrackLfoDestination (int trackIndex, int lfoIndex) const noexcept;

    float getTrackLfoPhase (int trackIndex, int lfoIndex) const noexcept;
    float getTrackLfoCurrentValue (int trackIndex, int lfoIndex) const noexcept;

    // 0 = ALL (alle Kanäle beim Recording annehmen), 1..16 = gezielt filtern
    void setRecordingInputChannel (int channel) noexcept;
    int getRecordingInputChannel() const noexcept;

    void setDefaultPitchOutputChannel (int channel) noexcept;
    int getDefaultPitchOutputChannel() const noexcept;

    void setDefaultDrumOutputChannel (int channel) noexcept;
    int getDefaultDrumOutputChannel() const noexcept;

    // Metronom, MIDI Thru & Settings-Zustand
    void setMetronomeEnabled (bool enabled) noexcept;
    void toggleMetronomeEnabled() noexcept;
    bool isMetronomeEnabled() const noexcept;

    void setMetronomeMidiClick (bool enabled) noexcept;
    bool isMetronomeMidiClick() const noexcept;

    // Metronom-Konfiguration (MIDI, Velocity, Subdivision, Count-In, Beat-Pulse)
    void setMetronomeChannel (int channel) noexcept;
    int getMetronomeChannel() const noexcept;

    void setMetronomeNotes (int downbeatNote, int beatNote) noexcept;
    int getMetronomeDownbeatNote() const noexcept;
    int getMetronomeBeatNote() const noexcept;

    void setMetronomeVelocities (int downbeatVel, int beatVel) noexcept;
    int getMetronomeDownbeatVelocity() const noexcept;
    int getMetronomeBeatVelocity() const noexcept;

    void setMetronomeEighthsEnabled (bool eighths) noexcept;
    bool isMetronomeEighthsEnabled() const noexcept;

    void setMetronomeCountInBars (int bars) noexcept; // 0, 1, 2
    int getMetronomeCountInBars() const noexcept;
    int getRemainingCountInBars() const noexcept;

    // 0.0f .. 1.0f für visuellen Beat-Indikator in der UI
    float getMetronomeBeatPulse() const noexcept;    

    void setMidiThruMode (MidiThruMode mode) noexcept;
    void cycleMidiThruMode (int delta = 1) noexcept;
    MidiThruMode getMidiThruMode() const noexcept;

    void setSettingsOverlayOpen (bool open) noexcept;
    void toggleSettingsOverlayOpen() noexcept;
    bool isSettingsOverlayOpen() const noexcept;

    // 4 Encoder
    void setEncoderTarget (int encIndex, EncoderTarget target) noexcept;
    void cycleEncoderTarget (int encIndex, int delta = 1) noexcept;
    EncoderTarget getEncoderTarget (int encIndex) const noexcept;

    void setEncoderCcMode (int encIndex, EncoderCcMode mode) noexcept;
    void cycleEncoderCcMode (int encIndex, int delta = 1) noexcept;
    EncoderCcMode getEncoderCcMode (int encIndex) const noexcept;
    static const char* getEncoderCcModeShortName (EncoderCcMode mode) noexcept;

    void setEncoderNormalizedValue (int encIndex, float norm01) noexcept;
    float getEncoderNormalizedValue (int encIndex) const noexcept;
    void resetEncoderToDefault (int encIndex) noexcept;

    static const char* getEncoderTargetShortName (EncoderTarget target) noexcept;
    juce::String getEncoderFormattedValue (int encIndex) const;

    // MIDI-Learn (CC 0..127, -1 = unmapped)
    void startMidiLearn (MidiLearnableParam param) noexcept;
    void cancelMidiLearn() noexcept;
    MidiLearnableParam getActiveMidiLearnParam() const noexcept;

    void setMidiCcMapping (MidiLearnableParam param, int ccNumber);
    int getMidiCcMapping (MidiLearnableParam param) const noexcept;
    void clearAllMidiMappings();

    // Interne Varianten ohne Disk-Save (für PresetManager::loadGlobalMidiMappings)
    void setMidiCcMappingInternal (MidiLearnableParam param, int ccNumber) noexcept;
    void clearAllMidiMappingsInternal() noexcept;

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
    void adjustTempo (int bpmDelta) noexcept;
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

    void resetSequenceToStart (int initialPlayheadValue) noexcept;
    void flushPendingNoteOffs (juce::MidiBuffer& midiMessages, int sampleOffset) noexcept;
    void clearPendingGrooveNotes() noexcept;
    int resolveTrackOutputChannel (int trackIndex, bool isPitchMode) const noexcept;
    void applyModeNoteDefaultsOnSwitch (int trackIndex, bool newPitchMode) noexcept;
    bool shouldTrackPlay (int trackIndex) const noexcept;
    int computeGrooveDelaySamples (int trackIndex, int stepIndex, double samplesPerStep) noexcept;
    float evaluateLfoWaveform (int trackIndex, int lfoIndex, LfoWaveform wf, double phase) noexcept;
    void triggerNoteNow (juce::MidiBuffer& midiMessages,
                         int sampleOffset,
                         int midiChannel,
                         int noteNumber,
                         int velocity,
                         int gateSamples) noexcept;

    void advanceAndRenderMetronome (juce::AudioBuffer<float>& buffer,
                                   juce::MidiBuffer& midiMessages,
                                   int sampleIndex,
                                   double samplesPerBeat,
                                   bool shouldAdvance,
                                   bool hasPpq,
                                   double currentPpq) noexcept;

    void applyMidiCcToParam (MidiLearnableParam param, int ccValue) noexcept;
    void applyEncoderCc (int encIndex, int ccValue, bool autoDetectRelativeOnLearn) noexcept;
    float getParamNormalizedForTrack (int trackIndex, MidiLearnableParam param) const noexcept;
    void setParamNormalizedForTrack (int trackIndex, MidiLearnableParam param, float norm01) noexcept;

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
    std::array<std::atomic<int>, numTracks> trackMacroPitchSemitones;
    std::array<std::atomic<int>, numTracks> trackMacroVelocityDelta;
    std::array<std::atomic<float>, numTracks> trackMacroGateScale;
    std::array<std::atomic<bool>, numTracks> liveClearedTrackInCycle;
    std::array<std::atomic<int>, numTracks> playheadStep;

    std::array<std::atomic<float>, numTracks> trackProbTrig;
    std::array<std::atomic<float>, numTracks> trackProbVel;
    std::array<std::atomic<float>, numTracks> trackProbGate;
    std::array<std::atomic<float>, numTracks> trackProbOct;

    std::array<std::array<std::atomic<LfoWaveform>, 2>, numTracks> trackLfoWaveform;
    std::array<std::array<std::atomic<float>, 2>, numTracks> trackLfoRate;
    std::array<std::array<std::atomic<float>, 2>, numTracks> trackLfoDepth;
    std::array<std::array<std::atomic<LfoDestination>, 2>, numTracks> trackLfoDestination;
    std::array<std::array<std::atomic<float>, 2>, numTracks> trackLfoPhaseVisual;
    std::array<std::array<std::atomic<float>, 2>, numTracks> trackLfoValueVisual;

    std::array<std::array<double, 2>, numTracks> trackLfoPhase {};
    std::array<std::array<float, 2>, numTracks> trackLfoHoldValue {};
    std::array<std::array<int, 2>, numTracks> trackLfoLastHoldBucket {};

    std::array<std::atomic<EncoderTarget>, 4> encoderTargets;
    std::array<std::atomic<EncoderCcMode>, 4> encoderCcModes;
    std::array<std::atomic<int>, numLearnableParams> midiCcMappings;
    std::atomic<MidiLearnableParam> activeMidiLearnParam { MidiLearnableParam::None };

    PresetManager presetManager { *this };

    std::array<PendingNoteOff, 32> pendingNoteOffs {};
    std::array<PendingGrooveNote, 32> pendingGrooveNotes {};
    std::atomic<bool> needsAllNotesOff { false };
    juce::Random stepRandom;

    std::atomic<int> recordingInputChannel { 0 }; // 0 = ALL
    std::atomic<int> defaultPitchOutputChannel { 1 };
    std::atomic<int> defaultDrumOutputChannel { 10 };

    std::atomic<bool> metronomeEnabled { false };
    std::atomic<bool> metronomeMidiClick { false };
    std::atomic<int> metronomeChannel { 10 };
    std::atomic<int> metronomeDownbeatNote { 77 };
    std::atomic<int> metronomeBeatNote { 76 };
    std::atomic<int> metronomeDownbeatVelocity { 115 };
    std::atomic<int> metronomeBeatVelocity { 85 };
    std::atomic<bool> metronomeEighths { false };
    std::atomic<int> metronomeCountInBars { 0 };
    std::atomic<int> remainingCountInBeats { 0 };
    std::atomic<float> metronomeBeatPulse { 0.0f };
    std::atomic<MidiThruMode> midiThruMode { MidiThruMode::Rec };
    std::atomic<bool> settingsOverlayOpen { false };

    double metronomeBeatAccumulator = 0.0;
    int metronomeClickRemainingSamples = 0;
    int metronomeClickTotalSamples = 1;
    double metronomeClickFreq = 880.0;
    double metronomeClickPhase = 0.0;
    int metronomeActiveMidiNote = -1;
    int metronomeMidiOffRemaining = 0;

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
    int64_t lastTempoStepTimeMs = 0;
    MidiLearnableParam lastTempoStepParam = MidiLearnableParam::None;

    bool lastHostPlaying = false;
    double lastHostPpq = 0.0;
    double lastHostTimeSec = 0.0;
    int64_t lastHostTimeSamples = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NeostepX1AudioProcessor)
};
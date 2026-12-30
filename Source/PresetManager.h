#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <functional>

struct PresetItem
{
    juce::String name;
    juce::File file;
    bool isFactory = false;
};

class PresetManager : private juce::AsyncUpdater
{
public:
    explicit PresetManager (juce::AudioProcessor& processorToUse);
    ~PresetManager() override;

    void initialiseFoldersAndScan();
    void rescanPresets();

    void saveGlobalMidiMappings();
    void loadGlobalMidiMappings();

    int getNumPresets() const noexcept { return presets.size(); }
    int getCurrentPresetIndex() const noexcept { return currentIndex; }
    juce::String getCurrentPresetName() const;
    bool isCurrentPresetFactory() const noexcept;

    void loadPresetAt (int index);
    void stepPreset (int delta);
    void requestStepPresetFromAudioThread (int delta) noexcept;

    bool saveUserPreset (const juce::String& presetName, bool overwriteExisting = false);
    bool renameCurrentPreset (const juce::String& newName);
    bool deleteCurrentUserPreset();

    juce::File getFactoryFolder() const { return factoryDir; }
    juce::File getUserFolder() const { return userDir; }

    juce::File getGlobalMidiMappingsFile() const noexcept { return globalMidiFile; }

    std::function<void()> onPresetsChanged;

private:
    void handleAsyncUpdate() override;
   #if ! (defined (NEOSTEP_HAS_BINARY_DATA) && NEOSTEP_HAS_BINARY_DATA)
    juce::File findBundledFactoryPresetsDir() const;
   #endif
    void syncBundledFactoryPresets();
    juce::String sanitiseFileName (const juce::String& raw) const;

    juce::AudioProcessor& processor;
    juce::File rootDir;
    juce::File factoryDir;
    juce::File userDir;
    juce::File globalMidiFile;

    juce::Array<PresetItem> presets;
    int currentIndex = -1;
    std::atomic<int> queuedStepDelta { 0 };
};
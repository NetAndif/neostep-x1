#include "PresetManager.h"
#include "PluginProcessor.h"
#include <cstring>

#if defined (NEOSTEP_HAS_BINARY_DATA) && NEOSTEP_HAS_BINARY_DATA
 #include "BinaryData.h"
#endif

PresetManager::PresetManager (juce::AudioProcessor& processorToUse)
    : processor (processorToUse)
{
   #if JUCE_MAC
    rootDir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                  .getChildFile ("Application Support")
                  .getChildFile (JucePlugin_Name);
   #else
    rootDir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                  .getChildFile (JucePlugin_Name);
   #endif

    factoryDir     = rootDir.getChildFile ("Factory");
    userDir        = rootDir.getChildFile ("User");
    globalMidiFile = rootDir.getChildFile ("GlobalMidiMappings.xml");
}

PresetManager::~PresetManager()
{
    cancelPendingUpdate();
}

void PresetManager::initialiseFoldersAndScan()
{
    factoryDir.createDirectory();
    userDir.createDirectory();
    syncBundledFactoryPresets();
    loadGlobalMidiMappings();
    rescanPresets();
}

#if ! (defined (NEOSTEP_HAS_BINARY_DATA) && NEOSTEP_HAS_BINARY_DATA)
juce::File PresetManager::findBundledFactoryPresetsDir() const
{
   #if JUCE_MAC
    const auto bundleFile = juce::File::getSpecialLocation (juce::File::currentApplicationFile);
    const auto resourcesDir = bundleFile.getChildFile ("Contents").getChildFile ("Resources");
    const auto macCandidate = resourcesDir.getChildFile ("Assets/Presets/Factory");
    if (macCandidate.isDirectory())
        return macCandidate;
   #endif

    auto dir = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
    for (int i = 0; i < 6 && dir.exists(); ++i)
    {
        const auto candidate = dir.getChildFile ("Assets/Presets/Factory");
        if (candidate.isDirectory())
            return candidate;
        dir = dir.getParentDirectory();
    }

    return {};
}
#endif

void PresetManager::syncBundledFactoryPresets()
{
    if (! factoryDir.isDirectory())
        factoryDir.createDirectory();

   #if defined (NEOSTEP_HAS_BINARY_DATA) && NEOSTEP_HAS_BINARY_DATA
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        const char* origNamePtr = BinaryData::originalFilenames[i];
        if (origNamePtr == nullptr)
            continue;

        const juce::String origName (origNamePtr);
        if (! origName.endsWithIgnoreCase (".xml"))
            continue;

        int dataSize = 0;
        const char* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], dataSize);
        if (data == nullptr || dataSize <= 0)
            continue;

        const juce::File fileNameOnly (origName);
        const juce::String cleanFileName = juce::File::createLegalFileName (fileNameOnly.getFileName());
        if (cleanFileName.isEmpty())
            continue;

        const juce::File dest = factoryDir.getChildFile (cleanFileName);
        const auto expectedSize = static_cast<size_t> (dataSize);

        bool needsWrite = ! dest.existsAsFile()
                       || static_cast<size_t> (dest.getSize()) != expectedSize;

        if (! needsWrite)
        {
            juce::MemoryBlock existing;
            if (dest.loadFileAsData (existing))
            {
                needsWrite = (existing.getSize() != expectedSize)
                          || (std::memcmp (existing.getData(), data, expectedSize) != 0);
            }
            else
            {
                needsWrite = true;
            }
        }

        if (needsWrite)
            dest.replaceWithData (data, expectedSize);
    }
   #else
    const auto sourceDir = findBundledFactoryPresetsDir();
    if (! sourceDir.isDirectory())
        return;

    juce::Array<juce::File> sourceFiles;
    sourceDir.findChildFiles (sourceFiles, juce::File::findFiles, false, "*.xml");

    for (const auto& src : sourceFiles)
    {
        const auto dest = factoryDir.getChildFile (src.getFileName());
        if (! dest.existsAsFile() || src.getLastModificationTime() > dest.getLastModificationTime())
            src.copyFileTo (dest);
    }
   #endif
}

void PresetManager::saveGlobalMidiMappings()
{
    auto* proc = dynamic_cast<NeostepX1AudioProcessor*> (&processor);
    if (proc == nullptr)
        return;

    rootDir.createDirectory();

    juce::ValueTree tree ("GlobalMidiMappings");
    juce::StringArray ccTokens;
    ccTokens.ensureStorageAllocated (NeostepX1AudioProcessor::numLearnableParams);

    for (int p = 0; p < NeostepX1AudioProcessor::numLearnableParams; ++p)
    {
        const auto param = static_cast<NeostepX1AudioProcessor::MidiLearnableParam> (p);
        ccTokens.add (juce::String (proc->getMidiCcMapping (param)));
    }

    tree.setProperty ("midiCcMappings", ccTokens.joinIntoString (","), nullptr);

    if (auto xml = tree.createXml())
        xml->writeTo (globalMidiFile);
}

void PresetManager::loadGlobalMidiMappings()
{
    auto* proc = dynamic_cast<NeostepX1AudioProcessor*> (&processor);
    if (proc == nullptr || ! globalMidiFile.existsAsFile())
        return;

    if (auto xml = juce::XmlDocument::parse (globalMidiFile))
    {
        const auto tree = juce::ValueTree::fromXml (*xml);
        if (! tree.isValid() || ! tree.hasType ("GlobalMidiMappings"))
            return;

        proc->clearAllMidiMappingsInternal();

        juce::StringArray ccTokens;
        ccTokens.addTokens (tree.getProperty ("midiCcMappings", "").toString(), ",", "");

        for (int p = 1; p < NeostepX1AudioProcessor::numLearnableParams && p < ccTokens.size(); ++p)
        {
            const int ccVal = ccTokens[p].getIntValue();
            if (ccVal >= 0 && ccVal <= 127)
            {
                proc->setMidiCcMappingInternal (
                    static_cast<NeostepX1AudioProcessor::MidiLearnableParam> (p), ccVal);
            }
        }

        proc->bumpStateRevision();
    }
}

void PresetManager::rescanPresets()
{
    const juce::String prevName = getCurrentPresetName();
    const bool prevFactory = isCurrentPresetFactory();

    presets.clear();

    auto addFromDir = [this] (const juce::File& folder, bool factoryFlag)
    {
        juce::Array<juce::File> files;
        folder.findChildFiles (files, juce::File::findFiles, false, "*.xml");
        files.sort();

        for (const auto& f : files)
        {
            PresetItem item;
            item.name = f.getFileNameWithoutExtension();
            item.file = f;
            item.isFactory = factoryFlag;
            presets.add (item);
        }
    };

    addFromDir (factoryDir, true);
    addFromDir (userDir, false);

    currentIndex = -1;
    if (prevName.isNotEmpty())
    {
        for (int i = 0; i < presets.size(); ++i)
        {
            if (presets[i].name == prevName && presets[i].isFactory == prevFactory)
            {
                currentIndex = i;
                break;
            }
        }
    }

    if (currentIndex < 0 && ! presets.isEmpty())
        currentIndex = 0;

    if (onPresetsChanged)
        onPresetsChanged();
}

juce::String PresetManager::getCurrentPresetName() const
{
    if (juce::isPositiveAndBelow (currentIndex, presets.size()))
        return presets[currentIndex].name;

    return "INIT";
}

bool PresetManager::isCurrentPresetFactory() const noexcept
{
    if (juce::isPositiveAndBelow (currentIndex, presets.size()))
        return presets[currentIndex].isFactory;

    return true;
}

void PresetManager::loadPresetAt (int index)
{
    if (presets.isEmpty())
        return;

    const int count = presets.size();
    const int wrapped = ((index % count) + count) % count;
    const auto& item = presets[wrapped];

    juce::MemoryBlock block;
    if (item.file.loadFileAsData (block) && block.getSize() > 0)
    {
        processor.setStateInformation (block.getData(), static_cast<int> (block.getSize()));
        loadGlobalMidiMappings();
        currentIndex = wrapped;
        if (onPresetsChanged)
            onPresetsChanged();
    }
}

void PresetManager::stepPreset (int delta)
{
    if (presets.isEmpty())
        return;

    const int base = (currentIndex >= 0) ? currentIndex : 0;
    loadPresetAt (base + delta);
}

void PresetManager::requestStepPresetFromAudioThread (int delta) noexcept
{
    queuedStepDelta.fetch_add (delta, std::memory_order_acq_rel);
    triggerAsyncUpdate();
}

void PresetManager::handleAsyncUpdate()
{
    const int delta = queuedStepDelta.exchange (0, std::memory_order_acq_rel);
    if (delta != 0)
        stepPreset (delta);
}

juce::String PresetManager::sanitiseFileName (const juce::String& raw) const
{
    juce::String clean = raw.trim().replaceCharacters ("/\\:*?\"<>|", "---------");
    return clean.isEmpty() ? "Untitled Preset" : clean;
}

bool PresetManager::saveUserPreset (const juce::String& presetName, bool overwriteExisting)
{
    userDir.createDirectory();
    const juce::String safeName = sanitiseFileName (presetName);
    juce::File targetFile = userDir.getChildFile (safeName + ".xml");

    if (! overwriteExisting && targetFile.existsAsFile())
    {
        int suffix = 2;
        while (userDir.getChildFile (safeName + " " + juce::String (suffix) + ".xml").existsAsFile())
            ++suffix;
        targetFile = userDir.getChildFile (safeName + " " + juce::String (suffix) + ".xml");
    }

    juce::MemoryBlock stateBlock;
    processor.getStateInformation (stateBlock);
    if (! targetFile.replaceWithData (stateBlock.getData(), stateBlock.getSize()))
        return false;

    rescanPresets();
    for (int i = 0; i < presets.size(); ++i)
    {
        if (! presets[i].isFactory && presets[i].file == targetFile)
        {
            currentIndex = i;
            break;
        }
    }

    if (onPresetsChanged)
        onPresetsChanged();
    return true;
}

bool PresetManager::renameCurrentPreset (const juce::String& newName)
{
    if (! juce::isPositiveAndBelow (currentIndex, presets.size()))
        return false;

    const auto current = presets[currentIndex];
    const juce::String safeName = sanitiseFileName (newName);

    if (current.isFactory)
        return saveUserPreset (safeName, false);

    const juce::File renamedFile = current.file.getSiblingFile (safeName + ".xml");
    if (renamedFile == current.file)
        return true;

    if (renamedFile.existsAsFile())
        return false;

    if (! current.file.moveFileTo (renamedFile))
        return false;

    rescanPresets();
    for (int i = 0; i < presets.size(); ++i)
    {
        if (! presets[i].isFactory && presets[i].file == renamedFile)
        {
            currentIndex = i;
            break;
        }
    }

    if (onPresetsChanged)
        onPresetsChanged();
    return true;
}

bool PresetManager::deleteCurrentUserPreset()
{
    if (! juce::isPositiveAndBelow (currentIndex, presets.size()))
        return false;

    const auto current = presets[currentIndex];
    if (current.isFactory)
        return false;

    if (! current.file.deleteFile())
        return false;

    rescanPresets();
    return true;
}
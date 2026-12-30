#pragma once

#include <juce_data_structures/juce_data_structures.h>
#include <cmath>

namespace UiScaleStore
{
    inline juce::File getFile (const juce::File& globalMidiMappingsFile)
    {
        return globalMidiMappingsFile.getSiblingFile ("settings.xml");
    }

    inline float& current()
    {
        static float scale = 1.0f;
        return scale;
    }

    inline juce::File& lastMappingsFile()
    {
        static juce::File file;
        return file;
    }

    inline float loadOnce (const juce::File& globalMidiMappingsFile)
    {
        lastMappingsFile() = globalMidiMappingsFile;
        static bool loaded = false;
        if (! loaded)
        {
            juce::PropertiesFile::Options opts;
            opts.applicationName = "NeostepX1";
            opts.filenameSuffix = ".xml";
            opts.folderName = getFile (globalMidiMappingsFile).getParentDirectory().getFullPathName();
            opts.storageFormat = juce::PropertiesFile::storeAsXML;

            juce::PropertiesFile props (opts);
            current() = juce::jlimit (0.20f, 1.75f, static_cast<float> (props.getDoubleValue ("uiScale", 0.50)));
            loaded = true;
        }
        return current();
    }

    inline void save (const juce::File& globalMidiMappingsFile, float newScale)
    {
        lastMappingsFile() = globalMidiMappingsFile;
        current() = juce::jlimit (0.20f, 1.75f, newScale);

        juce::PropertiesFile::Options opts;
        opts.applicationName = "NeostepX1";
        opts.filenameSuffix = ".xml";
        opts.folderName = getFile (globalMidiMappingsFile).getParentDirectory().getFullPathName();
        opts.storageFormat = juce::PropertiesFile::storeAsXML;

        juce::PropertiesFile props (opts);
        props.setValue ("uiScale", static_cast<double> (current()));
        props.saveIfNeeded();
    }

    inline void save (float newScale)
    {
        current() = juce::jlimit (0.5f, 2.0f, newScale);

        if (lastMappingsFile() == juce::File {})
            return;

        save (lastMappingsFile(), current());
    }
}

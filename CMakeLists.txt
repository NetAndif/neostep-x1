cmake_minimum_required(VERSION 3.22)
project(NeostepX1 VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(UNIX AND NOT APPLE)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -I/usr/include/freetype2")
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -I/usr/include/freetype2")
endif()

# Unter Linux PkgConfig nutzen, um FreeType Include-Pfade systemweit aufzulösen
if(UNIX AND NOT APPLE)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(FREETYPE REQUIRED freetype2)
    include_directories(${FREETYPE_INCLUDE_DIRS})
endif()

# JUCE per FetchContent aus GitHub einbinden (stabiles Tag 8.0.4)
include(FetchContent)
FetchContent_Declare(
    juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
)

# Hindert JUCE daran, juceaide für VST3 Manifests zu bauen
set(JUCE_BUILD_HELPER_TOOLS OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(juce)

# Grafik-, Font- und Preset-Assets in Binary-Data kompilieren
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Assets")
    set(NEOSTEP_BINARY_SOURCES "")

    foreach(asset_rel IN ITEMS
        "background_main.png"
        "Rajdhani-SemiBold.ttf"
    )
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Assets/${asset_rel}")
            list(APPEND NEOSTEP_BINARY_SOURCES "Assets/${asset_rel}")
        endif()
    endforeach()

    file(GLOB_RECURSE FACTORY_PRESET_FILES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/Assets/FactoryPresets/*.xml"
    )
    list(APPEND NEOSTEP_BINARY_SOURCES ${FACTORY_PRESET_FILES})

    if(NEOSTEP_BINARY_SOURCES)
        juce_add_binary_data(NeostepAssets
            SOURCES
                ${NEOSTEP_BINARY_SOURCES}
        )
        set_target_properties(NeostepAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)
    endif()
endif()

set(NEOSTEP_ICON_ARGS "")
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Assets/icon.png")
    set(NEOSTEP_ICON_ARGS
        ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/icon.png"
        ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/icon.png"
    )
endif()

# Plugin-Target definieren
juce_add_plugin(NeostepX1
    COMPANY_NAME "NetAndif"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT TRUE
    SUPPORTS_MIDI_SINGLE_TO_MULTI_CHANNEL_ROUTING TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Neom
    PLUGIN_CODE Nsx1
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "NeostepX1"
    PLUGIN_NAME "Neostep X1"
    ${NEOSTEP_ICON_ARGS}
)

# Generiert automatisch die benötigte JuceHeader.h für CMake Targets
juce_generate_juce_header(NeostepX1)

# Sourcedateien
target_sources(NeostepX1
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/UI/NeostepLookAndFeel.h
        Source/UI/NeostepLayout.h
        Source/UI/StepGridOverlay.h
        Source/UI/TransportIcons.h
        Source/UI/TransportOverlay.h
        Source/UI/ParameterLanesOverlay.h
        Source/UI/MacroKnobsOverlay.h
        Source/UI/ProbabilityKnobsOverlay.h
        Source/UI/LfosOverlay.h
        Source/UI/EncodersOverlay.h
        Source/UI/HeaderOverlay.h
        Source/UI/SettingsOverlay.h
        Source/UI/AboutOverlay.h
        Source/UI/UiScaleStore.h
        Source/PresetManager.cpp
)

# Linken gegen BinaryData (falls vorhanden) und JUCE Module
if(TARGET NeostepAssets)
    target_link_libraries(NeostepX1 PRIVATE NeostepAssets)
    target_compile_definitions(NeostepX1 PRIVATE NEOSTEP_HAS_BINARY_DATA=1)
endif()

target_link_libraries(NeostepX1
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_audio_plugin_client
        juce::juce_dsp
        juce::juce_midi_ci
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

target_compile_definitions(NeostepX1
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)
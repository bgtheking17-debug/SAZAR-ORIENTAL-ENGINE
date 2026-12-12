cmake_minimum_required(VERSION 3.22)

project(SAZAR_VST3 VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Point JUCE_DIR to your local JUCE checkout when building locally or in a JUCE CI runner:
# cmake -B build -DJUCE_DIR=/path/to/JUCE
if(DEFINED JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${JUCE_DIR}" JUCE EXCLUDE_FROM_ALL)

    juce_add_plugin(SazarOrientalEngine
        COMPANY_NAME "B.g The King"
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD TRUE
        PLUGIN_MANUFACTURER_CODE Szar
        PLUGIN_CODE Sz01
        FORMATS VST3 Standalone
        PRODUCT_NAME "SAZAR")

    target_sources(SazarOrientalEngine
        PRIVATE
            Source/PluginProcessor.cpp
            Source/PluginEditor.cpp
            ../Source/FileAnalyzer.cpp
            ../Source/WavReader.cpp
            ../Source/SampleEngine.cpp
            ../Source/InstrumentEngine.cpp
            ../Source/LibraryIndexer.cpp
            ../Source/EffectsEngine.cpp
            ../Source/MicrotuningEngine.cpp)

    target_include_directories(SazarOrientalEngine
        PRIVATE
            Source
            ../Include)

    target_compile_definitions(SazarOrientalEngine
        PUBLIC
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_VST3_CAN_REPLACE_VST2=0)

    target_link_libraries(SazarOrientalEngine
        PRIVATE
            juce::juce_audio_utils
            juce::juce_audio_processors
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
else()
    message(STATUS "JUCE_DIR not set; SazarOrientalEngine VST3 target skipped in standalone mode.")
endif()

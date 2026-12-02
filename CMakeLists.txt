cmake_minimum_required(VERSION 3.24)
project(Bitwig-AS1 VERSION 0.1.0 LANGUAGES C CXX)

include(FetchContent)
FetchContent_Declare(JUCE
    URL https://codeload.github.com/juce-framework/JUCE/tar.gz/refs/tags/9.0.6
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    URL_HASH SHA256=103e6c9d5f17f19bc7b5485a890573609d326513aad4db6b045181f4936ef424)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(Bitwig-AS1
    COMPANY_NAME "m43d4k"
    BUNDLE_ID "com.m43d4k.bitwig-as1"
    PRODUCT_NAME "${PROJECT_NAME}"
    IS_MIDI_EFFECT TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE)

target_sources(Bitwig-AS1 PRIVATE
    source/ProgramChanger.cpp
    source/PluginProcessor.cpp
    source/PluginEditor.cpp)
target_compile_features(Bitwig-AS1 PRIVATE cxx_std_20)
target_compile_definitions(Bitwig-AS1 PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)
target_link_libraries(Bitwig-AS1 PRIVATE juce::juce_audio_processors)

FetchContent_Declare(ClapJuceExtensions
    GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
    GIT_TAG 3837f4a6ed2ab0ba46aba69ae5b7041c7c64ce74)
FetchContent_MakeAvailable(ClapJuceExtensions)
clap_juce_extensions_plugin(TARGET Bitwig-AS1
    CLAP_ID "com.m43d4k.bitwig-as1"
    CLAP_FEATURES note-effect)
set_target_properties(Bitwig-AS1_CLAP PROPERTIES LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/CLAP")

if(APPLE)
    add_custom_command(TARGET Bitwig-AS1_CLAP POST_BUILD
        COMMAND /usr/bin/codesign --force --sign - --timestamp=none
            "$<TARGET_BUNDLE_DIR:Bitwig-AS1_CLAP>"
        VERBATIM)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(ProgramChangerTests
        tests/ProgramChangerTests.cpp
        source/ProgramChanger.cpp)
    target_include_directories(ProgramChangerTests PRIVATE source)
    target_compile_features(ProgramChangerTests PRIVATE cxx_std_20)
    add_test(NAME ProgramChangerTests COMMAND ProgramChangerTests)
endif()

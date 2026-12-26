# =============================================================================
#  Monster Time Warp - Monster Sound BR   (versao macOS: Apple Silicon + Intel)
# =============================================================================
cmake_minimum_required (VERSION 3.22)
set (CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "macOS minimo")
set (CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal")
project (MonsterTimeWarp VERSION 1.0.1 LANGUAGES C CXX)

set (CMAKE_CXX_STANDARD 17)
set (CMAKE_CXX_STANDARD_REQUIRED ON)

if (NOT JUCE_DIR)
    set (JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/JUCE")
endif()
file (TO_CMAKE_PATH "${JUCE_DIR}" JUCE_DIR_OK)
if (NOT EXISTS "${JUCE_DIR_OK}/CMakeLists.txt")
    message (FATAL_ERROR "JUCE nao encontrado em ${JUCE_DIR_OK}. Coloque a pasta JUCE dentro da pasta MonsterTimeWarp.")
endif()
add_subdirectory ("${JUCE_DIR_OK}" JUCE EXCLUDE_FROM_ALL)

set (MTW_FORMATS VST3 Standalone)
if (APPLE)
    list (APPEND MTW_FORMATS AU)
endif()

juce_add_plugin (MonsterTimeWarp
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "O programa avulso usa a entrada de audio para aplicar os efeitos."
    AU_MAIN_TYPE              kAudioUnitType_Effect
    COMPANY_NAME              "Monster Sound BR"
    COMPANY_WEBSITE           "https://www.instagram.com/monstersoundbr"
    BUNDLE_ID                 "com.monstersoundbr.timewarp"
    PLUGIN_MANUFACTURER_CODE  MnSB
    PLUGIN_CODE               MTWp
    FORMATS                   ${MTW_FORMATS}
    PRODUCT_NAME              "Monster Time Warp"
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          FALSE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    VST3_CATEGORIES           Fx Modulation
    COPY_PLUGIN_AFTER_BUILD   FALSE)

juce_add_binary_data (MTWData SOURCES
    Assets/plate_off.jpg Assets/plate_on.jpg Assets/anim.bin Assets/Anton-Regular.ttf)

target_sources (MonsterTimeWarp PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)

target_compile_definitions (MonsterTimeWarp PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_compile_options (MonsterTimeWarp PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

target_link_libraries (MonsterTimeWarp
    PRIVATE MTWData juce::juce_audio_utils
    PUBLIC  juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

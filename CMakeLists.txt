cmake_minimum_required(VERSION 3.22)
project(LOWEND_Bass VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
  JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 7.0.12
  GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(LOWEND
  COMPANY_NAME "AURA Studio"
  BUNDLE_ID "com.aura.lowend"
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE
  PLUGIN_MANUFACTURER_CODE Aura
  PLUGIN_CODE Lw01
  FORMATS VST3 Standalone
  PRODUCT_NAME "LOWEND"
)

target_sources(LOWEND PRIVATE
  Source/PluginProcessor.cpp
  Source/PluginEditor.cpp
)

target_compile_definitions(LOWEND PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  DONT_SET_USING_JUCE_NAMESPACE=1
)

target_compile_options(LOWEND PRIVATE
  $<$<CXX_COMPILER_ID:MSVC>:/utf-8 /W3>
  $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra>
)

target_link_libraries(LOWEND PRIVATE
  juce::juce_audio_utils
  juce::juce_dsp
PUBLIC
  juce::juce_recommended_config_flags
  juce::juce_recommended_warning_flags
)

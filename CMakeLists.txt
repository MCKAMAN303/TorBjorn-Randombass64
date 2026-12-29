cmake_minimum_required(VERSION 3.22)
project(TorbjornRandombass64 VERSION 1.1.0)
if(DEFINED JUCE_SOURCE_DIR)
  add_subdirectory("${JUCE_SOURCE_DIR}" juce)
else()
  find_package(JUCE CONFIG REQUIRED)
endif()
juce_add_plugin(TorbjornRandombass64
  COMPANY_NAME "TOR-BJORN"
  PLUGIN_MANUFACTURER_CODE Bslb
  PLUGIN_CODE T406
  PRODUCT_NAME "Torbjorn Randombass64"
  FORMATS VST3
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(TorbjornRandombass64 PRIVATE Source.cpp)
target_compile_features(TorbjornRandombass64 PRIVATE cxx_std_17)
target_compile_definitions(TorbjornRandombass64 PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(TorbjornRandombass64 PRIVATE juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags)
if(MSVC)
  target_compile_options(TorbjornRandombass64 PRIVATE /utf-8)
endif()


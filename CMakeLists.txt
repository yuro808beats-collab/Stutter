cmake_minimum_required(VERSION 3.22)
project(STUTTER VERSION 0.8.1 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT WIN32)
  message(FATAL_ERROR "This release targets Windows x64 only.")
endif()
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.6 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
juce_add_binary_data(StutterUI SOURCES UI/index.html)
juce_add_plugin(STUTTER
  COMPANY_NAME "29YURO"
  BUNDLE_ID "com.29yuro.stutter"
  PLUGIN_MANUFACTURER_CODE Yuro
  PLUGIN_CODE Stut
  FORMATS VST3
  PRODUCT_NAME "STUTTER"
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS TRUE
  COPY_PLUGIN_AFTER_BUILD FALSE
  NEEDS_WEBVIEW2 TRUE
  VST3_CATEGORIES Fx)
target_sources(STUTTER PRIVATE Source/Plugin.cpp)
target_compile_definitions(STUTTER PRIVATE JUCE_WEB_BROWSER=1 JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(STUTTER PRIVATE StutterUI juce::juce_audio_utils juce::juce_gui_extra PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Small native capture-engine regression test (does not need a DAW).
enable_testing()
add_executable(stutter_capture_test tests/capture_test.cpp)
if(MSVC)
  target_compile_options(stutter_capture_test PRIVATE /UNDEBUG)
else()
  target_compile_options(stutter_capture_test PRIVATE -UNDEBUG)
endif()
add_test(NAME CaptureEngine COMMAND stutter_capture_test)
if(MSVC)
  target_compile_options(STUTTER PRIVATE /utf-8)
endif()

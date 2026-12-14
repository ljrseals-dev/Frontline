cmake_minimum_required(VERSION 3.22)
project(Frontline VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(FL_BUILD_PLUGIN "Build the VST3/AU plugin (downloads JUCE)" ON)

enable_testing()
add_executable(FrontlineTests tests/test_chain.cpp)
add_test(NAME chain COMMAND FrontlineTests)

if(FL_BUILD_PLUGIN)
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.10 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)

  set(FL_FORMATS VST3 Standalone)
  if(APPLE)
    list(APPEND FL_FORMATS AU)
  endif()

  juce_add_plugin(Frontline
    PRODUCT_NAME "Frontline"
    COMPANY_NAME "Seals and Windsor"
    PLUGIN_MANUFACTURER_CODE SeWi
    PLUGIN_CODE Frnt
    BUNDLE_ID com.sealswindsor.frontline
    FORMATS ${FL_FORMATS}
    VST3_CATEGORIES Fx)

  target_sources(Frontline PRIVATE Source/Plugin.cpp)
  target_compile_definitions(Frontline PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
  target_link_libraries(Frontline
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()

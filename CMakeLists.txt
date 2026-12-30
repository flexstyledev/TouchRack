cmake_minimum_required(VERSION 3.22)
project(TouchRack VERSION 0.6.6 LANGUAGES CXX)
if(NOT WIN32)
  message(FATAL_ERROR "TouchRack targets Windows x86 and x64.")
endif()
set(CMAKE_CXX_STANDARD 17)
# Self-contained application binaries on Windows; no app-local MSVC
# redistributable installation is required. Plug-ins may have their own dependencies.
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
set(JUCE_DIR "" CACHE PATH "Local JUCE 7.0.12 checkout (optional)")
option(ENABLE_VST2 "Enable VST2 hosting using the bundled Xaymar clean-room SDK" ON)
set(ASIO_SDK "" CACHE PATH "Steinberg ASIO SDK root")
option(ENABLE_ASIO "Enable ASIO (requires SDK headers for JUCE 7)" ON)
if(JUCE_DIR)
  add_subdirectory("${JUCE_DIR}" JUCE)
  set(TOUCHRACK_JUCE_ROOT "${JUCE_DIR}")
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 7.0.12 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
  set(TOUCHRACK_JUCE_ROOT "${juce_SOURCE_DIR}")
endif()
if(ENABLE_VST2)
  set(VST2_VENDOR "${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/Xaymar-vst2sdk")
  set(VST2_COMPAT "${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/JuceVst2Compat")
  juce_set_vst2_sdk_path("${VST2_COMPAT}")
  set(VST2_ENABLED 1)
else()
  set(VST2_ENABLED 0)
endif()
if(ENABLE_ASIO)
  if(NOT EXISTS "${ASIO_SDK}/common/iasiodrv.h")
    message(FATAL_ERROR "Set ASIO_SDK to an authorized Steinberg ASIO SDK root (common/iasiodrv.h), or disable ENABLE_ASIO.")
  endif()
  include(cmake/AsioCompatibility.cmake)
  touchrack_prepare_asio_compatibility()
  set(ASIO_ENABLED 1)
else()
  set(ASIO_ENABLED 0)
endif()
include(cmake/AboutNotices.cmake)
touchrack_make_about_notices("${CMAKE_CURRENT_BINARY_DIR}/about_notices.txt" "${TOUCHRACK_JUCE_ROOT}")
juce_add_binary_data(TouchRackAssets SOURCES
  "${CMAKE_CURRENT_SOURCE_DIR}/Assets/logo.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/Assets/flexstyle.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/Assets/app_icon.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/Assets/app_icon_small.png"
  "${CMAKE_CURRENT_BINARY_DIR}/about_notices.txt")
juce_add_gui_app(TouchRack
  VERSION "${PROJECT_VERSION}"
  PRODUCT_NAME "TouchRack"
  COMPANY_NAME "Flexstyle"
  ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/app_icon.png"
  ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/app_icon_small.png")
target_sources(TouchRack PRIVATE Source/Main.cpp Source/Bridge.cpp Source/Worker.cpp Source/Rack.cpp Source/Catalog.cpp)
target_compile_definitions(TouchRack PRIVATE
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=1
  JUCE_PLUGINHOST_VST3=1 JUCE_PLUGINHOST_VST=${VST2_ENABLED}
  JUCE_ASIO=${ASIO_ENABLED} NOMINMAX WIN32_LEAN_AND_MEAN)
enable_testing()
add_test(NAME AboutNotices COMMAND "${CMAKE_COMMAND}"
  "-DJUCE_ROOT=${TOUCHRACK_JUCE_ROOT}"
  "-DABOUT_FILE=${CMAKE_CURRENT_BINARY_DIR}/about_notices.txt"
  "-DDISTRIBUTION_FILE=${CMAKE_CURRENT_BINARY_DIR}/THIRD_PARTY_LICENSES.txt"
  -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/about_notices.cmake")
add_executable(TouchRackProgramTest tests/programs.cpp)
add_test(NAME Programs COMMAND TouchRackProgramTest)
add_executable(TouchRackLiveLayoutTest tests/live_layout.cpp)
add_test(NAME LiveLayout COMMAND TouchRackLiveLayoutTest)
add_executable(TouchRackControlValuesTest tests/control_values.cpp)
add_test(NAME ControlValues COMMAND TouchRackControlValuesTest)
add_executable(TouchRackCatalogPreferencesTest tests/catalog_preferences.cpp)
add_test(NAME CatalogPreferences COMMAND TouchRackCatalogPreferencesTest)
add_executable(TouchRackPresetGestureTest tests/preset_gesture.cpp)
add_test(NAME PresetGesture COMMAND TouchRackPresetGestureTest)
add_executable(TouchRackArchitectureTest tests/architecture.cpp)
add_test(NAME Architecture COMMAND TouchRackArchitectureTest)
add_executable(TouchRackMidiRoutingTest tests/midi_routing.cpp)
add_test(NAME MidiRouting COMMAND TouchRackMidiRoutingTest)
add_executable(TouchRackMixingTest tests/mixing.cpp)
add_executable(TouchRackMetronomeTest tests/metronome.cpp)
add_test(NAME Metronome COMMAND TouchRackMetronomeTest)
add_test(NAME Mixing COMMAND TouchRackMixingTest)
add_executable(TouchRackAudioRoutingTest tests/audio_routing.cpp)
add_test(NAME AudioRouting COMMAND TouchRackAudioRoutingTest)
# Compile and run the existing transport and cross-process ABI checks
# on each architecture, including when VST2 hosting is disabled.
add_executable(TouchRackPerformanceTest tests/performance.cpp)
add_test(NAME Performance COMMAND TouchRackPerformanceTest)
add_executable(TouchRackProtocolTest tests/protocol.cpp)
add_test(NAME Protocol COMMAND TouchRackProtocolTest)
if(VST2_ENABLED)
  target_include_directories(TouchRack PRIVATE "${VST2_VENDOR}/include")
  # JUCE includes aeffect*.h inside namespace Vst2. Import the SDK at global scope.
  if(MSVC)
    target_compile_options(TouchRack PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/FI${VST2_COMPAT}/CompatPrelude.h>")
  else()
    target_compile_options(TouchRack PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include \"${VST2_COMPAT}/CompatPrelude.h\">")
  endif()
  add_executable(TouchRackVst2AbiTest tests/vst2_compat.cpp)
  target_include_directories(TouchRackVst2AbiTest PRIVATE "${VST2_COMPAT}" "${VST2_VENDOR}/include")
  add_test(NAME Vst2Abi COMMAND TouchRackVst2AbiTest)
endif()
if(ASIO_ENABLED)
  target_include_directories(TouchRack PRIVATE "${ASIO_SDK}/common" "${ASIO_SDK}/host" "${ASIO_SDK}/host/pc")
endif()
target_link_libraries(TouchRack PRIVATE TouchRackAssets juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_extra juce::juce_recommended_config_flags juce::juce_recommended_warning_flags ole32 uuid)
if(MSVC)
  # Decode all C++ source literals as UTF-8, regardless of the Windows ACP.
  target_compile_options(TouchRack PRIVATE /bigobj "$<$<COMPILE_LANGUAGE:CXX>:/utf-8>")
endif()

# Preserve attribution when building directly with CMake as well as Build.ps1.
add_custom_command(TARGET TouchRack POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/COPYING" "$<TARGET_FILE_DIR:TouchRack>/COPYING"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE_NOTICE.txt" "$<TARGET_FILE_DIR:TouchRack>/LICENSE_NOTICE.txt"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/licenses" "$<TARGET_FILE_DIR:TouchRack>/licenses"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md" "$<TARGET_FILE_DIR:TouchRack>/THIRD_PARTY_NOTICES.md"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/THIRD_PARTY_LICENSES.txt" "$<TARGET_FILE_DIR:TouchRack>/THIRD_PARTY_LICENSES.txt"
  VERBATIM)

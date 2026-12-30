# JUCE 7.0.12 predates ASIO SDK releases using ASIOInt32 in IASIO.
# Work on a build-local copy of the module, not either user's SDK checkout.
function(touchrack_prepare_asio_compatibility)
  get_target_property(_modules juce_audio_devices INTERFACE_JUCE_MODULE_PATH)
  set(_original "${_modules}/juce_audio_devices")
  set(_copy "${CMAKE_CURRENT_BINARY_DIR}/asio-compat/juce_audio_devices")
  if(NOT EXISTS "${_original}/native/juce_ASIO_windows.cpp")
    message(FATAL_ERROR "Cannot locate JUCE's ASIO source in ${_original}. TouchRack expects JUCE 7.0.12.")
  endif()

  file(COPY "${_original}" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/asio-compat")
  set(_native "${_original}/native/juce_ASIO_windows.cpp")
  # Trigger configuration if the original ASIO implementation changes.
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_native}")
  file(READ "${_native}" _asio)
  # Derive the exact pointed-to type from the installed SDK rather than
  # casting long* to int32_t* (which would violate C++ aliasing rules).
  set(_marker "#define JUCE_ASIOCALLBACK __cdecl")
  string(FIND "${_asio}" "${_marker}" _found)
  if(_found EQUAL -1)
    message(FATAL_ERROR "Unknown JUCE ASIO implementation. Use JUCE 7.0.12.")
  endif()
  string(REPLACE "${_marker}" "${_marker}

template <typename R, typename C, typename T, typename... Args>
T touchRackAsioValueType (R (C::*)(T*, Args...));
using TouchRackAsioInt = decltype(touchRackAsioValueType(&IASIO::getChannels));
static_assert(sizeof(TouchRackAsioInt) == 4, \"ASIO expects a 32-bit channel count\");
" _asio "${_asio}")
  foreach(_declaration IN ITEMS
      "totalNumInputChans = 0, totalNumOutputChans"
      "inputLatency = 0, outputLatency"
      "minBufferSize = 0, maxBufferSize"
      "totalInChannels = 0, totalOutChannels"
      "newPreferredSize = 0"
      "numSources = numElementsInArray (clocks)"
      "newInps = 0, newOuts")
    string(FIND "${_asio}" "long ${_declaration}" _found)
    if(_found EQUAL -1)
      message(FATAL_ERROR "Unexpected JUCE ASIO declaration: ${_declaration}. Use JUCE 7.0.12.")
    endif()
    string(REPLACE "long ${_declaration}" "TouchRackAsioInt ${_declaration}" _asio "${_asio}")
  endforeach()
  # The SDK callback declarations also changed from long to ASIOInt32
  # (and ASIOBool for buffer-switch directProcess). Their function-pointer
  # types must match exactly, not just have the same binary width.
  foreach(_callback IN ITEMS
      "bufferSwitchCallback (long index, long)"
      "bufferSwitchTimeInfoCallback (ASIOTime*, long index, long)"
      "asioMessagesCallback (long selector, long value, void*, double*)")
    string(FIND "${_asio}" "JUCE_ASIOCALLBACK ${_callback}" _found)
    if(_found EQUAL -1)
      message(FATAL_ERROR "Unexpected JUCE ASIO callback: ${_callback}. Use JUCE 7.0.12.")
    endif()
  endforeach()
  string(REPLACE "bufferSwitchCallback (long index, long)"
    "bufferSwitchCallback (TouchRackAsioInt index, ASIOBool)" _asio "${_asio}")
  string(REPLACE "bufferSwitchTimeInfoCallback (ASIOTime*, long index, long)"
    "bufferSwitchTimeInfoCallback (ASIOTime*, TouchRackAsioInt index, ASIOBool)" _asio "${_asio}")
  string(REPLACE "long JUCE_ASIOCALLBACK asioMessagesCallback (long selector, long value, void*, double*)"
    "TouchRackAsioInt JUCE_ASIOCALLBACK asioMessagesCallback (TouchRackAsioInt selector, TouchRackAsioInt value, void*, double*)" _asio "${_asio}")
  # Internal JUCE methods continue to accept long by value, which has the
  # same signed 32-bit range on Windows. No function-pointer casts are used.
  # The original JUCE source and its ISC copyright notice remain intact.
  file(WRITE "${_copy}/native/juce_ASIO_windows.cpp" "${_asio}")

  # JUCE's module is an INTERFACE target. Replace only its compiled
  # amalgamation, so the unchanged shared SDK files are never modified.
  set(_old "${_original}/juce_audio_devices.cpp")
  set(_new "${_copy}/juce_audio_devices.cpp")
  get_target_property(_sources juce_audio_devices INTERFACE_SOURCES)
  list(FIND _sources "${_old}" _idx)
  if(_idx EQUAL -1)
    message(FATAL_ERROR "Could not identify JUCE audio-devices compilation unit.")
  endif()
  list(REMOVE_AT _sources "${_idx}")
  list(INSERT _sources "${_idx}" "${_new}")
  set_property(TARGET juce_audio_devices PROPERTY INTERFACE_SOURCES "${_sources}")
  get_target_property(_module_sources juce_audio_devices INTERFACE_JUCE_MODULE_SOURCES)
  list(REMOVE_ITEM _module_sources "${_old}")
  list(APPEND _module_sources "${_new}")
  set_property(TARGET juce_audio_devices PROPERTY INTERFACE_JUCE_MODULE_SOURCES "${_module_sources}")
  message(STATUS "TouchRack: build-local JUCE ASIO integer compatibility enabled")
endfunction()

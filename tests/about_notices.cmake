cmake_minimum_required(VERSION 3.22)
include("${CMAKE_CURRENT_LIST_DIR}/../cmake/AboutNotices.cmake")

# Synthetic fixtures exercise the formatting of JUCE 7.0.12 without
# embedding a substitute for the actual SDK's license in the application.
set(wrapped [=[/*
    Copyright (c) Test fixture
    Terms of the ISC license. Permission
    To use, copy, modify, and/or distribute is hereby granted
    provided this permission notice remains in all copies.
    TEST FIXTURE ONLY; NOT FOR DISTRIBUTION.
*/]=])
set(trailing "\n/* later module metadata */\n#pragma once")
touchrack_extract_isc_notice("${wrapped}${trailing}" detected)
if(NOT detected STREQUAL wrapped)
  message(FATAL_ERROR "Wrapped ISC notice was not extracted unchanged.")
endif()

string(REPLACE "Permission\n    To use" "PERMISSION\r\n\tTO   USE" variant "${wrapped}")
touchrack_extract_isc_notice("${variant}${trailing}" detected)
if(NOT detected STREQUAL variant)
  message(FATAL_ERROR "Mixed case/CRLF/whitespace was not accepted.")
endif()
string(REPLACE "Permission\n    To use" "Permission to use" flat "${wrapped}")
touchrack_extract_isc_notice("${flat}" detected)
if(NOT detected STREQUAL flat)
  message(FATAL_ERROR "Single-line notice was not accepted.")
endif()
foreach(invalid IN ITEMS
    "/* Copyright Test; GPL license. Permission to use is hereby granted; permission notice. */"
    "/* Copyright Test; ISC license. */"
    "/* Copyright Test; ISC license. Permission to use is hereby granted; permission notice."
    "#pragma once")
  touchrack_extract_isc_notice("${invalid}" detected)
  if(NOT detected STREQUAL "")
    message(FATAL_ERROR "Unrecognized or incomplete header incorrectly accepted.")
  endif()
endforeach()
set(bundle "")
touchrack_append_notice(bundle "JUCE - ISC License" "${wrapped}")
set(original_bundle "${bundle}")
touchrack_append_notice(bundle "JUCE - ISC License" "${wrapped}")
if(NOT bundle STREQUAL original_bundle)
  message(FATAL_ERROR "Identical notices should be deduplicated.")
endif()
message(STATUS "ISC notice extraction regression fixtures passed.")

# A normal CTest run also verifies the ACTUAL local JUCE headers and
# configure-time files for this architecture, not only the synthetic cases.
if(DEFINED JUCE_ROOT OR DEFINED ABOUT_FILE OR DEFINED DISTRIBUTION_FILE)
  if(NOT IS_DIRECTORY "${JUCE_ROOT}" OR NOT EXISTS "${ABOUT_FILE}"
      OR NOT EXISTS "${DISTRIBUTION_FILE}")
    message(FATAL_ERROR "Cannot verify generated notices: missing JUCE root or notice files.")
  endif()
  file(READ "${ABOUT_FILE}" about)
  file(READ "${DISTRIBUTION_FILE}" distribution)
  foreach(module IN ITEMS juce_core juce_events juce_audio_basics juce_audio_devices)
    set(path "${JUCE_ROOT}/modules/${module}/${module}.h")
    if(NOT EXISTS "${path}")
      message(FATAL_ERROR "Missing ${module} header: ${path}")
    endif()
    file(READ "${path}" header LIMIT 16384)
    touchrack_extract_isc_notice("${header}" notice)
    if(notice STREQUAL "")
      message(FATAL_ERROR "Unrecognized license in ${module}; review SDK licensing before distribution.")
    endif()
    string(FIND "${about}" "${notice}" in_about)
    string(FIND "${distribution}" "${notice}" in_distribution)
    if(in_about LESS 0 OR in_distribution LESS 0)
      message(FATAL_ERROR "Original ${module} license comment missing from About or THIRD_PARTY_LICENSES.txt.")
    endif()
  endforeach()
  message(STATUS "All four local JUCE ISC notices verified in About and distribution.")
endif()

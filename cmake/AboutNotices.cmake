# Collect actual license texts from the SDK versions used by this build.
# Keep developer-facing terms and optional-component notices out of About;
# preserve them separately where a redistribution review may need them.
function(touchrack_append_notice variable title notice)
  string(STRIP "${notice}" clean)
  if(clean STREQUAL "")
    return()
  endif()
  # Avoid repeating identical license notices from several module headers.
  string(SHA256 hash "${clean}")
  set(seen "${${variable}_seen}")
  if(hash IN_LIST seen)
    return()
  endif()
  list(APPEND seen "${hash}")
  set(${variable}_seen "${seen}" PARENT_SCOPE)
  set(${variable} "${${variable}}\n\n${title}\n\n${clean}\n" PARENT_SCOPE)
endfunction()

function(touchrack_read_notice path result)
  file(READ "${path}" notice)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
  set(${result} "${notice}" PARENT_SCOPE)
endfunction()

# Extract the opening ISC comment from the local module header. Match a
# normalized copy, but return the original comment verbatim for redistribution.
# JUCE 7.0.12 wraps "Permission" and "To use" across two lines.
function(touchrack_extract_isc_notice header result)
  set(${result} "" PARENT_SCOPE)
  string(FIND "${header}" "/*" begin)
  if(begin LESS 0)
    return()
  endif()
  string(SUBSTRING "${header}" ${begin} -1 remainder)
  string(FIND "${remainder}" "*/" end)
  if(end LESS 0)
    return()
  endif()
  math(EXPR length "${end}+2")
  string(SUBSTRING "${remainder}" 0 ${length} notice)
  string(TOLOWER "${notice}" normalized)
  string(REGEX REPLACE "[ \t\r\n]+" " " normalized "${normalized}")
  if(normalized MATCHES "isc license" AND normalized MATCHES "copyright"
     AND normalized MATCHES "permission to use" AND normalized MATCHES "hereby granted"
     AND normalized MATCHES "permission notice")
    set(${result} "${notice}" PARENT_SCOPE)
  endif()
endfunction()

function(touchrack_make_about_notices output juce_root)
  get_filename_component(juce_root "${juce_root}" ABSOLUTE)
  get_filename_component(output_dir "${output}" DIRECTORY)

  # The VST and ASIO SDK agreements have explicit trademark/attribution
  # language. ASIO wording covers the older About-box attribution as well as
  # the newer trademark notice, without assuming which agreement was signed.
  # Preserve the author's GPLv3-only notice verbatim at the top of About.
  touchrack_read_notice("${CMAKE_CURRENT_SOURCE_DIR}/LICENSE_NOTICE.txt" program_notice)
  set(about "${program_notice}")
  string(APPEND about "\nVST is a registered trademark of Steinberg Media Technologies GmbH.\n")
  if(ASIO_ENABLED)
    string(APPEND about "\nASIO is a registered trademark of Steinberg Media Technologies GmbH.\n"
                        "ASIO Technology by Steinberg Media Technologies GmbH.\n")
  endif()
  string(APPEND about "\nThis software is based in part on the work of the Independent JPEG Group.\n")

  # The clean-room VST2 licenses require full notices in binary distribution.
  # The original source and license files remain in the source package even
  # when VST2 hosting is disabled, but omit them from a VST2-free executable.
  if(VST2_ENABLED)
    foreach(name IN ITEMS Xaymar-vst2sdk-LICENSE.txt Xaymar-vst2sdk-header-LICENSE.txt
                          Xaymar-vst2sdk-legacy-declarations-LICENSE.txt)
      touchrack_read_notice("${CMAKE_CURRENT_SOURCE_DIR}/licenses/${name}" notice)
      if(name STREQUAL "Xaymar-vst2sdk-LICENSE.txt")
        set(title "Xaymar vst2sdk - BSD 3-Clause License")
      elseif(name STREQUAL "Xaymar-vst2sdk-header-LICENSE.txt")
        set(title "Xaymar vst2sdk - header license")
        # The introductory line describes the project, not its legal terms.
        # Leave the copyright, conditions and disclaimer intact.
        string(REGEX REPLACE "^/\\*[^\n]*\n" "" notice "${notice}")
        string(REGEX REPLACE "(^|\n)[ ]*\\*[ ]?" "\\1" notice "${notice}")
        string(REGEX REPLACE "\n[ ]*/[\r\n ]*$" "" notice "${notice}")
      else()
        set(title "Xaymar vst2sdk - legacy timing and speaker declarations")
        string(REGEX REPLACE "^/\\*[\r\n]*" "" notice "${notice}")
        string(REGEX REPLACE "(^|\n)[ ]*\\*[ ]?" "\\1" notice "${notice}")
        string(REGEX REPLACE "\n[ ]*/[\r\n ]*$" "" notice "${notice}")
      endif()
      touchrack_append_notice(about "${title}" "${notice}")
    endforeach()
  endif()

  # JUCE 7's four ISC modules put their actual license in source headers.
  # Extract the opening license comment, not the module's implementation.
  foreach(module IN ITEMS juce_core juce_events juce_audio_basics juce_audio_devices)
    set(path "${juce_root}/modules/${module}/${module}.h")
    if(EXISTS "${path}")
      file(READ "${path}" header LIMIT 16384)
      set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
      touchrack_extract_isc_notice("${header}" notice)
      if(NOT notice STREQUAL "")
        touchrack_append_notice(about "JUCE - ISC License" "${notice}")
      else()
        message(WARNING "TouchRack: verify the applicable license of ${module}; expected a JUCE 7 ISC header.")
      endif()
    else()
      message(WARNING "TouchRack: missing ${module} header; verify its license before distribution.")
    endif()
  endforeach()

  # Windows builds include FLAC and Ogg Vorbis through juce_audio_formats.
  # Their actual BSD text appears after JUCE's explanatory preamble in these
  # bundled documents. Match the original copyright onwards, not the preface.
  foreach(relative IN ITEMS "flac/Flac Licence.txt" "oggvorbis/Ogg Vorbis Licence.txt")
    set(path "${juce_root}/modules/juce_audio_formats/codecs/${relative}")
    if(EXISTS "${path}")
      touchrack_read_notice("${path}" notice)
      string(FIND "${notice}" "Copyright" copyright_start)
      if(copyright_start GREATER_EQUAL 0 AND notice MATCHES "Redistribution and use in source and binary forms")
        string(SUBSTRING "${notice}" ${copyright_start} -1 notice)
      endif()
      if(relative MATCHES "^flac/")
        set(title "FLAC - BSD License")
      else()
        set(title "Ogg Vorbis - BSD License")
      endif()
      touchrack_append_notice(about "${title}" "${notice}")
    else()
      message(WARNING "TouchRack: bundled codec license not found: ${relative}; check the JUCE checkout before distribution.")
    endif()
  endforeach()

  # Build a companion notice file in addition to embedded About text. Keep
  # potentially applicable license texts verbatim for release review, rather
  # than trying to infer the developer's commercial/GPL license election.
  set(distribution "${about}")
  set(distribution_seen "${about_seen}")
  if(ASIO_ENABLED)
    string(APPEND distribution "\nASIO is a trademark and software of Steinberg Media Technologies GmbH.\n")
  endif()

  file(GLOB juce_notices CONFIGURE_DEPENDS LIST_DIRECTORIES false
    "${juce_root}/LICENSE*" "${juce_root}/LICENCE*" "${juce_root}/COPYING*" "${juce_root}/NOTICE*")
  file(GLOB_RECURSE root_licenses CONFIGURE_DEPENDS LIST_DIRECTORIES false "${juce_root}/LICENSES/*")
  list(APPEND juce_notices ${root_licenses})
  # Only collect license documents from modules linked by TouchRack, not
  # example projects, AAX/AU plugin clients, Android builds, or build tools.
  foreach(module IN ITEMS juce_core juce_events juce_data_structures juce_graphics
                          juce_gui_basics juce_gui_extra juce_audio_basics juce_audio_devices
                          juce_audio_formats juce_audio_processors juce_audio_utils)
    set(base "${juce_root}/modules/${module}")
    file(GLOB_RECURSE module_notices CONFIGURE_DEPENDS LIST_DIRECTORIES false
      "${base}/*LICENSE*" "${base}/*LICENCE*" "${base}/*License*" "${base}/*Licence*"
      "${base}/COPYING*" "${base}/NOTICE*")
    list(APPEND juce_notices ${module_notices})
  endforeach()
  # Some upstream notices are distributed under the name README.
  foreach(relative IN ITEMS juce_graphics/image_formats/jpglib/README juce_core/zip/zlib/README)
    if(EXISTS "${juce_root}/modules/${relative}")
      list(APPEND juce_notices "${juce_root}/modules/${relative}")
    endif()
  endforeach()
  list(REMOVE_DUPLICATES juce_notices)
  list(SORT juce_notices)
  foreach(path IN LISTS juce_notices)
    file(RELATIVE_PATH name "${juce_root}" "${path}")
    if(name MATCHES "(^|/)(oboe|Android|AudioUnitSDK|AAX)/")
      continue()
    endif()
    get_filename_component(ext "${path}" EXT)
    string(TOLOWER "${ext}" ext)
    if(ext STREQUAL "" OR ext MATCHES "^\\.(txt|md|rst|license|licence)$")
      touchrack_read_notice("${path}" notice)
      touchrack_append_notice(distribution "JUCE / ${name}" "${notice}")
    endif()
  endforeach()

  if(ASIO_ENABLED)
    file(GLOB_RECURSE asio_notices CONFIGURE_DEPENDS LIST_DIRECTORIES false
      "${ASIO_SDK}/*LICENSE*" "${ASIO_SDK}/*LICENCE*" "${ASIO_SDK}/*License*" "${ASIO_SDK}/*Licence*"
      "${ASIO_SDK}/COPYING*" "${ASIO_SDK}/NOTICE*")
    foreach(path IN LISTS asio_notices)
      get_filename_component(ext "${path}" EXT)
      string(TOLOWER "${ext}" ext)
      if(ext STREQUAL "" OR ext MATCHES "^\\.(txt|md|rst|license|licence)$")
        file(RELATIVE_PATH name "${ASIO_SDK}" "${path}")
        touchrack_read_notice("${path}" notice)
        touchrack_append_notice(distribution "ASIO SDK / ${name}" "${notice}")
      endif()
    endforeach()
  endif()

  # Retain the exact original Xaymar license files in the companion document
  # for any text that was formatted for readability in About.
  if(VST2_ENABLED)
    foreach(name IN ITEMS Xaymar-vst2sdk-header-LICENSE.txt Xaymar-vst2sdk-legacy-declarations-LICENSE.txt)
      touchrack_read_notice("${CMAKE_CURRENT_SOURCE_DIR}/licenses/${name}" notice)
      touchrack_append_notice(distribution "${name}" "${notice}")
    endforeach()
  endif()
  string(APPEND about "\nThe complete GNU General Public License version 3 is included in COPYING.\n")
  string(APPEND about "\nFull redistribution notices: THIRD_PARTY_LICENSES.txt (included with the application).\n")
  file(WRITE "${output}" "${about}")
  file(WRITE "${output_dir}/THIRD_PARTY_LICENSES.txt" "${distribution}")
endfunction()

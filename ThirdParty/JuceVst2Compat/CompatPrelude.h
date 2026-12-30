#pragma once
// JUCE includes aeffect*.h inside namespace Vst2. Import the upstream
// C SDK and standard library at global scope before that happens.
#include <cstddef>
#include <cstdint>
#include <type_traits>
#if !defined(_WIN32) && !defined(__cdecl)
 #define __cdecl
#endif
#include <vst.h>

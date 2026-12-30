/* An attempt at an untained clean room reimplementation of the widely popular VST 2.x SDK.
 * Copyright (c) 2020 Xaymar Dirks <info@xaymar.com> (previously known as Michael Fabian Dirks)
 *
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
 * following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following
 *    disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the
 *    following disclaimer in the documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once
// TouchRack JUCE 7.0.12 adapter, based on Xaymar vst2sdk v0.4.0.
// Include inside JUCE's namespace Vst2; CompatPrelude.h is forced first.
#ifndef VST2SDK_VST_H
 #error Include CompatPrelude.h at global scope before the JUCE compatibility headers.
#endif
#define VSTCALLBACK VST_FUNCTION_INTERFACE
using VstInt32 = ::std::int32_t;
using VstIntPtr = ::std::intptr_t;
#pragma pack(push, 8)
struct AEffect;
using audioMasterCallback = VstIntPtr (VSTCALLBACK *)(AEffect*, VstInt32, VstInt32, VstIntPtr, void*, float);
struct AEffect {
    VstInt32 magic;
    VstIntPtr (VSTCALLBACK *dispatcher)(AEffect*, VstInt32, VstInt32, VstIntPtr, void*, float);
    void (VSTCALLBACK *process)(AEffect*, float**, float**, VstInt32);
    void (VSTCALLBACK *setParameter)(AEffect*, VstInt32, float);
    float (VSTCALLBACK *getParameter)(AEffect*, VstInt32);
    VstInt32 numPrograms, numParams, numInputs, numOutputs, flags;
    VstIntPtr resvd1, resvd2;
    VstInt32 initialDelay, realQualities, offQualities;
    float ioRatio;
    void* object;
    void* user;
    VstInt32 uniqueID, version;
    void (VSTCALLBACK *processReplacing)(AEffect*, float**, float**, VstInt32);
    void (VSTCALLBACK *processDoubleReplacing)(AEffect*, double**, double**, VstInt32);
    char future[56];
};
#pragma pack(pop)
static_assert(sizeof(AEffect) == sizeof(::vst_effect_t));
static_assert(sizeof(AEffect) == (sizeof(void*) == 8 ? 192 : 144));
static_assert(sizeof(VstIntPtr) == sizeof(void*));
static_assert(offsetof(AEffect, magic) == offsetof(::vst_effect_t, magic_number));
static_assert(offsetof(AEffect, dispatcher) == offsetof(::vst_effect_t, control));
static_assert(offsetof(AEffect, process) == offsetof(::vst_effect_t, process));
static_assert(offsetof(AEffect, setParameter) == offsetof(::vst_effect_t, set_parameter));
static_assert(offsetof(AEffect, getParameter) == offsetof(::vst_effect_t, get_parameter));
static_assert(offsetof(AEffect, numPrograms) == offsetof(::vst_effect_t, num_programs));
static_assert(offsetof(AEffect, numParams) == offsetof(::vst_effect_t, num_params));
static_assert(offsetof(AEffect, numInputs) == offsetof(::vst_effect_t, num_inputs));
static_assert(offsetof(AEffect, numOutputs) == offsetof(::vst_effect_t, num_outputs));
static_assert(offsetof(AEffect, flags) == offsetof(::vst_effect_t, flags));
static_assert(offsetof(AEffect, resvd1) == offsetof(::vst_effect_t, _unknown_00));
static_assert(offsetof(AEffect, resvd2) == offsetof(::vst_effect_t, _unknown_01));
static_assert(offsetof(AEffect, initialDelay) == offsetof(::vst_effect_t, delay));
static_assert(offsetof(AEffect, realQualities) == offsetof(::vst_effect_t, _unknown_02));
static_assert(offsetof(AEffect, offQualities) == offsetof(::vst_effect_t, _unknown_03));
static_assert(offsetof(AEffect, ioRatio) == offsetof(::vst_effect_t, input_output_ratio));
static_assert(offsetof(AEffect, object) == offsetof(::vst_effect_t, effect_internal));
static_assert(offsetof(AEffect, user) == offsetof(::vst_effect_t, host_internal));
static_assert(offsetof(AEffect, uniqueID) == offsetof(::vst_effect_t, unique_id));
static_assert(offsetof(AEffect, version) == offsetof(::vst_effect_t, version));
static_assert(offsetof(AEffect, processReplacing) == offsetof(::vst_effect_t, process_float));
static_assert(offsetof(AEffect, processDoubleReplacing) == offsetof(::vst_effect_t, process_double));
static_assert(offsetof(AEffect, future) == offsetof(::vst_effect_t, _unknown));

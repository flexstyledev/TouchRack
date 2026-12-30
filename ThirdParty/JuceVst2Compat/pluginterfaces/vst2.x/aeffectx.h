/*
 * Copyright 2024 Michael Fabian 'Xaymar' Dirks <info@xaymar.com>
 * Copyright 2024 Steinberg Media Technologies GmbH
 * 
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:
 * 
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.
 * 
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote products derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once
#include "aeffect.h"
// Additional JUCE-facing ABI names, based on Xaymar v0.4.0 and the
// supplemental time/speaker declarations in Xaymar v0.3.4 (BSD-3-Clause).
// Numbered SDK opcodes are used where descriptive upstream aliases differ
// from the historical host ABI. Do not use the upstream x86 callback type.
inline constexpr VstInt32 audioMasterAutomate = ::VST_HOST_OPCODE_00;
inline constexpr VstInt32 audioMasterVersion = ::VST_HOST_OPCODE_01;
inline constexpr VstInt32 audioMasterCurrentId = ::VST_HOST_OPCODE_02;
inline constexpr VstInt32 audioMasterIdle = ::VST_HOST_OPCODE_03;
inline constexpr VstInt32 audioMasterPinConnected = ::VST_HOST_OPCODE_04;
inline constexpr VstInt32 audioMasterWantMidi = ::VST_HOST_OPCODE_06;
inline constexpr VstInt32 audioMasterGetTime = ::VST_HOST_OPCODE_07;
inline constexpr VstInt32 audioMasterProcessEvents = ::VST_HOST_OPCODE_08;
inline constexpr VstInt32 audioMasterSetTime = ::VST_HOST_OPCODE_09;
inline constexpr VstInt32 audioMasterTempoAt = ::VST_HOST_OPCODE_0A;
inline constexpr VstInt32 audioMasterGetNumAutomatableParameters = ::VST_HOST_OPCODE_0B;
inline constexpr VstInt32 audioMasterGetParameterQuantization = ::VST_HOST_OPCODE_0C;
inline constexpr VstInt32 audioMasterIOChanged = ::VST_HOST_OPCODE_0D;
inline constexpr VstInt32 audioMasterNeedIdle = ::VST_HOST_OPCODE_0E;
inline constexpr VstInt32 audioMasterSizeWindow = ::VST_HOST_OPCODE_0F;
inline constexpr VstInt32 audioMasterGetSampleRate = ::VST_HOST_OPCODE_10;
inline constexpr VstInt32 audioMasterGetBlockSize = ::VST_HOST_OPCODE_11;
inline constexpr VstInt32 audioMasterGetInputLatency = ::VST_HOST_OPCODE_12;
inline constexpr VstInt32 audioMasterGetOutputLatency = ::VST_HOST_OPCODE_13;
inline constexpr VstInt32 audioMasterGetPreviousPlug = ::VST_HOST_OPCODE_14;
inline constexpr VstInt32 audioMasterGetNextPlug = ::VST_HOST_OPCODE_15;
inline constexpr VstInt32 audioMasterWillReplaceOrAccumulate = ::VST_HOST_OPCODE_16;
inline constexpr VstInt32 audioMasterGetCurrentProcessLevel = ::VST_HOST_OPCODE_17;
inline constexpr VstInt32 audioMasterGetAutomationState = ::VST_HOST_OPCODE_18;
inline constexpr VstInt32 audioMasterOfflineStart = ::VST_HOST_OPCODE_19;
inline constexpr VstInt32 audioMasterOfflineRead = ::VST_HOST_OPCODE_1A;
inline constexpr VstInt32 audioMasterOfflineWrite = ::VST_HOST_OPCODE_1B;
inline constexpr VstInt32 audioMasterOfflineGetCurrentPass = ::VST_HOST_OPCODE_1C;
inline constexpr VstInt32 audioMasterOfflineGetCurrentMetaPass = ::VST_HOST_OPCODE_1D;
inline constexpr VstInt32 audioMasterSetOutputSampleRate = ::VST_HOST_OPCODE_1E;
inline constexpr VstInt32 audioMasterGetOutputSpeakerArrangement = ::VST_HOST_OPCODE_1F;
inline constexpr VstInt32 audioMasterGetVendorString = ::VST_HOST_OPCODE_20;
inline constexpr VstInt32 audioMasterGetProductString = ::VST_HOST_OPCODE_21;
inline constexpr VstInt32 audioMasterGetVendorVersion = ::VST_HOST_OPCODE_22;
inline constexpr VstInt32 audioMasterVendorSpecific = ::VST_HOST_OPCODE_23;
inline constexpr VstInt32 audioMasterSetIcon = ::VST_HOST_OPCODE_24;
inline constexpr VstInt32 audioMasterCanDo = ::VST_HOST_OPCODE_25;
inline constexpr VstInt32 audioMasterGetLanguage = ::VST_HOST_OPCODE_26;
inline constexpr VstInt32 audioMasterOpenWindow = ::VST_HOST_OPCODE_27;
inline constexpr VstInt32 audioMasterCloseWindow = ::VST_HOST_OPCODE_28;
inline constexpr VstInt32 audioMasterGetDirectory = ::VST_HOST_OPCODE_29;
inline constexpr VstInt32 audioMasterUpdateDisplay = ::VST_HOST_OPCODE_2A;
inline constexpr VstInt32 audioMasterBeginEdit = ::VST_HOST_OPCODE_2B;
inline constexpr VstInt32 audioMasterEndEdit = ::VST_HOST_OPCODE_2C;
inline constexpr VstInt32 effOpen = ::VST_EFFECT_OPCODE_00;
inline constexpr VstInt32 effClose = ::VST_EFFECT_OPCODE_01;
inline constexpr VstInt32 effSetProgram = ::VST_EFFECT_OPCODE_02;
inline constexpr VstInt32 effGetProgram = ::VST_EFFECT_OPCODE_03;
inline constexpr VstInt32 effSetProgramName = ::VST_EFFECT_OPCODE_04;
inline constexpr VstInt32 effGetProgramName = ::VST_EFFECT_OPCODE_05;
inline constexpr VstInt32 effGetParamLabel = ::VST_EFFECT_OPCODE_06;
inline constexpr VstInt32 effGetParamDisplay = ::VST_EFFECT_OPCODE_07;
inline constexpr VstInt32 effGetParamName = ::VST_EFFECT_OPCODE_08;
inline constexpr VstInt32 effSetSampleRate = ::VST_EFFECT_OPCODE_0A;
inline constexpr VstInt32 effSetBlockSize = ::VST_EFFECT_OPCODE_0B;
inline constexpr VstInt32 effMainsChanged = ::VST_EFFECT_OPCODE_0C;
inline constexpr VstInt32 effEditGetRect = ::VST_EFFECT_OPCODE_0D;
inline constexpr VstInt32 effEditOpen = ::VST_EFFECT_OPCODE_0E;
inline constexpr VstInt32 effEditClose = ::VST_EFFECT_OPCODE_0F;
inline constexpr VstInt32 effEditIdle = ::VST_EFFECT_OPCODE_13;
inline constexpr VstInt32 effEditTop = ::VST_EFFECT_OPCODE_14;
inline constexpr VstInt32 effIdentify = ::VST_EFFECT_OPCODE_16;
inline constexpr VstInt32 effGetChunk = ::VST_EFFECT_OPCODE_17;
inline constexpr VstInt32 effSetChunk = ::VST_EFFECT_OPCODE_18;
inline constexpr VstInt32 effProcessEvents = ::VST_EFFECT_OPCODE_19;
inline constexpr VstInt32 effCanBeAutomated = ::VST_EFFECT_OPCODE_1A;
inline constexpr VstInt32 effGetProgramNameIndexed = ::VST_EFFECT_OPCODE_1D;
inline constexpr VstInt32 effConnectInput = ::VST_EFFECT_OPCODE_1F;
inline constexpr VstInt32 effConnectOutput = ::VST_EFFECT_OPCODE_20;
inline constexpr VstInt32 effGetInputProperties = ::VST_EFFECT_OPCODE_21;
inline constexpr VstInt32 effGetOutputProperties = ::VST_EFFECT_OPCODE_22;
inline constexpr VstInt32 effGetPlugCategory = ::VST_EFFECT_OPCODE_23;
inline constexpr VstInt32 effSetSpeakerArrangement = ::VST_EFFECT_OPCODE_2A;
inline constexpr VstInt32 effSetBypass = ::VST_EFFECT_OPCODE_2C;
inline constexpr VstInt32 effGetEffectName = ::VST_EFFECT_OPCODE_2D;
inline constexpr VstInt32 effGetVendorString = ::VST_EFFECT_OPCODE_2F;
inline constexpr VstInt32 effGetProductString = ::VST_EFFECT_OPCODE_30;
inline constexpr VstInt32 effGetVendorVersion = ::VST_EFFECT_OPCODE_31;
inline constexpr VstInt32 effVendorSpecific = ::VST_EFFECT_OPCODE_32;
inline constexpr VstInt32 effCanDo = ::VST_EFFECT_OPCODE_33;
inline constexpr VstInt32 effGetTailSize = ::VST_EFFECT_OPCODE_34;
inline constexpr VstInt32 effIdle = ::VST_EFFECT_OPCODE_35;
inline constexpr VstInt32 effKeysRequired = ::VST_EFFECT_OPCODE_39;
inline constexpr VstInt32 effGetSpeakerArrangement = ::VST_EFFECT_OPCODE_45;
inline constexpr VstInt32 effShellGetNextPlugin = ::VST_EFFECT_OPCODE_46;
inline constexpr VstInt32 effStartProcess = ::VST_EFFECT_OPCODE_47;
inline constexpr VstInt32 effStopProcess = ::VST_EFFECT_OPCODE_48;
inline constexpr VstInt32 effSetProcessPrecision = ::VST_EFFECT_OPCODE_4D;
inline constexpr VstInt32 effFlagsHasEditor = ::VST_EFFECT_FLAG_EDITOR;
inline constexpr VstInt32 effFlagsCanReplacing = ::VST_EFFECT_FLAG_SUPPORTS_FLOAT;
inline constexpr VstInt32 effFlagsProgramChunks = ::VST_EFFECT_FLAG_CHUNKS;
inline constexpr VstInt32 effFlagsIsSynth = ::VST_EFFECT_FLAG_INSTRUMENT;
inline constexpr VstInt32 effFlagsNoSoundInStop = ::VST_EFFECT_FLAG_SILENT_TAIL;
inline constexpr VstInt32 effFlagsCanDoubleReplacing = ::VST_EFFECT_FLAG_SUPPORTS_DOUBLE;
using VstPlugCategory = VstInt32;
inline constexpr VstPlugCategory kPlugCategUnknown = ::VST_EFFECT_CATEGORY_UNCATEGORIZED;
inline constexpr VstPlugCategory kPlugCategEffect = ::VST_EFFECT_CATEGORY_01;
inline constexpr VstPlugCategory kPlugCategSynth = ::VST_EFFECT_CATEGORY_02;
inline constexpr VstPlugCategory kPlugCategAnalysis = ::VST_EFFECT_CATEGORY_03;
inline constexpr VstPlugCategory kPlugCategMastering = ::VST_EFFECT_CATEGORY_04;
inline constexpr VstPlugCategory kPlugCategSpacializer = ::VST_EFFECT_CATEGORY_05;
inline constexpr VstPlugCategory kPlugCategRoomFx = ::VST_EFFECT_CATEGORY_06;
inline constexpr VstPlugCategory kPlugSurroundFx = ::VST_EFFECT_CATEGORY_07;
inline constexpr VstPlugCategory kPlugCategRestoration = ::VST_EFFECT_CATEGORY_08;
inline constexpr VstPlugCategory kPlugCategOfflineProcess = ::VST_EFFECT_CATEGORY_09;
inline constexpr VstPlugCategory kPlugCategShell = ::VST_EFFECT_CATEGORY_0A;
inline constexpr VstPlugCategory kPlugCategGenerator = ::VST_EFFECT_CATEGORY_0B;
inline constexpr VstPlugCategory kPlugCategMaxCount = 12;

inline constexpr VstInt32 kVstMidiType = ::VST_EVENT_TYPE_MIDI;
inline constexpr VstInt32 kVstSysExType = ::VST_EVENT_TYPE_MIDI_SYSEX;
inline constexpr VstInt32 kVstPinIsStereo = ::VST_STREAM_FLAG_STEREO;
inline constexpr VstInt32 kVstPinUseSpeaker = ::VST_STREAM_FLAG_USE_TYPE;
inline constexpr VstInt32 kVstMaxProductStrLen = ::VST_BUFFER_SIZE_PRODUCT_NAME;
inline constexpr VstInt32 kVstMaxVendorStrLen = ::VST_BUFFER_SIZE_VENDOR_NAME;
inline constexpr VstInt32 kVstProcessPrecision32 = 0, kVstProcessPrecision64 = 1;
enum : VstInt32 {
    kVstTransportChanged = 1 << 0, kVstTransportPlaying = 1 << 1,
    kVstTransportCycleActive = 1 << 2, kVstTransportRecording = 1 << 3,
    kVstAutomationWriting = 1 << 6, kVstAutomationReading = 1 << 7,
    kVstNanosValid = 1 << 8, kVstPpqPosValid = 1 << 9,
    kVstTempoValid = 1 << 10, kVstBarsValid = 1 << 11,
    kVstCyclePosValid = 1 << 12, kVstTimeSigValid = 1 << 13,
    kVstSmpteValid = 1 << 14, kVstClockValid = 1 << 15
};

#pragma pack(push, 8)


enum VstSmpteFrameRate {
	// Taken from: void Vst2Wrapper::setupProcessTimeInfo ()
	kVstSmpte24fps    = 0,
	kVstSmpte25fps    = 1,
	kVstSmpte2997fps  = 2,
	kVstSmpte30fps    = 3,
	kVstSmpte2997dfps = 4,
	kVstSmpte30dfps   = 5,
	kVstSmpteFilm16mm = 6,
	kVstSmpteFilm35mm = 7,
	kVstSmpte239fps   = 9,
	kVstSmpte249fps   = 10,
	kVstSmpte599fps   = 11,
	kVstSmpte60fps    = 12,
};

struct VstTimeInfo {
	double   samplePos;
	double   sampleRate;
	double   nanoSeconds;
	double   ppqPos;
	double   tempo;
	double   barStartPos;
	double   cycleStartPos;
	double   cycleEndPos;
	VstInt32 timeSigNumerator;
	VstInt32 timeSigDenominator;
	VstInt32 smpteOffset;
	VstInt32 smpteFrameRate;
	VstInt32 samplesToNextClock;
	VstInt32 flags;
};



enum VstSpeakerArrangmentType { // Name adapted from vst.h
	kSpeakerArrUserDefined = -2,
	kSpeakerArrEmpty     = -1,
	// Taken from: VstInt32 Vst2Wrapper::vst3ToVst2SpeakerArr
	kSpeakerArrMono = 0,
	kSpeakerArrStereo,
	kSpeakerArrStereoSurround,
	kSpeakerArrStereoCenter,
	kSpeakerArrStereoSide,
	kSpeakerArrStereoCLfe,
	kSpeakerArr30Cine,
	kSpeakerArr30Music,
	kSpeakerArr31Cine,
	kSpeakerArr31Music,
	kSpeakerArr40Cine,
	kSpeakerArr40Music,
	kSpeakerArr41Cine,
	kSpeakerArr41Music,
	kSpeakerArr50,
	kSpeakerArr51,
	kSpeakerArr60Cine,
	kSpeakerArr60Music,
	kSpeakerArr61Cine,
	kSpeakerArr61Music,
	kSpeakerArr70Cine,
	kSpeakerArr70Music,
	kSpeakerArr71Cine,
	kSpeakerArr71Music,
	kSpeakerArr80Cine,
	kSpeakerArr80Music,
	kSpeakerArr81Cine,
	kSpeakerArr81Music,
	kSpeakerArr102,
};

enum VstSpeakerType { // Name adapted from vst.h
	// Taken from VstInt32 Vst2Wrapper::vst3ToVst2Speaker (Vst::Speaker vst3Speaker)
	kSpeakerUndefined = 0x7fffffff, // Weirdest one to figure out. Why not -1?
	kSpeakerM         = 0,
	kSpeakerL,
	kSpeakerR,
	kSpeakerC,
	kSpeakerLfe,
	kSpeakerLs,
	kSpeakerRs,
	kSpeakerLc,
	kSpeakerRc,
	kSpeakerS,
	kSpeakerSl,
	kSpeakerSr,
	kSpeakerTm,
	kSpeakerTfl,
	kSpeakerTfc,
	kSpeakerTfr,
	kSpeakerTrl,
	kSpeakerTrc,
	kSpeakerTrr,
	kSpeakerLfe2,
};


using ERect = ::vst_rect_t;
using VstSpeakerProperties = ::vst_speaker_properties_t;
// JUCE allocates trailing speaker storage relative to the eight-element base.
struct VstSpeakerArrangement {
    VstInt32 type, numChannels;
    VstSpeakerProperties speakers[8];
};
struct VstPinProperties {
    char label[::VST_BUFFER_SIZE_STREAM_NAME];
    VstInt32 flags, arrangementType;
    char shortLabel[::VST_BUFFER_SIZE_STREAM_LABEL];
    char future[48];
};
struct VstEvent {
    VstInt32 type, byteSize, deltaFrames, flags;
    char data[16];
};
struct VstMidiEvent {
    VstInt32 type, byteSize, deltaFrames, flags, noteLength, noteOffset;
    char midiData[4];
    char detune, noteOffVelocity, reserved1, reserved2;
};
struct VstMidiSysexEvent {
    VstInt32 type, byteSize, deltaFrames, flags, dumpBytes;
    VstIntPtr resvd1;
    char* sysexDump;
    VstIntPtr resvd2;
};
// The wire list has inline pointers, not a pointer to a separate array.
// JUCE extends the array with dynamic tail storage.
struct VstEvents {
    VstInt32 numEvents;
    VstIntPtr reserved;
    VstEvent* events[2];
};
#pragma pack(pop)
static_assert(sizeof(ERect) == 8);
static_assert(sizeof(VstTimeInfo) == 88);
static_assert(sizeof(VstSpeakerProperties) == 112);
static_assert(offsetof(VstSpeakerArrangement, speakers) == offsetof(::vst_speaker_arrangement_t, speakers));
static_assert(sizeof(VstSpeakerArrangement) == 904);
static_assert(sizeof(VstPinProperties) == sizeof(::vst_stream_properties_t));
static_assert(sizeof(VstPinProperties) == 128);
static_assert(offsetof(VstPinProperties, arrangementType) == offsetof(::vst_stream_properties_t, type));
static_assert(sizeof(VstEvent) == sizeof(::vst_event_t));
static_assert(sizeof(VstMidiEvent) == sizeof(::vst_event_midi_t));
static_assert(offsetof(VstMidiEvent, midiData) == 24);
static_assert(sizeof(VstMidiSysexEvent) == sizeof(::vst_event_midi_sysex_t));
static_assert(sizeof(VstMidiSysexEvent) == (sizeof(void*) == 8 ? 48 : 32));
static_assert(offsetof(VstEvents, events) == 2 * sizeof(void*));
static_assert(sizeof(VstEvents) == 4 * sizeof(void*));

#pragma once
#include <cstdint>
#include <cstddef>
#include <type_traits>
#include "Performance.h"
#include "Programs.h"
namespace tr {
constexpr int maxFrames=4096, maxMidi=512, slots=5, effects=4;
constexpr uint32_t magic=0x54524B35;
enum State : int32_t { starting=0, ready=1, failed=2, stopping=3 };
struct MidiPacket { int32_t frame; uint8_t size; uint8_t data[3]; };
// Fixed-width fields and explicit alignment make this safe across x86/x64.
struct alignas(8) Shared {
    uint32_t signature;
    uint32_t parentPid;
    int32_t state, editorRequest, quit, configRequest;
    int32_t rate, block, configuredRate, configuredBlock;
    int32_t frames, midiCount, instrument, reserved;
    int32_t stateRequest, stateResult;
    Transport transport;
    char identifier[1024];
    char name[256], error[512];
    MidiPacket midi[maxMidi];
    float audio[2][maxFrames];
    int32_t programRequest, programCount, programIndex, programResult;
    // Name pages are filled by the worker and published before releasing
    // programRequest; the host never reads an in-flight page.
    int32_t namePageStart, namePageCount, namePageResult, nameReserved;
    char programNames[programNamePageSize][programNameBytes];
    CurrentProgramName currentProgramName;
};
static_assert(sizeof(MidiPacket)==8);
static_assert(std::is_standard_layout_v<Shared>);
static_assert(std::is_trivially_copyable_v<Shared>);
static_assert(offsetof(Shared, transport)==64);
static_assert(offsetof(Shared, audio)==5984);
static_assert(offsetof(Shared, programRequest)==38752);
static_assert(offsetof(Shared, namePageStart)==38768);
static_assert(offsetof(Shared, programNames)==38784);
static_assert(offsetof(Shared, currentProgramName)==42880);
static_assert(sizeof(Shared)==43144);
}

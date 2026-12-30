#include "../ThirdParty/JuceVst2Compat/CompatPrelude.h"
namespace Vst2 {
#include <pluginterfaces/vst2.x/aeffect.h>
#include <pluginterfaces/vst2.x/aeffectx.h>
}
using namespace Vst2;
static_assert(audioMasterProcessEvents == 8 && audioMasterTempoAt == 10);
static_assert(effProcessEvents == 25 && effSetProcessPrecision == 77);
static_assert(kVstMidiType == 1 && kVstSysExType == 6);
static_assert(kVstTransportPlaying == 2 && kVstTempoValid == 1024);
static_assert(kSpeakerArr51 == 15 && kSpeakerLfe2 == 19);
static_assert(::std::is_same_v<decltype(AEffect::dispatcher), audioMasterCallback>);
static VstIntPtr VSTCALLBACK echo(AEffect*, VstInt32 opcode, VstInt32, VstIntPtr value, void*, float) {
    return opcode == audioMasterGetTime ? value : 0;
}
int main() {
    AEffect effect{};
    effect.dispatcher = &echo;
    const VstIntPtr marker = static_cast<VstIntPtr>(sizeof(void*) == 8 ? 0x123456789LL : 0x7654321LL);
    if (effect.dispatcher(&effect, audioMasterGetTime, 0, marker, nullptr, 0.0f) != marker)
        return 1;
    VstEvents list{};
    VstMidiEvent note{};
    note.midiData[0] = static_cast<char>(0x90);
    list.numEvents = 1;
    list.events[0] = reinterpret_cast<VstEvent*>(&note);
    return list.numEvents == 1 && list.events[0] == reinterpret_cast<VstEvent*>(&note) ? 0 : 1;
}

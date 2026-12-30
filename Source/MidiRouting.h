#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cmath>
namespace tr {
using MidiSourceToken=uint32_t;
constexpr MidiSourceToken anyMidiSource=0;
constexpr std::size_t midiIngressCapacity=4096;
constexpr int rackFormatVersion=6;
constexpr bool supportedRackFormat(int version){return version>=2&&version<=rackFormatVersion;}
// Token zero is reserved for all devices; individual devices receive unique
// runtime tokens mapped to their exact JUCE identifiers by the host.
constexpr bool midiRouteMatches(MidiSourceToken selected,int channel,MidiSourceToken source,uint8_t status){
    return (selected==anyMidiSource||selected==source)
        && (status>=0xf0||channel==0||channel==(status&15)+1);
}
struct TimedMidi {
    double receivedMs=0;
    MidiSourceToken source=anyMidiSource;
    uint8_t size=0,data[3]{};
};
using MidiIngressBlock=std::array<TimedMidi,midiIngressCapacity>;
// All methods called under a short host-side MIDI lock. No allocation or
// interprocess-format changes; a full ingress queue is discarded with panic.
class MidiIngress {
public:
    bool push(const TimedMidi& event){
        if(overflow)return false;
        if(count==events.size()){overflow=true;return false;}
        events[count++]=event;return true;
    }
    std::size_t drain(MidiIngressBlock& out,bool& lost){
        lost=overflow;
        const auto n=lost?std::size_t(0):count;
        std::copy_n(events.begin(),n,out.begin());
        clear();return n;
    }
    void discardSource(MidiSourceToken source){
        if(source==anyMidiSource)return;
        std::size_t next=0;
        for(std::size_t i=0;i<count;++i)if(events[i].source!=source)events[next++]=events[i];
        count=next;
    }
    void clear(){count=0;overflow=false;}
private:
    MidiIngressBlock events{};
    std::size_t count=0;
    bool overflow=false;
};
// MIDI receipt is stamped on the same high-resolution clock as the audio
// callback. Map the previous block's arrivals into the next block, clamping
// late events to its start and very recent events to its last sample.
inline int midiReceiptFrame(double receivedMs,double blockStartMs,int frames,int sampleRate){
    if(frames<=1||sampleRate<=0||!std::isfinite(receivedMs)||!std::isfinite(blockStartMs))return 0;
    const double pos=frames+(receivedMs-blockStartMs)*sampleRate/1000.0;
    return (int)std::clamp(pos,0.0,(double)(frames-1));
}
}

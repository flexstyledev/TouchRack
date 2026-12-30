#include "../Source/MidiRouting.h"
#include <iostream>
int main(){
    using namespace tr;
    // Two controllers, two channels: all four independent route combinations.
    constexpr MidiSourceToken a=1,b=2;
    for(auto source:{a,b})for(int ch:{1,2}){
        auto note=(uint8_t)(0x90+ch-1);
        if(!midiRouteMatches(anyMidiSource,0,source,note))return 1;
        if(midiRouteMatches(anyMidiSource,1,source,note)!=(ch==1))return 2;
        if(midiRouteMatches(a,0,source,note)!=(source==a))return 3;
        if(midiRouteMatches(a,1,source,note)!=(source==a&&ch==1))return 4;
    }
    for(uint8_t status:{0x80,0x90,0xa0,0xb0,0xc0,0xd0,0xe0}){
        if(!midiRouteMatches(a,1,a,status)||midiRouteMatches(a,1,b,status))return 5;
        if(midiRouteMatches(a,2,a,status))return 6;
    }
    if(midiRouteMatches(a,0,anyMidiSource,0x90))return 7;
    if(!midiRouteMatches(a,16,a,0xf8)||midiRouteMatches(a,0,b,0xf8))return 8;
    MidiIngress ingress;
    MidiIngressBlock block{};
    bool lost=false;
    ingress.push({100.0,a,3,{0x90,60,100}});
    ingress.push({100.1,b,3,{0x91,62,100}});
    ingress.push({100.2,a,3,{0x80,60,0}});
    if(ingress.drain(block,lost)!=3||lost||block[0].source!=a||block[1].source!=b||block[2].data[0]!=0x80)return 9;
    if(ingress.drain(block,lost)!=0||lost)return 10;
    ingress.push({100.0,a,3,{0x90,60,100}});
    ingress.push({100.1,b,3,{0x91,62,100}});
    ingress.discardSource(a);
    if(ingress.drain(block,lost)!=1||lost||block[0].source!=b)return 11;
    for(std::size_t i=0;i<midiIngressCapacity;++i)
        if(!ingress.push({100.0,a,3,{0x90,60,100}}))return 12;
    if(ingress.push({100.1,b,3,{0x80,62,0}})||ingress.drain(block,lost)!=0||!lost)return 13;
    if(!ingress.push({101.0,b,3,{0x90,60,100}})||ingress.drain(block,lost)!=1||lost)return 14;
    if(midiReceiptFrame(90,100,480,48000)!=0||midiReceiptFrame(95,100,480,48000)!=240
       ||midiReceiptFrame(100,100,480,48000)!=479||midiReceiptFrame(101,100,480,48000)!=479)return 15;
    if(!supportedRackFormat(2)||!supportedRackFormat(3)||!supportedRackFormat(4)||!supportedRackFormat(5)||!supportedRackFormat(6)||supportedRackFormat(1)||supportedRackFormat(7))return 16;
    std::cout<<"MIDI source/channel combinations, message families, queue, disconnect and timing tests passed\n";
}

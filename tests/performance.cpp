#include "../Source/Performance.h"
#include "../Source/Protocol.h"
#include "TestChecks.h"
#include <cmath>
#include <iostream>
int main(){
    tr::Clock c;
    c.setMode(false,120,true);
    c.advance(24000,48000);
    TR_TEST_CHECK(std::abs(c.position.ppq-1)<1e-10);
    TR_TEST_CHECK(c.position.samples==24000 && c.position.playing==1);
    c.setMode(false,90,false);
    c.advance(48000,48000);
    TR_TEST_CHECK(c.position.samples==24000 && c.position.ppq==1);
    c.reset();
    TR_TEST_CHECK(!c.position.playing&&c.position.ppq==0);
    c.setMode(true,120,false);
    auto base=c.timeline;
    c.event(0xfa,base,0,48000);
    // 24 PPQN at 120 BPM: one tick every 1000 samples.
    for(int i=0;i<49;++i){
        if(i)c.advance(1000,48000);
        c.event(0xf8,base+i*1000,0,48000);
    }
    TR_TEST_CHECK(std::abs(c.position.bpm-120)<.01);
    TR_TEST_CHECK(std::abs(c.position.ppq-2)<1e-10);
    TR_TEST_CHECK(c.locked(48000));
    c.event(0xfc,c.timeline,0,48000);
    TR_TEST_CHECK(!c.position.playing);
    c.event(0xf2,c.timeline,12,48000);
    TR_TEST_CHECK(c.position.ppq==3);
    c.event(0xfb,c.timeline,0,48000);
    TR_TEST_CHECK(c.position.playing);
    c.advance(48001,48000);
    TR_TEST_CHECK(!c.locked(48000)&&!c.position.playing);
    TR_TEST_CHECK(tr::midiKey(1,0)==0&&tr::midiKey(16,127)==2047);
    TR_TEST_CHECK(tr::ccGain(0,1.5f)==0&&tr::ccGain(127,1.5f)==1.5f);
    TR_TEST_CHECK(sizeof(tr::Shared)==43144);
    std::cout<<"Transport, MIDI mapping, loss detection, and protocol tests passed\n";
}

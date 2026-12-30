#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace tr {
// Audio-thread-owned clock. Times are in samples, not wall-clock milliseconds.
struct alignas(8) Transport {
    double bpm=120, ppq=0;
    int64_t samples=0;
    int32_t playing=0, reserved=0;
};
static_assert(sizeof(Transport)==32);
struct Clock {
    Transport position;
    int64_t lastTick=-1, ticks=0, timeline=0;
    double tickPeriod=0;
    bool external=false;
    bool locked(double rate) const {return external&&lastTick>=0&&timeline-lastTick<rate; }
    void setMode(bool mode, double tempo, bool playing){
        if(mode!=external){lastTick=-1;tickPeriod=0;ticks=0;external=mode;position.playing=mode?0:playing;}
        if(!external){position.bpm=tempo;position.playing=playing;}
    }
    void event(uint8_t status,int64_t sample,int spp=0,double rate=48000){
        if(!external)return;
        if(status==0xfa){position.ppq=0;position.samples=0;ticks=0;lastTick=-1;position.playing=1;}
        else if(status==0xfb)position.playing=1;
        else if(status==0xfc)position.playing=0;
        else if(status==0xf2){ticks=(int64_t)spp*6;position.ppq=spp/4.0;position.samples=(int64_t)(position.ppq*rate*60/position.bpm);}
        else if(status==0xf8){
            if(lastTick>=0&&sample>lastTick){
                double dt=(double)(sample-lastTick), candidate=rate*60/(24*dt);
                if(candidate>=20&&candidate<=400){
                    tickPeriod=tickPeriod>0?tickPeriod*.85+dt*.15:dt;
                    position.bpm=rate*60/(24*tickPeriod);
                }
            }
            lastTick=sample;
            if(position.playing){position.ppq=ticks/24.0;++ticks;}
        }
    }
    void advance(int n,double rate){
        timeline+=n;
        if(position.playing){position.samples+=n;position.ppq+=n*position.bpm/(60*rate);}
        if(external&&lastTick>=0&&timeline-lastTick>=rate)position.playing=0;
    }
    void reset(){position.samples=0;position.ppq=0;position.playing=0;ticks=0;lastTick=-1;tickPeriod=0;}
};
constexpr int learnTargets=17; // master, 5 gains, 5 mutes, 5 solos, tempo
constexpr int midiKey(int channel,int cc){return (channel-1)*128+cc;}
inline float ccGain(int value,float max){return value/127.0f*max;}
}

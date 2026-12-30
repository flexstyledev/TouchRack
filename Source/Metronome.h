#pragma once
#include "Mixing.h"
#include <array>
#include <vector>
#include <cstdint>
namespace tr {
constexpr std::array<int,6> clickDivisions{{1,2,4,8,16,32}};
constexpr int clickSounds=1+(int)clickDivisions.size(); // downbeat + one per note division
inline bool validDivision(int n){return n==1||n==2||n==4||n==8||n==16||n==32;}
struct ClickMeter {
    int numerator=4,denominator=4,division=4;
    int barUnits() const {return numerator*32/denominator;}
    int stepUnits() const {return 32/division;}
    int soundIndex(bool downbeat) const {
        if(downbeat)return 0;
        for(int i=0;i<(int)clickDivisions.size();++i)if(clickDivisions[i]==division)return i+1;
        return 3;
    }
};
// Grid positions are in 32nd notes (8 units per quarter). Restart the
// subdivision at every bar, even for e.g. quarter clicks in 7/8.
inline int64_t nextClickUnit(double quarter,const ClickMeter& m){
    const auto unit=(int64_t)std::ceil(std::max(0.,quarter)*8.-1e-7);
    const int bar=m.barUnits(),step=m.stepUnits();
    const auto base=unit/bar*bar;
    const auto next=base+((unit-base+step-1)/step)*step;
    return std::min(next,base+bar);
}
inline int64_t advanceClickUnit(int64_t unit,const ClickMeter& m){
    const int bar=m.barUnits();
    return std::min(unit+m.stepUnits(),(unit/bar+1)*bar);
}
struct ClickSample {
    std::vector<float> left,right;
    double rate=48000;
    bool valid() const {return !left.empty()&&left.size()==right.size()&&rate>0;}
};
// Audio thread owns the phase and voices. Config/sample edits are made under
// the engine rack lock; the renderer neither allocates nor accesses files.
class Metronome {
public:
    ClickMeter meter;
    std::array<ClickSample,clickSounds> sounds;
    void reset(){active=false;phase=0;next=0;clearVoices();}
    void clearVoices(){for(auto& v:voices)v.sound=-1;}
    template<class Pulse>
    void render(float* l,float* r,int count,double sr,double bpm,bool enabled,
                bool follow,double ppq,Pulse&& pulse){
        if(!enabled||sr<=0||bpm<=0){reset();return;}
        const double step=bpm/(60.*sr);
        if(!active||follow!=following){
            phase=follow?std::max(0.,ppq):0.;
            next=nextClickUnit(phase,meter);
            clearVoices();active=true;following=follow;
        }
        if(follow)phase=std::max(0.,ppq);
        // Small forward MIDI-clock corrections can cross a beat: trigger it
        // at the first sample of this segment instead of swallowing it.
        // Explicit SPP/start resets are handled by the caller.
        if(next/8.<phase-1.)next=nextClickUnit(phase,meter);
        for(int i=0;i<count;++i){
            const double q=phase+i*step;
            if(q+step*.5>=next/8.){
                const bool accent=next%meter.barUnits()==0;
                const int divisionSound=meter.soundIndex(false);
                const int chosen=accent&&sounds[0].valid()?0:divisionSound;
                // Default downbeats are accented unless a custom division sample
                // was provided; the separate downbeat file always takes priority.
                startVoice(accent&&!sounds[chosen].valid()?0:chosen);
                pulse(accent,i);
                next=advanceClickUnit(next,meter);
            }
            for(auto& v:voices){
                if(v.sound<0)continue;
                const auto& s=sounds[(size_t)v.sound];
                float a=0,b=0;
                if(s.valid()){
                    const auto j=(size_t)v.pos;
                    if(j>=s.left.size()){v.sound=-1;continue;}
                    const auto k=std::min(j+1,s.left.size()-1);
                    const float f=(float)(v.pos-j);
                    a=s.left[j]+(s.left[k]-s.left[j])*f;
                    b=s.right[j]+(s.right[k]-s.right[j])*f;
                    v.pos+=s.rate/sr;
                }else{
                    const double t=v.pos;
                    if(t>=.035){v.sound=-1;continue;}
                    const double frequency=v.sound==0?1900.:1250.;
                    a=b=(float)(.65*std::sin(6.283185307179586*frequency*t)
                        *std::min(1.,t*15000.)*std::exp(-t*170.));
                    v.pos+=1./sr;
                }
                l[i]+=cleanSample(a);r[i]+=cleanSample(b);
            }
        }
        phase+=count*step;
    }
private:
    struct Voice{int sound=-1;double pos=0;};
    std::array<Voice,24> voices{};
    size_t victim=0;
    bool active=false,following=false;
    double phase=0;
    int64_t next=0;
    void startVoice(int sound){
        for(auto& v:voices)if(v.sound<0){v={sound,0};return;}
        voices[victim]={sound,0};victim=(victim+1)%voices.size();
    }
};
}

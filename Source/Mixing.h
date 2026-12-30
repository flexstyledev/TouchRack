#pragma once
#include <algorithm>
#include <cmath>
namespace tr {
inline float cleanSample(float v) noexcept {return std::isfinite(v)?v:0.f;}
inline bool laneAudible(bool mute,bool solo,bool anySolo,bool instrumentAvailable) noexcept {
    return instrumentAvailable&&!mute&&(!anySolo||solo);
}
// Linear stereo balance: centre is unity on both channels, extremes
// attenuate only the opposite side (no crossfeed or centre gain boost).
inline float balanceLeft(float pan) noexcept {return 1.f-std::max(0.f,std::clamp(cleanSample(pan),-1.f,1.f));}
inline float balanceRight(float pan) noexcept {return 1.f+std::min(0.f,std::clamp(cleanSample(pan),-1.f,1.f));}
// Add a lane at its own gain, retaining floating-point headroom before the master effects.
inline float sumLane(float* left,float* right,const float* inL,const float* inR,int count,float gain,bool audible,float pan=0.f) noexcept {
    float peak=0;
    const float gl=gain*balanceLeft(pan),gr=gain*balanceRight(pan);
    if(audible)for(int i=0;i<count;++i){
        const float l=cleanSample(inL[i]*gl),r=cleanSample(inR[i]*gr);
        left[i]=cleanSample(left[i]+l);right[i]=cleanSample(right[i]+r);
        peak=std::max(peak,std::max(std::abs(l),std::abs(r)));
    }
    return peak;
}
// Apply a serial master chain to the summed bus; a skipped insert leaves it unchanged.
// A callback is used so the same ordering/bypass logic is testable without a VST worker.
template<class Process>
inline void runMasterChain(float* left,float* right,int count,int inserts,bool bypass,Process&& process){
    if(bypass)return;
    for(int j=1;j<=inserts;++j){
        process(j,left,right);
        for(int i=0;i<count;++i){left[i]=cleanSample(left[i]);right[i]=cleanSample(right[i]);}
    }
}
}

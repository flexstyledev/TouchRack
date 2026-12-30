#pragma once
#include "Mixing.h"
#include <vector>
#include <iterator>
#include <limits>
namespace tr {
constexpr int masterOutputRoute=-1;
// Physical output numbering is zero-based internally. A stereo pair must
// start on an even channel (1-2, 3-4, ... in the UI).
constexpr bool validOutputRoute(int first) noexcept {
    return first==masterOutputRoute||(first>=0&&first%2==0&&first<=std::numeric_limits<int>::max()-2);
}
// Find a complete enabled physical pair in the compact channel order.
// Never substitute a different pair when one half is not enabled.
inline int stereoPairIndex(const std::vector<int>& active,int first) noexcept {
    if(first<0||!validOutputRoute(first))return -1;
    auto it=std::lower_bound(active.begin(),active.end(),first);
    if(it==active.end()||*it!=first||std::next(it)==active.end()||*std::next(it)!=first+1)return -1;
    return (int)(it-active.begin());
}
inline int firstStereoPair(const std::vector<int>& active) noexcept {
    for(int physical:active)if(stereoPairIndex(active,physical)>=0)return physical;
    return masterOutputRoute;
}
// A master selection of -1 is automatic (first complete pair). Manual
// assignments are device-bound; unavailable selections must not fall back.
inline int resolveMasterPair(const std::vector<int>& active,int selectedFirst,bool sameDevice) noexcept {
    if(selectedFirst==masterOutputRoute)return firstStereoPair(active);
    return sameDevice&&stereoPairIndex(active,selectedFirst)>=0?selectedFirst:masterOutputRoute;
}
// Backends can supply only active channels or physical-indexed channels
// with holes. Resolve both layouts, rejecting inconsistent counts instead
// of playing a lane onto an unintended output.
inline int callbackPairIndex(const std::vector<int>& active,int first,int channels) noexcept {
    const int compact=stereoPairIndex(active,first);
    if(compact<0)return -1;
    if(channels==(int)active.size())return compact;
    if(channels>active.back())return first;
    return -1;
}
// The master exclusively owns its physical output pair. A stale direct
// assignment must remain silent, even after a device change or rack recall.
inline int laneOutputPairIndex(const std::vector<int>& active,int masterFirst,int selectedFirst,
                               int callbackChannels=-1) noexcept {
    if(selectedFirst!=masterOutputRoute&&selectedFirst==masterFirst)return -1;
    const int first=selectedFirst==masterOutputRoute?masterFirst:selectedFirst;
    return callbackChannels<0?stereoPairIndex(active,first):callbackPairIndex(active,first,callbackChannels);
}
inline bool hasStereoBuffers(float* const* out,int channels,int index) noexcept {
    return index>=0&&index<channels-1&&out[index]&&out[index+1];
}
// Direct tracks and the master bus add into device buffers without clipping.
// Several direct lanes may share a non-master pair; master uses the same summing rule.
inline float mixStereoOutput(float* const* out,int channels,int index,const float* left,
                             const float* right,int frames,float gain,bool audible=true,float pan=0.f) noexcept {
    if(!hasStereoBuffers(out,channels,index))return 0.f;
    return sumLane(out[index],out[index+1],left,right,frames,gain,audible,pan);
}
// Exclusive route: the direct destination is never also summed into master.
inline float mixRoutedLane(int route,float* masterL,float* masterR,float* const* out,int channels,int directIndex,
                          const float* inL,const float* inR,int frames,float gain,bool audible,float pan=0.f) noexcept {
    if(route==masterOutputRoute)return sumLane(masterL,masterR,inL,inR,frames,gain,audible,pan);
    return mixStereoOutput(out,channels,directIndex,inL,inR,frames,gain,audible,pan);
}
// Exactly one final clip, and a safety mute that silences every device output.
inline void finishDeviceOutputs(float* const* out,int channels,int frames,bool mute) noexcept {
    for(int c=0;c<channels;++c)if(out[c]){
        if(mute)std::fill_n(out[c],frames,0.f);
        else for(int i=0;i<frames;++i)out[c][i]=std::clamp(cleanSample(out[c][i]),-1.f,1.f);
    }
}
}

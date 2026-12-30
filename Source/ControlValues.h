#pragma once
#include <algorithm>
#include <cmath>
#include <string_view>
namespace tr {
constexpr double maxVolumeGain=1.10;
constexpr float defaultVolumeGain=0.90f;
// Keep the real audio callback load (including overloads) for the tooltip;
// only the painted fill is bounded by the 0-100% meter scale.
inline double cpuUsagePercent(double value){
    return std::isfinite(value)?std::max(0.0,value):0.0;
}
constexpr double cpuWarningThreshold=90.0;
inline bool cpuMeterWarning(double value){
    return cpuUsagePercent(value)>=cpuWarningThreshold;
}
inline double cpuMeterFraction(double value){
    return std::min(1.0,cpuUsagePercent(value)/100.0);
}
constexpr double minTempo=40.0,maxTempo=240.0;
// The text field is separate from the integer-step slider. Parse decimals
// without depending on the Windows locale or accepting partial invalid input.
inline bool parseTempo(std::string_view text,double& result){
    double integer=0,fraction=0,place=.1;
    bool dot=false,digit=false;
    if(text.empty()||text.size()>12)return false;
    for(char c:text){
        if(c=='.'&&!dot){dot=true;continue;}
        if(c<'0'||c>'9')return false;
        digit=true;
        if(dot){fraction+=(c-'0')*place;place*=.1;}
        else integer=integer*10+(c-'0');
    }
    if(!digit)return false;
    result=std::clamp(integer+fraction,minTempo,maxTempo);
    return true;
}
inline double wholeTempo(double v){
    return std::round(std::clamp(v,minTempo,maxTempo));
}
// Only the tap path can opt into rounding. Invalid gaps (first tap,
// long pause, double tap) do not change the current tempo.
inline bool tappedTempo(double elapsedMs,bool roundTap,double& result){
    if(!std::isfinite(elapsedMs)||elapsedMs<250.0||elapsedMs>1500.0)return false;
    const double bpm=60000.0/elapsedMs;
    result=roundTap?wholeTempo(bpm):std::clamp(bpm,minTempo,maxTempo);
    return true;
}
}

#pragma once
#include <algorithm>
namespace tr {
// Fixed header meter footprint in logical pixels, independent of CPU load.
constexpr int cpuMeterWidth=174;
constexpr int headerOptionsWidth=126;
constexpr int headerPanicWidth=154;
constexpr int tempoPanelInset=6;
constexpr int tempoReadoutWidth=94;
constexpr int presetPanelInset=5;
constexpr int presetHeadingWidth=90;
constexpr int rackPresetCount=10;
constexpr int masterTitleWidth=84;
constexpr int masterOutputWidth=106;
// Keep the master fader's original responsive width; dedicate a separate
// full-height touchscreen pad from the remaining master FX strip.
constexpr int masterMuteWidth=128;
constexpr int lanePanWidth=48;
constexpr int clickVolumeWidth=112;
constexpr int midiRouteWidth=94;
constexpr int outputRouteWidth=88;
// Remaining horizontal space after lane number, MIDI and mute/solo.
// Give the volume control its own long, responsive strip without reducing
// either of the full-height mute/solo pads.
struct LiveLaneWidths {
    int instrument, prev, picker, next, fx, fader;
};
constexpr LiveLaneWidths liveLaneWidths(int available){
    const int total=std::max(0,available);
    const int fader=std::min(720,total*36/100);
    const int controls=total-fader;
    const int step=std::min(148,controls*15/100);
    const int picker=std::min(180,controls*20/100);
    const int fx=std::min(180,controls*18/100);
    const int instrument=controls-2*step-picker-fx;
    // Transfer width from the instrument only. Keep every patch/FX pad
    // and both full-height mute/solo pads unchanged at each window size.
    const int transfer=std::min({160,instrument*18/100,std::max(0,instrument-90)});
    return {instrument-transfer,step,picker,step,fx,fader+transfer};
}
constexpr int liveMasterFaderWidth(int available){
    return std::min(900,std::max(0,available)*58/100);
}
}

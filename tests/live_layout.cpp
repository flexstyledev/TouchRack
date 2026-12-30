#include "../Source/LiveLayout.h"
#include <array>
int main(){
    // Same deductions as RackView::resized before the flexible lane section.
    for(int width: std::array<int,6>{960,1000,1280,1600,1920,3840}){
        // Header deductions: logo, Options/Panic, and status padding. The
        // meter stays fixed while the adjacent stats have room to grow.
        const int status=width-40-195-tr::headerPanicWidth-tr::headerOptionsWidth-10;
        if(tr::cpuMeterWidth!=174||status-tr::cpuMeterWidth-8<150)return 6;
        // New dedicated header panels: stacked label/value keep the tempo
        // throw long; ten preset buttons remain useful at narrow widths.
        const int tempoWidth=width-40-88-88-116-62-125-tr::clickVolumeWidth-4-2*tr::tempoPanelInset-tr::tempoReadoutWidth-6;
        const int presetWidth=(width-40-102-102-4-2*tr::presetPanelInset-tr::presetHeadingWidth)/tr::rackPresetCount-6;
        if(tempoWidth<188||tr::headerOptionsWidth<120||tr::headerPanicWidth<150||presetWidth<50||tr::rackPresetCount!=10)return 8;
        const int actions=std::clamp(width/6,158,212);
        const int available=width-40-10-38-tr::midiRouteWidth-tr::outputRouteWidth-actions-10;
        const int flexible=available-tr::lanePanWidth;
        const auto a=tr::liveLaneWidths(flexible);
        if(a.instrument+a.prev+a.picker+a.next+a.fx+a.fader+tr::lanePanWidth!=available)return 1;
        if(a.prev!=a.next||a.instrument<90||a.prev<43||a.picker<58||a.fx<51)return 2;
        // Compared to 1.2.0, all reclaimed instrument width belongs to the
        // fader; the touch targets for FX, patch navigation and mute/solo
        // have not been reduced.
        const int previousFader=std::min(720,flexible*36/100);
        const int previousControls=flexible-previousFader;
        const int previousStep=std::min(148,previousControls*15/100);
        const int previousPicker=std::min(180,previousControls*20/100);
        const int previousFx=std::min(180,previousControls*18/100);
        const int previousInstrument=previousControls-2*previousStep-previousPicker-previousFx;
        if(a.fader<=previousFader||a.instrument>=previousInstrument||
           a.fader-previousFader!=previousInstrument-a.instrument||
           a.prev!=previousStep||a.picker!=previousPicker||a.fx!=previousFx)return 9;
        const int oldFader=std::clamp(width/10,104,140);
        if(a.fader<1.45*oldFader)return 3;
        const int masterAvailable=width-40-20-tr::masterTitleWidth-tr::masterOutputWidth;
        const int master=tr::liveMasterFaderWidth(masterAvailable);
        if(master<2*std::clamp(width/7,132,180)||masterAvailable-master-tr::masterMuteWidth<160)return 4;
    }
    if(tr::masterMuteWidth!=128)return 7;
    const auto empty=tr::liveLaneWidths(-5);
    if(empty.instrument||empty.prev||empty.picker||empty.next||empty.fx||empty.fader)return 5;
    return 0;
}

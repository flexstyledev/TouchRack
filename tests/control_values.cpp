#include "../Source/ControlValues.h"
#include "../Source/Performance.h"
#include "../Source/Programs.h"
#include <cmath>
#include <set>
#include <limits>
int main(){
    using namespace tr;
    double v=0;
    if(!parseTempo("123.456",v)||std::abs(v-123.456)>1e-9)return 1;
    if(wholeTempo(v)!=123||wholeTempo(123.5)!=124)return 2;
    if(!parseTempo("300.5",v)||v!=240||!parseTempo("20",v)||v!=40)return 3;
    if(parseTempo(".",v)||parseTempo("1.2.3",v)||parseTempo("120abc",v)||parseTempo("",v))return 4;
    if(std::abs(ccGain(127,(float)maxVolumeGain)-1.1f)>1e-6f||ccGain(0,(float)maxVolumeGain)!=0.f)return 5;
    std::set<int> pages{0,16,32};
    auto cached=[&](int page){return pages.count(page)!=0;};
    if(missingVisibleProgramPage(128,15,21,cached)!=-1)return 6;
    if(missingVisibleProgramPage(128,47,55,cached)!=48)return 7;
    if(missingVisibleProgramPage(128,120,127,cached)!=112)return 8;
    if(missingVisibleProgramPage(1000,990,999,cached)!=976)return 9;
    if(missingVisibleProgramPage(0,0,0,cached)!=-1)return 10;
    if(cpuUsagePercent(126.5)!=126.5||cpuMeterFraction(126.5)!=1.0)return 11;
    if(cpuMeterFraction(0)!=0.0||cpuMeterFraction(50)!=0.5||cpuMeterFraction(100)!=1.0)return 12;
    if(cpuUsagePercent(-5)!=0.0||cpuMeterFraction(-5)!=0.0)return 13;
    if(cpuMeterFraction(std::numeric_limits<double>::quiet_NaN())!=0.0||
       cpuMeterFraction(std::numeric_limits<double>::infinity())!=0.0)return 14;
    if(cpuMeterWarning(89.999)||!cpuMeterWarning(90.0)||!cpuMeterWarning(100.0)||
       !cpuMeterWarning(125.0)||cpuMeterWarning(0.0))return 15;
    if(std::abs(defaultVolumeGain-.9)>1e-6||defaultVolumeGain>maxVolumeGain)return 16;
    v=123.0;
    if(tappedTempo(0,false,v)||tappedTempo(1500.01,true,v)||v!=123.0)return 17;
    if(!tappedTempo(480.5,false,v)||std::abs(v-60000.0/480.5)>1e-9)return 18;
    if(!tappedTempo(480.5,true,v)||v!=125)return 19;
    if(!tappedTempo(960,true,v)||v!=63)return 20;
    if(!tappedTempo(250,true,v)||v!=240||!tappedTempo(1500,false,v)||v!=40)return 21;
    if(tappedTempo(std::numeric_limits<double>::quiet_NaN(),true,v))return 22;
    return 0;
}

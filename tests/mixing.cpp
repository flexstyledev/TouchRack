#include "../Source/AudioRouting.h"
#include "TestChecks.h"
#include <cmath>
#include <limits>
#include <iostream>
int main(){
    using namespace tr;
    TR_TEST_CHECK(laneAudible(false,false,false,true));
    TR_TEST_CHECK(!laneAudible(true,true,true,true));
    TR_TEST_CHECK(!laneAudible(false,false,true,true));
    TR_TEST_CHECK(laneAudible(false,true,true,true));
    TR_TEST_CHECK(!laneAudible(false,true,true,false));

    float l[2]{},r[2]{};
    const float aL[2]{.8f,.6f},aR[2]{.5f,-.4f};
    const float bL[2]{.8f,.2f},bR[2]{.8f,.2f};
    TR_TEST_CHECK(std::abs(sumLane(l,r,aL,aR,2,1.f,true)-.8f)<1e-6f);
    TR_TEST_CHECK(std::abs(sumLane(l,r,bL,bR,2,1.f,true)-.8f)<1e-6f);
    TR_TEST_CHECK(sumLane(l,r,bL,bR,2,1.f,false)==0);
    // The master receives the full sum, not clipped by individual tracks or master output gain.
    TR_TEST_CHECK(std::abs(l[0]-1.6f)<1e-6f && std::abs(r[0]-1.3f)<1e-6f);
    int stages=0;
    runMasterChain(l,r,2,4,false,[&](int j,float* left,float* right){
        TR_TEST_CHECK(j==++stages);
        if(j==1)for(int i=0;i<2;++i){left[i]*=.5f;right[i]*=.5f;}
        if(j==3)for(int i=0;i<2;++i){left[i]+=.1f;right[i]+=.1f;}
    });
    TR_TEST_CHECK(stages==4&&std::abs(l[0]-.9f)<1e-6f&&std::abs(r[0]-.75f)<1e-6f);
    // Bypass all master inserts, preserve the current buffer.
    runMasterChain(l,r,2,4,true,[&](int,float*,float*){TR_TEST_CHECK(false);});
    float outL[2]{},outR[2]{};float* out[]{outL,outR};
    float peak=mixStereoOutput(out,2,0,l,r,2,.5f);
    finishDeviceOutputs(out,2,2,false);
    TR_TEST_CHECK(std::abs(outL[0]-.45f)<1e-6f&&std::abs(outR[0]-.375f)<1e-6f);
    TR_TEST_CHECK(std::abs(peak-.45f)<1e-6f);

    float hotL[2]{2.f,std::numeric_limits<float>::quiet_NaN()},hotR[2]{-1.5f,.25f};
    runMasterChain(hotL,hotR,2,4,false,[](int,float*,float*){});
    std::fill_n(outL,2,0.f);std::fill_n(outR,2,0.f);
    peak=mixStereoOutput(out,2,0,hotL,hotR,2,1.f);
    finishDeviceOutputs(out,2,2,false);
    TR_TEST_CHECK(peak==2.f&&outL[0]==1.f&&outR[0]==-1.f&&outL[1]==0.f&&outR[1]==.25f);
    float mono[2]{};float* monoOut[]{mono};
    peak=mixStereoOutput(monoOut,1,0,hotL,hotR,2,1.f);
    if(peak!=0||mono[0]!=0||mono[1]!=0)return 5;
    // Master mute gates the final device output, including mono, stereo
    // and extra channels, without modifying the processed master bus.
    const float testL[2]{.6f,.2f},testR[2]{.4f,-.1f},gain=.5f;
    const float originalL=testL[0],originalR=testR[0];
    float extra[2]{.5f,-.5f};
    float* allOut[]{outL,outR,extra,nullptr};
    mixStereoOutput(allOut,4,0,testL,testR,2,gain);
    finishDeviceOutputs(allOut,4,2,true);
    if(outL[0]!=0.f||outL[1]!=0.f||outR[0]!=0.f||outR[1]!=0.f||extra[0]!=0.f||extra[1]!=0.f)return 1;
    if(testL[0]!=originalL||testR[0]!=originalR)return 2;
    finishDeviceOutputs(monoOut,1,2,true);
    if(mono[0]!=0.f||mono[1]!=0.f)return 3;
    peak=mixStereoOutput(out,2,0,testL,testR,2,gain);
    finishDeviceOutputs(out,2,2,false);
    if(std::abs(outL[0]-originalL*gain)>1e-6f||std::abs(outR[0]-originalR*gain)>1e-6f||
       std::abs(peak-std::max(std::abs(originalL*gain),std::abs(originalR*gain)))>1e-6f)return 4;
    std::cout<<"Master routing, serial FX, bypass, mute/solo, global master mute, post-FX gain and output clipping tests passed\n";
}

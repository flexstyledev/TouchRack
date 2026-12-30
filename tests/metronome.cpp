#include "../Source/Metronome.h"
#include "../Source/AudioRouting.h"
#include <iostream>
#include "TestChecks.h"

int main(){
    using namespace tr;
    const double sr=48000;
    Metronome click;
    TR_TEST_CHECK(nextClickUnit(0,click.meter)==0);
    TR_TEST_CHECK(nextClickUnit(.01,click.meter)==8);
    click.meter={7,8,4};
    TR_TEST_CHECK(advanceClickUnit(24,click.meter)==28);
    TR_TEST_CHECK(nextClickUnit(3.1,click.meter)==28);
    click.meter={4,4,8};
    std::vector<int> frames,accents;
    int offset=0;
    // Deliberately awkward block size: no lost or duplicate boundary ticks.
    for(int i=0;i<400;++i){
        float l[257]{},r[257]{};
        click.render(l,r,257,sr,120,true,false,0,[&](bool a,int frame){
            frames.push_back(offset+frame);if(a)accents.push_back(offset+frame);
        });
        offset+=257;
    }
    TR_TEST_CHECK(frames.size()==9);
    for(size_t i=0;i<frames.size();++i)TR_TEST_CHECK(std::abs(frames[i]-(int)i*12000)<=1);
    TR_TEST_CHECK(accents.size()==2&&accents[0]==0&&std::abs(accents[1]-96000)<=1);
    // Fractional tempo with different sample rate: long-running drift <1 sample.
    click.reset();click.meter={7,8,16};frames.clear();offset=0;
    for(int i=0;i<1200;++i){
        float l[193]{},r[193]{};
        click.render(l,r,193,44100,123.45,true,false,0,[&](bool,int f){frames.push_back(offset+f);});
        offset+=193;
    }
    const double distance=44100.*60./123.45/4.;
    for(size_t i=0;i<frames.size();++i)TR_TEST_CHECK(std::abs(frames[i]-i*distance)<=1);
    // Custom WAV data uses its native sample rate, preserves stereo and
    // triggers the selected division or independent downbeat sound.
    click.reset();click.meter={4,4,4};
    click.sounds[0]={{.8f,.4f},{.2f,.1f},24000};
    click.sounds[3]={{.1f,.2f},{.3f,.4f},48000};
    float l[5]{},r[5]{};
    click.render(l,r,5,sr,120,true,true,0,[](bool a,int f){TR_TEST_CHECK(a&&f==0);});
    TR_TEST_CHECK(std::abs(l[0]-.8f)<1e-6f&&std::abs(r[0]-.2f)<1e-6f);
    TR_TEST_CHECK(std::abs(l[1]-.6f)<1e-6f&&std::abs(r[1]-.15f)<1e-6f);
    click.reset();std::fill_n(l,5,0.0f);std::fill_n(r,5,0.0f);
    click.render(l,r,5,sr,120,true,true,1,[](bool a,int f){TR_TEST_CHECK(!a&&f==0);});
    TR_TEST_CHECK(l[0]==.1f&&r[0]==.3f);
    click.render(l,r,5,sr,120,false,true,1,[](bool,int){TR_TEST_CHECK(false);});
    // Stereo lane balance also applies to both master and direct routing.
    float ml[5]{},mr[5]{};
    float laneA[5]{1,1,1,1,1},laneB[5]{.5f,.5f,.5f,.5f,.5f};
    mixRoutedLane(masterOutputRoute,ml,mr,nullptr,0,-1,laneA,laneB,5,.5f,true,-1);
    TR_TEST_CHECK(ml[0]==.5f&&mr[0]==0);
    // Hard pan and shared output: metronome uses physical mapping instead
    // of the direct-lane reservation, then the existing safety mute.
    std::vector<int> active{0,1,4,5};
    float physical[4][5]{};float* out[]{physical[0],physical[1],physical[2],physical[3]};
    TR_TEST_CHECK(laneOutputPairIndex(active,0,0,4)==-1);
    TR_TEST_CHECK(callbackPairIndex(active,0,4)==0);
    mixStereoOutput(out,4,0,l,r,5,1,true,-1);
    TR_TEST_CHECK(physical[0][0]==.1f&&physical[1][0]==0);
    mixStereoOutput(out,4,2,l,r,5,1,true,1);
    TR_TEST_CHECK(physical[2][0]==0&&physical[3][0]==.3f);
    finishDeviceOutputs(out,4,5,true);
    for(auto& ch:physical)for(float v:ch)TR_TEST_CHECK(v==0);
    TR_TEST_CHECK(balanceLeft(0)==1&&balanceRight(0)==1&&balanceLeft(.5f)==.5f&&balanceRight(-.5f)==.5f);
    std::cout<<"Click grid, accents, fractional tempo, sample interpolation, stereo balance and shared outputs passed\n";
}

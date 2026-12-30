#include "../Source/AudioRouting.h"
#include <iostream>
#include <limits>
int main(){
    using namespace tr;
    // Sparse enabled physical channels are compacted into the callback.
    const std::vector<int> active{0,1,3,4,5,8,9};
    if(stereoPairIndex(active,0)!=0||stereoPairIndex(active,2)!=-1||
       stereoPairIndex(active,4)!=3||stereoPairIndex(active,8)!=5||
       stereoPairIndex(active,3)!=-1||stereoPairIndex(active,-1)!=-1)return 1;
    if(firstStereoPair({1,2,4,5})!=4||firstStereoPair({1,2,5})!=-1||
       firstStereoPair({})!=-1||!validOutputRoute(-1)||validOutputRoute(-2)||validOutputRoute(3))return 2;
    if(callbackPairIndex(active,4,7)!=3||callbackPairIndex(active,4,10)!=4||
       callbackPairIndex(active,4,8)!=-1||callbackPairIndex(active,2,10)!=-1||
       callbackPairIndex(active,8,10)!=8||validOutputRoute(std::numeric_limits<int>::max()-1))return 9;
    // Master takes the first complete enabled pair. Reject direct use
    // of it in the menu/engine, including when outputs change or a saved
    // previously-valid route becomes the master pair.
    if(laneOutputPairIndex(active,0,0)!=-1||laneOutputPairIndex(active,0,0,7)!=-1||
       laneOutputPairIndex(active,0,0,10)!=-1||
       laneOutputPairIndex(active,0,masterOutputRoute,7)!=0||
       laneOutputPairIndex(active,0,4,7)!=3||
       laneOutputPairIndex({4,5,8,9},4,4,4)!=-1||
       laneOutputPairIndex({4,5,8,9},4,masterOutputRoute,4)!=0||
       laneOutputPairIndex({4,5,8,9},4,8,4)!=2||
       laneOutputPairIndex({4,5,8,9},4,8,10)!=8)return 12;
    // Explicit master routes do not fall back on device changes or partial
    // pairs. Auto continues to follow the first enabled complete pair.
    if(resolveMasterPair(active,masterOutputRoute,false)!=0||
       resolveMasterPair(active,4,true)!=4||
       resolveMasterPair(active,4,false)!=masterOutputRoute||
       resolveMasterPair(active,2,true)!=masterOutputRoute||
       resolveMasterPair({0,1,4},4,true)!=masterOutputRoute||
       resolveMasterPair({4,5},masterOutputRoute,true)!=4||
       resolveMasterPair({},masterOutputRoute,true)!=masterOutputRoute)return 14;
    const int selectedMaster=resolveMasterPair(active,4,true);
    if(laneOutputPairIndex(active,selectedMaster,0,7)!=0||
       laneOutputPairIndex(active,selectedMaster,4,7)!=-1||
       laneOutputPairIndex(active,selectedMaster,masterOutputRoute,7)!=3||
       laneOutputPairIndex(active,selectedMaster,masterOutputRoute,10)!=4)return 15;
    float masterL[2]{},masterR[2]{};
    float outputs[7][2]{};float* out[7]{};
    for(int i=0;i<7;++i)out[i]=outputs[i];
    float l[2]{.8f,-.6f},r[2]{.4f,.2f};
    // Two direct tracks share 5-6; no master FX or master gain.
    if(mixRoutedLane(4,masterL,masterR,out,7,3,l,r,2,1.f,true)!=.8f)return 3;
    mixRoutedLane(4,masterL,masterR,out,7,3,l,r,2,.5f,true);
    mixRoutedLane(2,masterL,masterR,out,7,-1,l,r,2,1.f,true);
    if(masterL[0]!=0||masterR[0]!=0)return 10;
    // An unavailable pair and muted lane cannot leak to another output.
    if(mixStereoOutput(out,7,-1,l,r,2,1.f)!=0||
       mixStereoOutput(out,7,5,l,r,2,1.f,false)!=0||
       mixStereoOutput(out,7,6,l,r,2,1.f)!=0)return 4;
    // One master track, with an insert and master bus gain.
    mixRoutedLane(masterOutputRoute,masterL,masterR,out,7,0,l,r,2,1.f,true);
    if(outputs[0][0]!=0||outputs[1][0]!=0)return 11;
    runMasterChain(masterL,masterR,2,1,false,[](int,float* a,float* b){
        for(int i=0;i<2;++i){a[i]*=.5f;b[i]*=.5f;}
    });
    mixStereoOutput(out,7,0,masterL,masterR,2,.5f);
    if(std::abs(outputs[0][0]-.2f)>1e-6f||std::abs(outputs[1][0]-.1f)>1e-6f||
       std::abs(outputs[3][0]-1.2f)>1e-6f||std::abs(outputs[4][0]-.6f)>1e-6f||
       outputs[2][0]!=0||outputs[5][0]!=0||outputs[6][0]!=0)return 5;
    // A stale direct lane targeting the master cannot produce any sound on it
    // or leak to any other pair, while sharing non-master pairs still sums.
    const float beforeMaster=masterL[0];
    if(mixRoutedLane(0,masterL,masterR,out,7,laneOutputPairIndex(active,0,0,7),l,r,2,2.f,true)!=0||
       masterL[0]!=beforeMaster||std::abs(outputs[0][0]-.2f)>1e-6f)return 13;
    finishDeviceOutputs(out,7,2,false);
    if(std::abs(outputs[0][0]-.2f)>1e-6f||outputs[3][0]!=1.f||std::abs(outputs[4][0]-.6f)>1e-6f)return 6;
    // Missing buffer on one side must not produce mono audio.
    out[6]=nullptr;
    if(mixStereoOutput(out,7,5,l,r,2,1.f)!=0||outputs[5][0]!=0)return 7;
    finishDeviceOutputs(out,7,2,true);
    for(auto& channel:outputs)for(float v:channel)if(v!=0)return 8;
    // Route a master mix to 5-6 while a direct track can use 1-2.
    out[6]=outputs[6];
    masterL[0]=masterL[1]=masterR[0]=masterR[1]=0;
    mixRoutedLane(masterOutputRoute,masterL,masterR,out,7,3,l,r,2,1.f,true);
    mixRoutedLane(0,masterL,masterR,out,7,laneOutputPairIndex(active,selectedMaster,0,7),l,r,2,.5f,true);
    mixRoutedLane(4,masterL,masterR,out,7,laneOutputPairIndex(active,selectedMaster,4,7),l,r,2,1.f,true);
    mixStereoOutput(out,7,callbackPairIndex(active,selectedMaster,7),masterL,masterR,2,.5f);
    if(std::abs(outputs[0][0]-.4f)>1e-6f||std::abs(outputs[3][0]-.4f)>1e-6f||
       std::abs(outputs[1][0]-.2f)>1e-6f||std::abs(outputs[4][0]-.2f)>1e-6f)return 16;
    std::cout<<"Stereo pairs, master selection and reservation, sparse mapping, direct summing, clip and safety mute tests passed\n";
}

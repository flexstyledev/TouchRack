#include "../Source/PresetGesture.h"
#include <iostream>
int main(){
    using namespace tr;
    using A=PresetGestureAction;
    PresetGesture g;
    if(g.begin(false)!=A::none||g.release(true)!=A::recall||g.release(true)!=A::none)return 1;
    if(g.begin(false)!=A::none||g.hold()!=A::menu||g.hold()!=A::none||g.release(true)!=A::none)return 2;
    if(g.begin(true)!=A::menu||g.hold()!=A::none||g.release(true)!=A::none)return 3;
    g.begin(false);
    if(g.move(presetDragThreshold+1,true)||g.hold()!=A::none||g.release(true)!=A::none)return 4;
    g.begin(false);
    if(g.move(2,false)||g.move(1,true)||g.release(true)!=A::none)return 5;
    g.begin(false);
    if(!g.move(3,true)||g.release(true)!=A::recall)return 6;
    g.begin(false);
    if(g.release(false)!=A::none||g.hold()!=A::none)return 7;
    g.begin(false);g.cancel();
    if(g.hold()!=A::none||g.release(true)!=A::none)return 8;
    if(presetHoldMilliseconds!=600)return 9;
    std::cout<<"Preset tap, hold, right-click, drag cancellation and release suppression passed\n";
}

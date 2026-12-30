#include "../Source/Architecture.h"
#include <string_view>
int main(){
    using namespace tr;
    if(!canHostPlugin(Bits::x64,Bits::x64)||!canHostPlugin(Bits::x64,Bits::x86))return 1;
    if(!canHostPlugin(Bits::x86,Bits::x86)||canHostPlugin(Bits::x86,Bits::x64))return 2;
    if(canHostPlugin(Bits::unknown,Bits::x86)||canHostPlugin(Bits::x64,Bits::unknown)||canHostPlugin(Bits::x86,Bits::unknown))return 3;
    if(!useCurrentWorker(Bits::x64,Bits::x64)||!useCurrentWorker(Bits::x86,Bits::x86)||useCurrentWorker(Bits::x64,Bits::x86))return 4;
    if(std::string_view(profileFolder(Bits::x64))!="TouchRack"||std::string_view(profileFolder(Bits::x86))!="TouchRack-x86")return 5;
    return 0;
}

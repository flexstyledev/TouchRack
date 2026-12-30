#pragma once
namespace tr {
enum class Bits { unknown, x86, x64 };
constexpr Bits hostBits(){return sizeof(void*)==8?Bits::x64:Bits::x86;}
// The x64 distribution has both worker executables; a standalone x86 host
// intentionally does not depend on an x64 sibling or a 64-bit OS.
constexpr bool canHostPlugin(Bits host,Bits plugin){
    return (host==Bits::x64&&(plugin==Bits::x64||plugin==Bits::x86))
        || (host==Bits::x86&&plugin==Bits::x86);
}
constexpr bool useCurrentWorker(Bits host,Bits plugin){
    return canHostPlugin(host,plugin)&&host==plugin;
}
constexpr const char* profileFolder(Bits host){
    return host==Bits::x86?"TouchRack-x86":"TouchRack";
}
}

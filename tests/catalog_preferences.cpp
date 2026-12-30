#include "../Source/CatalogPreferences.h"
#include <iostream>
#include <set>
int main(){
    using namespace tr;
    const auto key=catalogPluginKey("h:/vst/test.dll",32,"VST-Test-A");
    std::set<std::string> hidden{key};
    if(hidden.count(catalogPluginKey("h:/vst/test.dll",32,"VST-Test-A"))!=1 ||
       hidden.count(catalogPluginKey("h:/vst/test.dll",64,"VST-Test-A"))!=0 ||
       hidden.count(catalogPluginKey("h:/another/test.dll",32,"VST-Test-A"))!=0 ||
       hidden.count(catalogPluginKey("h:/vst/test.dll",32,"VST-Test-B"))!=0) return 1;
    for(bool type:{false,true}) for(bool search:{false,true})
        for(bool h:{false,true}) for(bool show:{false,true}){
            bool expected=type&&search&&(!h||show);
            if(catalogPluginVisible(type,search,h,show)!=expected)return 2;
        }
    hidden.erase(key);
    if(!hidden.empty())return 3;
    std::cout<<"Catalog preference identity and filter tests passed\n";
}

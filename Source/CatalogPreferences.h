#pragma once
#include <string>
namespace tr {
inline std::string catalogPluginKey(const std::string& normalizedPath,int bitness,const std::string& identifier){
    // Windows paths are normalized by the caller. Length prefix avoids collisions.
    return std::to_string(normalizedPath.size())+":"+normalizedPath+":"+std::to_string(bitness)+":"+identifier;
}
inline bool catalogPluginVisible(bool typeMatches,bool searchMatches,bool hidden,bool showHidden){
    return typeMatches&&searchMatches&&(!hidden||showHidden);
}
}

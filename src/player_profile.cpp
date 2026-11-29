// SPDX-License-Identifier: GPL-3.0-or-later
#include "player_profile.hpp"
#include <cstdint>
#include <stdexcept>
namespace bf {
std::string originalValidPlayerName(const std::string& input,const std::string& fallback) {
    std::string out;
    for(unsigned char c:input){if(!c)break;if(c!='"'&&c!='\\'&&c!='\r'&&c!='\n')out.push_back(char(c));}
    return out.empty()?fallback:out;
}
std::string originalProfilePlayerName(const std::optional<std::string>& file,const std::string& fallback) {
    if(!file)return {};
    const auto end=file->find('\0');const auto text=file->substr(0,end);
    size_t start=0;
    while(start<text.size()){
        const auto stop=text.find_first_of("\r\n",start);const auto line=text.substr(start,stop==std::string::npos?stop:stop-start);
        for(const auto* prefix:{"PlayerName=","game.setPlayerName "}){
            const std::string key=prefix;
            if(line.size()>key.size()&&line.compare(0,key.size(),key)==0)return originalValidPlayerName(line.substr(key.size()),fallback);
        }
        if(stop==std::string::npos)break;start=stop+1;
    }
    return originalValidPlayerName({},fallback);
}
std::string originalCreatedPlayerName(const std::string& name,int id,const std::function<bool(const std::string&)>& exists){
    const auto base=name.substr(0,23);if(!exists||!exists(base))return base;
    auto candidate=base+"_"+std::to_string(id);if(!exists(candidate))return candidate;
    for(int64_t suffix=0;suffix<=INT32_MAX;++suffix){candidate=base+"_"+std::to_string(suffix);if(!exists(candidate))return candidate;}
    throw std::runtime_error("Original player-name suffix space exhausted");
}
}

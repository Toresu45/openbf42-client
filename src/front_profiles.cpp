// SPDX-License-Identifier: GPL-3.0-or-later
#include "front_profiles.hpp"
#include "rfa.hpp"
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <string_view>
#include <sstream>

namespace bf {
namespace {
std::string storedNickname(const std::filesystem::path& path){
    std::ifstream file(path);
    for(std::string line;std::getline(file,line);){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        const auto split=line.find('=');
        if(split!=std::string::npos&&canonical(line.substr(0,split))=="playername")
            return line.substr(split+1);
    }
    return {};
}
}
std::string FrontProfiles::displayName(std::string name){
    std::replace(name.begin(),name.end(),'_',' ');return name;
}
std::string FrontProfiles::folderName(std::string name){
    std::replace(name.begin(),name.end(),' ','_');return name;
}
bool FrontProfiles::validName(const std::string& name){
    if(name.empty())return false;
    // Profile::useProfile compares each std::string::find result with zero
    // using GT, including its original leading-character exception. The name
    // is a preference value only and never used to construct a native path.
    for(char c:std::string_view("/\\.*?\":<>|'!;")){
        const auto at=name.find(c);
        if(at!=std::string::npos&&at>0)return false;
    }
    return true;
}
size_t FrontProfiles::find(const std::string& name) const{
    const auto key=canonical(folderName(name));
    for(size_t i=0;i<rows.size();++i)if(canonical(folderName(rows[i].name))==key)return i;
    return rows.size();
}
size_t FrontProfiles::set(std::string name,std::string nickname){
    name=displayName(std::move(name));
    auto index=find(name);
    if(index==rows.size())rows.push_back({std::move(name),std::move(nickname)});
    else rows[index].nickname=std::move(nickname);
    return index;
}
FrontProfiles FrontProfiles::installed(const std::filesystem::path& mod){
    FrontProfiles profiles;
    const auto settings=mod/"Settings";
    const auto defaults=settings/"Profiles"/"Default"/"GeneralOptions.con";
    profiles.set("Custom",storedNickname(defaults));
    std::error_code ec;
    auto entries=std::filesystem::directory_iterator(settings/"Profiles",ec);
    std::vector<std::filesystem::path> folders;
    for(const auto& entry:entries)if(entry.is_directory(ec))folders.push_back(entry.path());
    std::sort(folders.begin(),folders.end());
    for(const auto& path:folders){
        auto id=path.filename().string();
        if(canonical(id)!="default")profiles.set(displayName(id),storedNickname(path/"GeneralOptions.con"));
    }
    std::ifstream installed(settings/"Profile.con");
    for(std::string line;std::getline(installed,line);){
        std::istringstream in(line);std::string command,name;
        if(in>>command&&canonical(command)=="game.setprofile"&&in>>std::quoted(name)){
            const auto index=profiles.find(displayName(name));
            if(index<profiles.rows.size())profiles.selected=index;
        }
    }
    return profiles;
}
}

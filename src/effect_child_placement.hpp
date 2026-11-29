// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "scene.hpp"
#include "template_child_transform.hpp"
#include <map>
namespace bf {
// Keep member ordinals intact while reading a bundle. A later setter can
// repair the affected axis group before the sound or particle graph uses it.
class EffectChildPlacementEdits {
    using Field=std::pair<size_t,bool>;
    std::map<Field,std::string> invalid;
    int selected=-1;
public:
    bool apply(const std::string& property,const std::string& arguments,std::vector<Placement>& children){
        if(property=="addtemplate"){
            children.push_back({canonical(arguments)});
            selected=int(children.size()-1);
            return true;
        }
        if(property=="setactivetemplate"){
            int index;
            std::istringstream stream(arguments);
            if(stream>>index&&index>=0&&size_t(index)<children.size())selected=index;
            return true;
        }
        if(property!="setposition"&&property!="setrotation")return false;
        const auto words=originalConsoleArguments(arguments);
        const auto member=originalTemplateChildMember(words,selected,children.size());
        if(!member)return true;
        auto& child=children[*member];
        const Field field{*member,property=="setposition"};
        try{
            const auto components=originalConsoleReusedFloatComponents<3>(words.front(),"effect child transform");
            auto& value=field.second?child.position:child.rotation;
            value={components[0],components[1],components[2]};
            invalid.erase(field);
        }catch(const std::runtime_error& error){
            invalid[field]=error.what();
        }
        return true;
    }
    void finish(const std::string& owner,std::vector<Placement>& children,std::vector<std::string>& issues){
        for(auto it=invalid.rbegin();it!=invalid.rend();){
            const size_t member=it->first.first;
            const auto name=children.at(member).name;
            while(it!=invalid.rend()&&it->first.first==member){
                issues.push_back(owner+" child "+std::to_string(member)+" ("+name+"): "+it->second);
                ++it;
            }
            children.erase(children.begin()+member);
        }
        invalid.clear();
    }
};
}

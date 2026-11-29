// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <map>
#include <set>
#include "ai_player_input.hpp"
#include <string>
#include <tuple>
#include <vector>
namespace bf {
class GameModActivation;
struct FrontKeySlot {
    std::string context,action;
    int direction=0;
    unsigned alternate=0;
    bool operator<(const FrontKeySlot& b)const{
        return std::tie(context,action,direction,alternate)<std::tie(b.context,b.action,b.direction,b.alternate);
    }
};
std::string frontMacKey(unsigned short scanCode);
class FrontKeyBindings {
    using Mapping=std::map<FrontKeySlot,std::string>;
    Mapping defaults_,authored_,overrides_;
    std::map<FrontKeySlot,bool> pulse_;
    using ReverseMap=std::map<std::string,std::vector<FrontKeySlot>>;
    mutable std::map<std::string,ReverseMap> reverse_;
public:
    static FrontKeyBindings load(const GameModActivation&,const std::string& profile);
    std::string input(FrontKeySlot)const;
    void assign(FrontKeySlot,const std::string&);
    void restore(FrontKeySlot,const std::string&);
    void reset();
    const Mapping& overrides()const{return overrides_;}
    std::vector<FrontKeySlot> pressed(const std::string& context,const std::string& token)const;
    AiPlayerInput sample(const std::string& context,const std::set<std::string>& held,const std::set<std::string>& pressed,
                         float mouseX,float mouseY)const;
};
}

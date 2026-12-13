// SPDX-License-Identifier: GPL-3.0-or-later
#include "remote_vote164.hpp"
#include "menu_font.hpp"
#include <algorithm>
#include <cmath>

namespace bf {
namespace {
void replaceVoteToken(std::string& text,const std::string& token,const std::string& value){
    const auto at=text.find(token);if(at!=std::string::npos)text.replace(at,token.size(),value);
}
int voteSeconds(double value){
    // PPC fctiwz converts toward zero and saturates on overflow.
    if(std::isnan(value)||value<=double(INT32_MIN))return INT32_MIN;
    if(value>=double(INT32_MAX))return INT32_MAX;
    return int(value);
}
std::string voteDisplayName(std::string name){
    if(!name.empty()&&name[0]>='a'&&name[0]<='z')name[0]=char(name[0]-'a'+'A');
    std::replace(name.begin(),name.end(),'_',' ');return name;
}
}
void RemoteVote164::addMap(const net::ServerMapEvent& event){
    if(event.addToMapList)maps_.push_back(event);
}
void RemoteVote164::end(uint64_t id){
    const auto it=std::find_if(prompts_.begin(),prompts_.end(),[id](const auto& item){return item.id==id;});
    if(it!=prompts_.end())prompts_.erase(it);
}
void RemoteVote164::receive(const net::ServerVoteEvent& event,uint8_t localPlayer,std::optional<int> targetTeam,int localTeam,double now){
    if(event.kind==0){
        if(event.status==0)mapCounts_.fill(0);
        mapCounts_[event.target]=event.votesCast;
    }else if(event.kind>2||(event.kind==2&&targetTeam&&*targetTeam!=localTeam))return;
    auto& id=activeId_[event.kind];
    if(event.status==0){
        if(event.voter==localPlayer){id.reset();return;}
        id=nextId_++;
        prompts_.push_back({*id,event,float(voteSeconds(event.seconds))+float(now)});
    }else if(id&&event.status==3){
        auto it=std::find_if(prompts_.begin(),prompts_.end(),[&](const Prompt& item){return item.id==*id;});
        if(it!=prompts_.end()){it->event.votesCast=event.votesCast;it->event.votesNeeded=event.votesNeeded;}
        if(event.voter==localPlayer){
            const auto close=event.kind==1?activeId_[2]:id; // Scoreboard kick acknowledgement ends its team-kick handle.
            if(close)end(*close);
        }
    }else if(id&&(event.status==1||event.status==2))end(*id);
}
std::optional<net::EncodedStartupReply> RemoteVote164::respond(bool yes){
    if(prompts_.empty())return {};
    const auto event=prompts_.front().event;prompts_.pop_front();
    if(yes)return net::serializeVoteSelection(event.kind,event.target);
    return {};
}
std::string RemoteVote164::text(double now,const MenuLexicon& lexicon,const std::string& yesKey,const std::string& noKey,
        const std::function<std::string(uint8_t)>& playerName){
    while(!prompts_.empty()&&voteSeconds(double(prompts_.front().expires)-now)<0)prompts_.pop_front();
    if(prompts_.empty())return {};
    const auto& prompt=prompts_.front();const auto& event=prompt.event;
    const auto localized=[&](const char* id){return menuUTF8(lexicon.at(id));};
    std::string result=localized(event.kind==0?"VOTEFEEDBACK_MAP":event.kind==1?"VOTEFEEDBACK_KICK":"VOTEFEEDBACK_TEAMKICK");
    if(event.kind==0){
        const net::ServerMapEvent empty;
        const auto& map=event.target<maps_.size()?maps_[event.target]:empty;
        const std::array<const char*,6> mode{"","CTF","CQ","TDM","COOP","OBJ"};
        replaceVoteToken(result,"#MAPNAME#",menuByteStringUTF8(voteDisplayName(map.mapName).substr(0,35)));
        result+="\n("+std::string(map.gamePlayMode<mode.size()?mode[map.gamePlayMode]:"")+", "+
            menuByteStringUTF8(voteDisplayName(map.modName).substr(0,15))+") ";
    }else{
        const auto name=playerName(event.target).substr(0,event.kind==1?13:11);
        replaceVoteToken(result,"#PLAYERNAME#","\""+menuByteStringUTF8(name)+"\"");
        replaceVoteToken(result,"#PLAYERID",std::to_string(event.target));
        result+="\n";
    }
    result+="["+std::to_string(event.votesCast)+" "+localized("VOTE_CAST")+" / "+std::to_string(event.votesNeeded)+" "+localized("VOTE_NEEDED")+"]";
    result+="\n\n"+localized("VOTE_YES")+"("+yesKey+")  "+localized("VOTE_NO")+"("+noKey+")  "+localized("VOTE_TIME_LEFT")+" ("+std::to_string(voteSeconds(double(prompt.expires)-now))+")";
    return result;
}
}

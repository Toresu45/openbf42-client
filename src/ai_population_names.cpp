// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_population_names.hpp"
#include "binary.hpp"
#include <algorithm>
#include <limits>
namespace bf {
void AiPopulationNames::addFirst(unsigned team,std::string name){if(team==1||team==2)first_[team-1].push_back(std::move(name));}
void AiPopulationNames::addSecond(unsigned team,std::string name){if(team==1||team==2)second_[team-1].push_back(std::move(name));}
size_t AiPopulationNames::firstCount(unsigned team)const{return team==1||team==2?first_[team-1].size():0;}
size_t AiPopulationNames::secondCount(unsigned team)const{return team==1||team==2?second_[team-1].size():0;}
AiStartupCommandResult AiPopulationNames::dispatch(const AiStartupCommand& c){
    const auto command=canonical(c.name);
    if(command!="game.addfirstnameonteam"&&command!="game.addsecondnameonteam")return {};
    try{
        demand(c.args.size()==2,"Incorrect name declaration argument count");
        size_t used=0;const auto value=std::stoll(c.args[0],&used);
        demand(used==c.args[0].size()&&value>=INT32_MIN&&value<=UINT32_MAX,"Native AI guard: invalid name-list team argument");
        if(command=="game.addfirstnameonteam")addFirst(unsigned(value),c.args[1]);else addSecond(unsigned(value),c.args[1]);
        return {AiStartupCommandStatus::Applied,{}};
    }catch(const std::exception& e){return {AiStartupCommandStatus::Rejected,e.what()};}
}
std::string AiPopulationNames::choose(unsigned team,const std::function<uint32_t()>& random,const std::function<bool(const std::string&)>& lookup)const{
    demand(bool(lookup),"AI name generation requires the actual player name registry");
    if(!firstCount(team)||!secondCount(team)){
        for(uint32_t suffix=1;suffix<INT32_MAX;++suffix){
            auto name=suffix==1?std::string("Player"):"Player"+std::to_string(suffix);
            if(!lookup(name))return name;
        }
        throw std::runtime_error("Native AI guard: exhausted original signed name suffix");
    }
    demand(bool(random),"AI name generation requires the shared original rand provider");
    const auto& first=first_[team-1];const auto& second=second_[team-1];
    demand(first.size()<=INT32_MAX&&second.size()<=INT32_MAX,"Native AI guard: name pool outside original signed range");
    auto draw=[&]{const auto v=random();demand(v<=INT32_MAX,"Native AI guard: original rand must be nonnegative signed 32-bit");return v;};
    const auto paired=std::min(first.size(),second.size());
    auto combine=[&](size_t a,size_t b){return first[a]+" "+second[b];};
    std::string candidate;
    for(unsigned attempt=0;attempt<20;++attempt){
        // The original nonrandom mode still draws a random paired row. The
        // randomNames flag instead permits independently selected combinations.
        const auto a=draw()%(randomNames_?first.size():paired);
        const auto b=randomNames_?draw()%second.size():a;
        candidate=combine(a,b);if(!lookup(candidate))return candidate;
    }
    if(!randomNames_)for(size_t row=0;row<paired;++row){auto name=combine(row,row);if(!lookup(name))return name;}
    // Suffix attaches to the LAST randomized candidate, not the last scanned
    // paired name. That difference is visible after the 20-collision fallback.
    for(uint32_t suffix=1;suffix<INT32_MAX;++suffix){auto name=candidate+std::to_string(suffix);if(!lookup(name))return name;}
    throw std::runtime_error("Native AI guard: exhausted original signed name suffix");
}
size_t originalAiPopulatePlaying(bool ai,bool automatic,const AiAutomaticPopulationProviders& p){
    if(!ai||!automatic)return 0;
    demand(p.playerCount&&p.maxPlayers&&p.maxBots&&p.captureBotCount&&p.chooseTeam&&p.name&&p.createUnspawned&&p.lookupPlayer&&p.activate,
        "AI automatic population requires original creation, lookup and activation providers");
    size_t created=0;
    for(;;){
        const int count=p.playerCount();const int limit=p.maxPlayers();if(count>=limit)break;
        // The original equality test is deliberately not a >= maximum clamp.
        auto capturedCount=p.captureBotCount();
        const int maximum=p.maxBots();
        demand(bool(capturedCount),"Native AI guard: absent captured BotManager count consumer");
        if(maximum==capturedCount())break;
        const int team=p.chooseTeam();const auto name=p.name(unsigned(team));
        const int id=p.createUnspawned(name,team);auto* player=p.lookupPlayer(id);
        demand(player,"Native AI guard: original unspawned player creation/lookup failed");
        p.activate(*player,team,name);++created;
    }
    return created;
}
}

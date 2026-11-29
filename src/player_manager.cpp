// SPDX-License-Identifier: GPL-3.0-or-later
#include "player_manager.hpp"
#include "ai_population.hpp"
#include <algorithm>
namespace bf {
PlayerManager::PlayerManager(AiPlayerNameIndex& names,PlayerManagerServices services)
    :names_(names),services_(std::move(services)){
    demand(names_.empty(),"Fresh PlayerManager requires its actual empty shared name table");
}
bool PlayerManager::owns(const PlayerConstruction* player)const{
    return std::any_of(owned_.begin(),owned_.end(),[&](const auto& item){return item.get()==player;});
}
PlayerConstruction& PlayerManager::retain(std::unique_ptr<PlayerConstruction> player){
    demand(bool(player),"Null PlayerManager ownership transfer");auto& out=*player;owned_.push_back(std::move(player));return out;
}
PlayerConstruction* PlayerManager::findId(int32_t id)const{
    const auto i=ids_.find(id);return i==ids_.end()?nullptr:i->second;
}
PlayerConstruction* PlayerManager::nextFromId(int32_t id)const{
    auto i=ids_.find(id);if(i==ids_.end())return nullptr;
    if(++i==ids_.end())i=ids_.begin();
    return i->second;
}
PlayerConstruction* PlayerManager::findName(const std::string& name)const{
    auto* identity=names_.find(name);if(!identity)return nullptr;
    for(const auto& player:owned_)if(&player->identity()==identity)return player.get();
    demand(false,"Shared PlayerManager name table contains an unadmitted external player owner");return nullptr;
}
void PlayerManager::setActivePlayer(PlayerConstruction* player){
    demand(!player||owns(player),"PlayerManager active pointer requires an actual retained player");active_=player;
}
PlayerConstruction* PlayerManager::setLocalHumanPlayer(PlayerConstruction* player){
    demand(!player||owns(player),"PlayerManager local pointer requires an actual retained player");
    localHuman_=player;return player;
}
void PlayerManager::setLocalHumanPlayer(int32_t id){localHuman_=findId(id);}
int PlayerManager::teamToAdd(float one,float two,const std::function<uint32_t()>& random,int separateHumanTeam)const{
    uint32_t count1=separateHumanTeam==1,count2=separateHumanTeam==2;
    for(const auto* player:players_){
        if(player->team()==1)++count1;
        else if(player->team()==2)++count2;
    }
    return originalAiTeamToAdd(count1,count2,one,two,random);
}
void PlayerManager::addPlayer(PlayerConstruction& player){
    demand(owns(&player),"PlayerManager registration requires concrete retained construction");
    players_.push_back(&player); // 32644: list insertion before end sentinel.
    ids_.emplace(player.identity().id(),&player); // 32674: first equal key wins.
    names_.add(player.identity()); // 32688..32810: shared hash, no replacement.
    setActivePlayer(&player); // 32828, after all publication operations.
}
PlayerConstruction& PlayerManager::addPlayer(std::unique_ptr<PlayerConstruction> player){
    auto& out=retain(std::move(player));addPlayer(out);return out;
}
void PlayerManager::destroyPlayer(PlayerConstruction& player){
    auto owner=std::find_if(owned_.begin(),owned_.end(),[&](const auto& entry){return entry.get()==&player;});
    demand(owner!=owned_.end(),"Cannot remove an unowned player");
    names_.remove(player.identity());
    players_.remove(&player);ids_.erase(player.identity().id());
    setActivePlayer(nullptr);
    if(localHuman_==&player||players_.empty())localHuman_=nullptr;
    owned_.erase(owner);
}
PlayerConstruction* PlayerManager::createPlayer(uint32_t classId,const std::string& name,int32_t requested){
    int32_t id=requested;
    if(id>=0){if(findId(id))return nullptr;} // Occupied explicit ID preserves active.
    else for(id=0;findId(id);++id)demand(id!=INT32_MAX,"Original player-ID scan overflow is not admitted");
    if(names_.find(name)){setActivePlayer(nullptr);return nullptr;}
    demand(bool(services_.classInfo),"PlayerManager requires its actual ClassManager lookup");
    const auto info=services_.classInfo(classId);
    if(!info){setActivePlayer(nullptr);return nullptr;}
    demand(info->classId==classId,"ClassManager lookup returned a different registered class ID");
    demand(info->factoryAddress==0x8c425c,"Registered player class factory is not recovered");
    // ClassManager390c24 invokes the selected concrete factory with the exact
    // requested IPlayer interface and null outer. It does not call init again.
    auto created=originalCreateBfPlayerConstruction(0xc3e6,nullptr,services_.construction);
    if(!created){setActivePlayer(nullptr);return nullptr;}
    auto& player=retain(std::move(created));
    player.identity().setName(name,names_); // 332e4, before ID assignment.
    player.identity().setId(id);           // 332fc, write-once real identity.
    addPlayer(player);                    // 33314, actual publication.
    return &player;
}
}

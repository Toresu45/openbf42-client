// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_player_identity.hpp"
#include "player_ownership.hpp"
#include "object_world_registry.hpp"
#include <cstring>
namespace bf {
void AiPlayerIdentity::setId(int32_t id){if(id_==-1){demand(!owner_,"Cannot reassign a bound native player identity");id_=id;}}
void AiPlayerIdentity::setName(const std::string& name,AiPlayerNameIndex& names){
    if(names.find(name))return;
    names.rename(*this,name); // Return value is ignored by original BFPlayer.
    name_=name;
}
void AiPlayerIdentity::bindConstructed(SoldierPlayerOwner& owner){
    demand(!owner_&&id_>=0&&owner.player.id==id_,"Player identity binding lacks its actual assigned player ID");
    demand(!owner.soldier()&&!owner.freeCamera()&&!owner.hand.inventory&&!owner.player.alive,
        "Identity constructor subgroup must bind before native actor/camera/Kit admission");
    owner_=&owner;
}
void AiPlayerIdentity::publishControlledInput(ObjectNode& controlled,int32_t input){
    demand(owner_&&owner_->controlledObject()==&controlled,"Input ID requires the actual completed control-object transition");
    inputId_=input;
}
void AiPlayerIdentity::publishDefaultVehicle(ObjectNode* object){
    demand(owner_,"Default vehicle publication lacks actual player owner");
    demand(!object||(owner_->freeCamera()&&object==&owner_->freeCamera()->object())||
        (owner_->soldier()&&object==&owner_->soldier()->state().object),
        "Default vehicle publication is not the actual owned free camera or soldier");
    defaultVehicle_=object;
}
ObjectNode* AiPlayerIdentity::defaultVehicle()const{
    demand(defaultVehicle_.has_value(),"BFPlayer default-vehicle field is unwritten before its original setter");return *defaultVehicle_;
}
bool AiPlayerNameIndex::equal(const std::string& a,const std::string& b)const{
    demand(bool(equal_),"Player name lookup requires the original locale stricmp binding");return equal_(a,b);
}
AiPlayerIdentity* AiPlayerNameIndex::find(const std::string& name)const{
    const auto& bucket=buckets_[originalObjectNameHash(name)%buckets_.size()];
    for(const auto& entry:bucket)if(equal(entry.name,name))return entry.player;return nullptr;
}
void AiPlayerNameIndex::add(AiPlayerIdentity& player){
    if(find(player.name()))return;
    auto& bucket=buckets_[originalObjectNameHash(player.name())%buckets_.size()];
    bucket.insert(bucket.begin(),{player.name(),&player});
}
void AiPlayerNameIndex::eraseName(const std::string& name){
    auto& bucket=buckets_[originalObjectNameHash(name)%buckets_.size()];
    for(auto i=bucket.begin();i!=bucket.end();++i)if(equal(i->name,name)){bucket.erase(i);return;}
}
bool AiPlayerNameIndex::rename(AiPlayerIdentity& player,const std::string& name){
    if(find(name)||!find(player.name()))return false;
    eraseName(player.name());
    // Retail invokes the player's setter recursively after erasing old key.
    // The nested rename then sees no old key; its field write precedes insert.
    player.setName(name,*this);
    auto& bucket=buckets_[originalObjectNameHash(name)%buckets_.size()];
    if(!find(name))bucket.insert(bucket.begin(),{name,&player});
    return true;
}
void AiPlayerIdentityBindings::bind(AiPlayerIdentity& identity,SoldierPlayerOwner& owner){
    demand(!states_.count(&owner),"Native player already owns a bound identity/action state");
    identity.bindConstructed(owner);states_.emplace(&owner,&identity);
}
AiPlayerIdentity& AiPlayerIdentityBindings::state(SoldierPlayerOwner& owner)const{
    const auto i=states_.find(&owner);demand(i!=states_.end()&&i->second->owner()==&owner&&i->second->id()==owner.player.id,
        "Player identity lookup is absent or actual owner identity changed");return *i->second;
}
AiPlayerActionServices AiPlayerIdentityBindings::actionServices(){return {[this](SoldierPlayerOwner& p)->PlayerActionBuffer&{return state(p).actions();}};}
std::function<int(SoldierPlayerOwner&)> AiPlayerIdentityBindings::inputIdGetter(){return [this](SoldierPlayerOwner& p){return state(p).inputId();};}
std::function<std::string(SoldierPlayerOwner&)> AiPlayerIdentityBindings::nameGetter(){return [this](SoldierPlayerOwner& p){return state(p).name();};}
std::function<void(SoldierPlayerOwner&,const std::string&)> AiPlayerIdentityBindings::nameSetter(AiPlayerNameIndex& names){
    return [this,&names](SoldierPlayerOwner& p,const std::string& name){state(p).setName(name,names);};
}
std::function<ObjectNode*(SoldierPlayerOwner&)> AiPlayerIdentityBindings::defaultObjectGetter(){return [this](SoldierPlayerOwner& p){return state(p).defaultVehicle();};}
int32_t originalServerRequestedPlayerId(uint32_t count){
    const uint32_t bits=255u-count;int32_t result;std::memcpy(&result,&bits,sizeof(result));return result;
}
std::optional<int32_t> originalPlayerCreationId(int32_t requested,const std::function<SoldierPlayerOwner*(int32_t)>& lookup){
    demand(bool(lookup),"Player ID selection requires actual PlayerManager lookup");
    if(requested>=0)return lookup(requested)?std::nullopt:std::optional<int32_t>(requested);
    for(int32_t candidate=0;;++candidate){
        if(!lookup(candidate))return candidate;
        demand(candidate!=INT32_MAX,"Native guard: original signed player ID scan overflow");
    }
}
uint16_t originalPlayerNetworkableId(int32_t id){return uint16_t(uint32_t(id)*2u+1u);}
}

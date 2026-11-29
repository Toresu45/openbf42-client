// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_player_owner.hpp"
#include <map>
namespace bf {
class AiPlayerNameIndex;
// BFPlayer's identity/action constructor subgroup, not a complete BFPlayer.
// Construct before PlayerManager assigns the name and ID; bind the resulting
// state to the real native owner once that owner has the same assigned ID.
class AiPlayerIdentity {
    friend class AiPlayerNameIndex;
    friend class PlayerControlTransitions;
    int32_t id_=-1,inputId_=-1;
    std::string name_;
    PlayerActionBuffer actions_;
    SoldierPlayerOwner* owner_=nullptr;
    std::optional<ObjectNode*> defaultVehicle_; // +78 is unwritten in ctor.
public:
    AiPlayerIdentity()=default;
    AiPlayerIdentity(const AiPlayerIdentity&)=delete;
    int32_t id()const{return id_;}
    int32_t inputId()const{return inputId_;}
    const std::string& name()const{return name_;}
    SoldierPlayerOwner* owner()const{return owner_;}
    PlayerActionBuffer& actions(){return actions_;}
    const PlayerActionBuffer& actions()const{return actions_;}
    void setId(int32_t); // Original writes only while previous ID is -1.
    void setName(const std::string&,AiPlayerNameIndex&);
    void bindConstructed(SoldierPlayerOwner&);
    // Publication AFTER the actual control-object transition. This does not
    // replace _setVehicle's PCO checks, messages, camera or object-list phases.
    void publishControlledInput(ObjectNode&,int32_t);
    // Original setDefaultVehicle's direct field; only an actually owned free
    // camera or Soldier can be published by this bounded native adapter.
    void publishDefaultVehicle(ObjectNode*);
    ObjectNode* defaultVehicle()const;
};
// PlayerManager name table subgroup. Its original 3011 buckets, head insertion
// and hash are shared with ObjectManager; equality needs the real locale's
// stricmp binding. Neither names nor IDs create/register a player here.
class AiPlayerNameIndex {
    struct Entry {std::string name;AiPlayerIdentity* player;};
    std::array<std::vector<Entry>,3011> buckets_;
    std::function<bool(const std::string&,const std::string&)> equal_;
    bool equal(const std::string&,const std::string&)const;
    void eraseName(const std::string&);
    friend class AiPlayerIdentity;
    bool rename(AiPlayerIdentity&,const std::string&);
public:
    explicit AiPlayerNameIndex(std::function<bool(const std::string&,const std::string&)> equal):equal_(std::move(equal)){}
    AiPlayerIdentity* find(const std::string&)const;
    void add(AiPlayerIdentity&); // Original addPlayer name-table phase only.
    void remove(const AiPlayerIdentity& player){eraseName(player.name());}
    size_t size()const{size_t n=0;for(const auto& bucket:buckets_)n+=bucket.size();return n;}
    bool empty()const{return size()==0;}
};
// Native association owner; these records and player owners outlive bindings.
// Does not allocate a second queue while binding or copy an existing queue.
class AiPlayerIdentityBindings {
    std::map<SoldierPlayerOwner*,AiPlayerIdentity*> states_;
public:
    void bind(AiPlayerIdentity&,SoldierPlayerOwner&);
    AiPlayerIdentity& state(SoldierPlayerOwner&)const;
    AiPlayerActionServices actionServices();
    std::function<int(SoldierPlayerOwner&)> inputIdGetter();
    std::function<std::string(SoldierPlayerOwner&)> nameGetter();
    std::function<void(SoldierPlayerOwner&,const std::string&)> nameSetter(AiPlayerNameIndex&);
    std::function<ObjectNode*(SoldierPlayerOwner&)> defaultObjectGetter();
};
// Original server subfic (32-bit wrapping) before PlayerManager creation.
int32_t originalServerRequestedPlayerId(uint32_t creationCounter);
// ID lookup precedes the name/class checks. Explicit occupied ID fails;
// negative requests scan from zero. Caller preserves later creation phases.
std::optional<int32_t> originalPlayerCreationId(int32_t requested,
    const std::function<SoldierPlayerOwner*(int32_t)>& lookup);
// NetworkManager passes low16(2*playerId+1) to addNetworkable, not the input ID.
uint16_t originalPlayerNetworkableId(int32_t playerId);
}

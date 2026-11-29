// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "player_construction.hpp"
#include <list>
namespace bf {
// Resolved ClassManager::ClassInfo identity. Addresses identify statically
// recovered factories; no original code pointer is executed. nullopt from the
// required lookup is an established registry miss, not an unsupported class.
struct PlayerManagerClassInfo {uint32_t classId=0,factoryAddress=0;};
struct PlayerManagerServices {
    std::function<std::optional<PlayerManagerClassInfo>(uint32_t)> classInfo;
    PlayerConstructionServices construction;
};
// Concrete PlayerManager creation/publication subgroup. The retained objects,
// ID map, insertion-order list and shared name index refer to the same real
// PlayerConstruction/identity. Native Soldier owners are materialized later,
// after the server has written actual AI ownership; there is no second queue.
class PlayerManager {
    AiPlayerNameIndex& names_;
    PlayerManagerServices services_;
    std::vector<std::unique_ptr<PlayerConstruction>> owned_;
    std::list<PlayerConstruction*> players_;
    std::map<int32_t,PlayerConstruction*> ids_;
    PlayerConstruction* active_=nullptr;
    PlayerConstruction* localHuman_=nullptr;
    bool owns(const PlayerConstruction*)const;
    PlayerConstruction& retain(std::unique_ptr<PlayerConstruction>);
public:
    explicit PlayerManager(AiPlayerNameIndex&,PlayerManagerServices);
    PlayerManager(const PlayerManager&)=delete;
    PlayerManager& operator=(const PlayerManager&)=delete;
    // Class ID overload33084. Unknown class/factory admission is not reported
    // as a successful null result; a genuine registry miss clears active.
    PlayerConstruction* createPlayer(uint32_t classId,const std::string& name,int32_t requestedId);
    // Exact addPlayer32608 subgroup: append, non-overwriting ID insert, name
    // insertion if absent, active assignment. Duplicate IDs/names do not undo
    // the append or replace earlier map entries. No implicit setName/setId.
    PlayerConstruction& addPlayer(std::unique_ptr<PlayerConstruction>);
    void addPlayer(PlayerConstruction&);
    void destroyPlayer(PlayerConstruction&);
    PlayerConstruction* findId(int32_t)const;
    // Original32f10: exact ID-map lookup, next sorted entry, wrapping at end.
    // An absent ID returns null rather than finding its numeric successor.
    PlayerConstruction* nextFromId(int32_t)const;
    PlayerConstruction* findName(const std::string&)const;
    PlayerConstruction* activePlayer()const{return active_;}
    void setActivePlayer(PlayerConstruction*);
    PlayerConstruction* localHumanPlayer()const{return localHuman_;}
    PlayerConstruction* setLocalHumanPlayer(PlayerConstruction*);
    void setLocalHumanPlayer(int32_t);
    // Original33610 counts the actual insertion list, including duplicate
    // registrations, dead/unspawned players and both human/AI identities.
    int teamToAdd(float weight1,float weight2,const std::function<uint32_t()>& random,
                  int separateHumanTeam=0)const;
    size_t size()const{return players_.size();}
    const std::list<PlayerConstruction*>& players()const{return players_;}
    const std::map<int32_t,PlayerConstruction*>& playersById()const{return ids_;}
    AiPlayerNameIndex& names()const{return names_;}
};
}

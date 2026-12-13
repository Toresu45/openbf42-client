// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <functional>
#include <list>
namespace bf {
struct ServerPlayerPhaseState {
    int id=0;
    bool inputUpdated=false,disconnected=false,ai=false;
    uint32_t missedUpdates=0;
};
// PlayerManager::addPlayer inserts before the end sentinel; traversal starts
// at sentinel.next. Stable insertion order, not ID/score/hash ordering.
class ServerPlayerOrder {
    std::list<ServerPlayerPhaseState*> players_;
public:
    void add(ServerPlayerPhaseState&);
    void remove(ServerPlayerPhaseState&);
    const auto& players()const{return players_;}
};
struct ServerPlayerPhaseCalls {
    std::function<int()> gameStatus;
    std::function<void(float)> updateAI;
    // Returns true for a missing Client or Client+9 nonzero. Do not substitute
    // player alive: unspawned/dead players also participate in this traversal.
    std::function<bool(const ServerPlayerPhaseState&)> clientAdmits;
    // Owns simulatePlayerUpdate, including its +0x163 publication and actual
    // packet/control object. The dispatcher never manufactures an idle input.
    std::function<bool(ServerPlayerPhaseState&,float)> inputAndNormal;
    std::function<void()> updateTweakingObjects,destroyObjects,resetCollisionCache;
    std::function<void(float,unsigned frequency,unsigned flags)> ordinaryObjects;
    std::function<void(ServerPlayerPhaseState&,float)> playerPhysics,playerCollisions;
    std::function<void(float)> worldPhysics,worldCollision,gameLogic,portals;
    std::function<void(ServerPlayerPhaseState&)> deathCamera;
};
// Exact GameServer::simulateFrame phase envelope; callbacks supply the original
// managers/subtrees. Each world phase occurs once, outside player iteration.
// Status and list membership are read anew at the original call boundaries.
// Removal of the currently executing list element must remain deferred, as in
// the original server/object lifecycle; callbacks cannot invalidate iteration.
void originalServerPlayerFrame(ServerPlayerOrder&,uint32_t& frameCounter,float dt,const ServerPlayerPhaseCalls&);
}

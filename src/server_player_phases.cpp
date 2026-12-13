// SPDX-License-Identifier: GPL-3.0-or-later
#include "server_player_phases.hpp"
#include "binary.hpp"
#include <algorithm>
#include <cmath>
namespace bf {
void ServerPlayerOrder::add(ServerPlayerPhaseState& player){
    demand(std::find(players_.begin(),players_.end(),&player)==players_.end(),"Duplicate native player registration");players_.push_back(&player);
}
void ServerPlayerOrder::remove(ServerPlayerPhaseState& player){
    auto item=std::find(players_.begin(),players_.end(),&player);if(item!=players_.end())players_.erase(item);
}
namespace {
template<class Fn,class... Args> decltype(auto) call(const Fn& fn,Args&&... args){
    demand(bool(fn),"Missing recovered server player-phase provider");return fn(std::forward<Args>(args)...);
}
}
void originalServerPlayerFrame(ServerPlayerOrder& order,uint32_t& frames,float dt,const ServerPlayerPhaseCalls& calls){
    demand(std::isfinite(dt)&&dt>=0,"Invalid original server interval");
    if(call(calls.gameStatus)==1)call(calls.updateAI,dt);
    for(auto* player:order.players())if(call(calls.clientAdmits,*player))
        if(!call(calls.inputAndNormal,*player,dt))++player->missedUpdates;
    if(call(calls.gameStatus)==4)call(calls.destroyObjects);
    else{
        call(calls.updateTweakingObjects);call(calls.ordinaryObjects,dt,0u,3u);
        for(auto* player:order.players())if(player->inputUpdated)call(calls.playerPhysics,*player,dt);
        call(calls.worldPhysics,dt);call(calls.resetCollisionCache);call(calls.worldCollision,dt);call(calls.resetCollisionCache);
        for(auto* player:order.players())if(player->inputUpdated){
            player->inputUpdated=false;call(calls.playerCollisions,*player,dt);
        }
        for(auto* player:order.players())if(!player->disconnected&&!player->ai)call(calls.deathCamera,*player);
    }
    if(call(calls.gameStatus)!=4)call(calls.gameLogic,dt);
    if(call(calls.gameStatus)!=4)call(calls.portals,dt);
    ++frames;
}
}

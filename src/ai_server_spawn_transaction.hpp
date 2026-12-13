// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "player_ownership.hpp"
#include "vehicle_entry.hpp"
namespace bf {
class ConquestState;
class PlayerConstruction;
struct IndependentSoldierSpawn {
    int playerId=0,team=0,kitIndex=0;
    size_t pointIndex=0;
    std::string soldierTemplate,kitTemplate;
    M4 creationWorld=matrix_identity_float4x4;
    V3 inheritedVelocity={0,0,0};
};
// Recovered initial PCO/Seat identities for the actual nearest ship entry.
// The graph and nodes remain owned by the server placement world.
struct AiServerSpawnSeat {
    VehicleCollisionGraph& graph;
    VehiclePosition position;
    std::optional<size_t> entry; // Numbered direct transfer does not use an EntryPoint.
    ObjectNode& controlled()const{return graph.nodes.at(position.owner)->object;}
};
struct AiServerSpawnTransactionServices {
    // Non-null for canonical PlayerManager records, legacy independent players
    // supply their existing control owner through entered instead.
    PlayerConstruction* canonicalPlayer=nullptr;
    std::function<SpawnPointInputs(const SoldierSpawnPoint&,int)> pointInputs;
    std::function<M4(const SoldierSpawnPoint&)> pointWorld;
    std::function<V3(const SoldierSpawnPoint&,V3)> pointVelocity;
    std::function<uint32_t()> random;
    std::function<std::unique_ptr<SoldierPreview>(const IndependentSoldierSpawn&)> create;
    std::function<void(SoldierPlayerOwner&,std::unique_ptr<SoldierPreview>)> retain;
    // After fresh ownership and before alive. Bind actual control and root AI.
    std::function<void(SoldierPlayerOwner&)> entered;
    std::function<void(SoldierPlayerOwner&,const std::string&)> equip;
    // GameServer::toggleEntryPoint(player,true), reached after both timer stores.
    std::function<void(SoldierPlayerOwner&)> enterAtSpawn;
    std::function<void(SoldierPlayerOwner&)> spawned;
};
struct AiServerReSpawnServices {
    std::function<SpawnPointInputs(const SoldierSpawnPoint&,int)> pointInputs;
    std::function<M4(const SoldierSpawnPoint&)> pointWorld;
    std::function<uint32_t()> random;
    std::function<void()> exitVehicle;
    std::function<void(const M4&)> reposition;
    std::function<void()> parachute,enterAtSpawn,publishReSpawn,spawned;
};
// GameServer::reSpawnPlayer 3f2900 moves the same living player. This is
// distinct from spawnPlayer's fresh soldier/kit creation and death timers.
bool originalServerReSpawnBot(SoldierPlayerOwner&,const SoldierSpawnCatalog&,const AiServerReSpawnServices&);
bool originalServerSpawnBot(SoldierPlayerOwner&,const SoldierSpawnCatalog&,const ConquestState*,
    const AiServerSpawnTransactionServices&);
}

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_bot_projectile_slots.hpp"
#include "ai_pathfinding_setup.hpp"
namespace bf {
class AiCollisionHandlerOwner;
class AiPathfindingOwner;
// Distinct native identity for the original this+4 setup interface. This is
// deliberately not the primary IAIPathfinding pointer or a second owner.
struct AiPathfindingSetupInterface {
    AiPathfindingOwner& owner;
    AiPathfindingSetup& setup()const;
};
struct AiMainChildGlobals {
    AiCollisionHandlerOwner* collision=nullptr; // 0xa99008
    AiPathfindingOwner* pathfinding=nullptr; // 0xa98fe4
    AiPathfindingSetupInterface* pathfindingSetup=nullptr; // 0xa98fe0
};
// Actual AICollisionHandler constructor and owned slot lifetime. Hit/damage
// notification virtuals remain separate consumers, never successful stubs.
class AiCollisionHandlerOwner {
    struct Publication {
        AiMainChildGlobals& globals;
        Publication(AiMainChildGlobals&,AiCollisionHandlerOwner*);
        ~Publication();
    } publication_;
    std::unique_ptr<AiBotProjectileSlots> projectiles_;
public:
    AiCollisionHandlerOwner(AiMainChildGlobals&,const std::function<int32_t()>& maximumBots,
        std::function<V3(const ObjectNode&)> absolutePosition);
    ~AiCollisionHandlerOwner();
    AiCollisionHandlerOwner(const AiCollisionHandlerOwner&)=delete;
    AiCollisionHandlerOwner& operator=(const AiCollisionHandlerOwner&)=delete;
    bool ready()const{return bool(projectiles_);}
    AiBotProjectileSlots& projectiles();
    const AiBotProjectileSlots& projectiles()const;
};
// AIPathfinding's concrete setup/resource ownership and both original base
// publications. Main has already initialized MapPos; the ctor loads no maps,
// creates no AStar instances and draws neither random stream.
class AiPathfindingOwner {
    struct PrimaryPublication {
        AiMainChildGlobals& globals;
        PrimaryPublication(AiMainChildGlobals&,AiPathfindingOwner*);
        ~PrimaryPublication();
    } primaryPublication_;
    AiPathfindingSetupInterface setupInterface_;
    struct SetupPublication {
        AiMainChildGlobals& globals;
        SetupPublication(AiMainChildGlobals&,AiPathfindingSetupInterface*);
        ~SetupPublication();
    } setupPublication_;
    std::unique_ptr<AiPathfindingSetup> setup_;
    std::unique_ptr<AiAStarPool> resources_;
    uint8_t renderingEnabled_=0; // +50
    uint32_t renderingFlags_=15; // +54
    const void* renderingObject_=nullptr; // +58, no invented renderer resource
public:
    AiPathfindingOwner(AiMainChildGlobals&,Vfs&,std::string levelPrefix,
        AiWorldMapBits preparedBits,AiAStarRandom sharedRandom);
    ~AiPathfindingOwner();
    AiPathfindingOwner(const AiPathfindingOwner&)=delete;
    AiPathfindingOwner& operator=(const AiPathfindingOwner&)=delete;
    bool ready()const{return bool(setup_)&&bool(resources_);}
    AiPathfindingSetup& setup();
    const AiPathfindingSetup& setup()const;
    AiAStarPool& resources();
    const AiAStarPool& resources()const;
    AiPathfindingSetupInterface& setupInterface(){return setupInterface_;}
    uint8_t renderingEnabled()const{return renderingEnabled_;}
    uint32_t renderingFlags()const{return renderingFlags_;}
    const void* renderingObject()const{return renderingObject_;}
    // No synthetic reset/clearMaps/draw implementation. Those callers need
    // their complete original consumers before they can be admitted.
};
}

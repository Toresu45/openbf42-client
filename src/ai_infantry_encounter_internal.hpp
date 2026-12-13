// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_infantry_encounter.hpp"
#include "ai_infantry_encounter_sight.hpp"
#include "ai_infantry_fire_selection.hpp"
#include "ai_infantry_fire_wrapper.hpp"
#include "ai_waypoint_orders.hpp"
#include "ai_bot_decisions.hpp"
#include "ai_environment_grids.hpp"
#include "ai_bot_capacity.hpp"
#include "ai_bot_pathfinding.hpp"
#include "ai_main_update.hpp"
#include "ai_strategic_settings.hpp"
#include "ai_server_spawn_behaviors.hpp"
#include "ai_infantry_encounter_hearing.hpp"
#include "ai_projectile_perception.hpp"
#include "ai_bot_firing_state.hpp"
#include "ai_soldier_knowledge.hpp"
#include "ai_interpreter_setup.hpp"
#include "ai_potential_obstacles.hpp"
#include "ai_terrain.hpp"
#include "environment.hpp"
#include "server_soldier_actor.hpp"
#include "portal_manager.hpp"
#include "soldier_vehicle_contacts.hpp"
#include "ai_aimer.hpp"
#include "player_action.hpp"
#include <set>
namespace bf {
struct AiTakeCoverStrategicObject;
struct AiEncounterWorld {
    const Terrain& terrain;
    const bool practice;
    AiMainClock practiceClock{nativeAiPerformanceCounter()};
    std::function<double()> budgetTime=[this]{return practiceClock.updateTime();};
    double now=0;
    uint32_t tick=0;
    ParticleRandom random{123};
    uint32_t seed=1;
    std::function<float()> uniform=[this]{return random.uniform();};
    std::function<double()> clock=[this]{return practice?practiceClock.gameTime():now;};
    AiAimer indirectAimer; // BFEnvironment-owned, shared by this encounter's bots.
    AiAStarPool pool;
    AiPathfindingSetup paths;
    AiLocalTerrain navTerrain;
    WorldFog fog;
    SoldierPoseCameras cameras;
    ContactMaterialLoad materials;
    DamageMaterials damage;
    SoldierSpawnCatalog deployment;
    SoldierInventoryCatalog kits;
    SceneAiHierarchies objectHierarchy;
    VehicleWeaponCatalog catalog;
    VehicleStaticContacts scenery;
    SoldierVehicleContacts collision;
    ObjectIdentityRegistry ids;
    VehicleProjectileWorld projectiles;
    std::unique_ptr<AiBotProjectileSlots> trackedProjectiles;
    AiKitRegistry aiKits;
    AiTemplateRegistry templates;
    AiWeaponTemplateRegistry guns;
    AiHandWeaponWorld hand;

    ServerSoldierActors actors;
    std::unique_ptr<SoldierPreview> humanLife;
    SoldierPlayerOwners owners;
    PortalManager portals;
    AiLiveInformationWorld live;
    AiEnvironmentGridSettings gridSettings;
    AiWorldMapSettings worldMapSettings;
    std::map<void*,AiSpawnWorldPosition> gridPositions;
    std::unique_ptr<AiEnvironmentGrids> grids;
    AiSoldierPrimaryWorld primary;
    AiSoldierKnowledge knowledge;
    AiInfantryEncounterSight sight;
    AiInterpreterSetup settings;
    std::unique_ptr<AiServerSpawnBehaviorCatalog> declarationOwners;
    AiBehaviorRegistry behaviors{[this](const std::string& n){return settings.vehicle(n);},
        [this](int equipment,const auto& d){if(declarationOwners)declarationOwners->constructed(equipment,d);}};
    AiScoutDummyWorld& scoutOwner(int equipment,int id){
        demand(bool(declarationOwners),"Encounter has no registered Scout declaration owner");
        return declarationOwners->requireScout(equipment,id);
    }
    AiBotPathfinding pathScheduler;
    AiMainActionState practicePolicy;
    AiStrategicTurnSettings practiceSettings;
    AiMoralRegistry morals{[this]{return behaviors.behaviorCount();}};
    AiBotCapacitySettings capacity;
    std::unique_ptr<AiInfantryEncounterHearing> hearing;
    std::array<AiBotRuntimeEntry,2> bots;
    std::array<AiBotObjectMapPlayer,2> botPlayers;
    AiBotRuntime manager;
    AiBotObjectMap map;
    std::map<HandWeaponState*,uint64_t> pools;
    uint64_t nextPool=1;
    AiEncounterWorld(Vfs&,const Terrain&,const Scene&,bool practice=false);
    ~AiEncounterWorld();
    SoldierPlayerOwner& actor(size_t i){return *owners.records().at(i);}
    void spawn(size_t,const M4&,bool bot,bool spawnPoint=false);
    void registerOpponents();
    void rebuildBotMap();
    void stepBotManager(float dt);
};
class AiEncounterFire {
    struct Impl;std::unique_ptr<Impl> impl;
public:
    AiEncounterFire(AiEncounterWorld&,size_t,bool discoverTargets=false);
    void issueGroundOrder(const AiOrderStrategicObject&,const std::vector<const AiOrderStrategicObject*>& route,AiWaypointServices areas);
    ~AiEncounterFire();
    AiPlayerInput decide();
    void observeProjectile(AiFireObservation,SoldierPlayerOwner&,V3);
    void firedProjectile(const VehicleProjectileWorld::ProjectileObject&);
    void projectileDamage(const VehicleWeaponDefinition&,ObjectNode&);
    void projectileContact(uint32_t,ObjectNode* hit,V3 contact,bool objectHit);
    void projectileTimeout(uint32_t);
    std::function<const AiTakeCoverStrategicObject*(unsigned)> orderedStrategicObject;
    std::function<void(const HandWeaponState&)> forwardReload;
    std::string selectedBehavior()const;
    uint16_t shots=0;
};
}

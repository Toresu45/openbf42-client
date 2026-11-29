// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_soldier_knowledge.hpp"
#include "ai_environment_grids.hpp"
#include "ai_bot_registration.hpp"
#include "ai_bot_refresh.hpp"
#include "ai_bot_equipment.hpp"
#include "ai_bot_projectile_slots.hpp"
#include "ai_bot_sense.hpp"
#include "ai_sound_dispatch.hpp"
#include "ai_memory_update.hpp"

namespace bf {
class AiServerVehiclePositions;
class AiStrategicAreaRegistry;
class AiStrategicSide;
using AiServerVehicleResolver=std::function<AiServerVehiclePositions*(ObjectNode&)>;
struct AiServerSoldierWorldSources {
    std::function<double()> time;
    std::function<int()> numberOfSides;
    std::function<AiEnvironmentGrids*()> grids;
    AiMobilePortalServices portals;
    AiKnownSoldierMobile::SectorInformation sectorInformation;
};
// Retains each admitted soldier's neutral/team Information and lazy observer-side
// components in the same pool and actual grids used by AIMain.
class AiServerSoldierWorld {
    AiLiveInformationWorld& live_;
    AiServerSoldierWorldSources sources_;
    AiSoldierPrimaryWorld primary_;
    AiSoldierKnowledge knowledge_;
public:
    // The hosted server owns the roster, shot notifications and subsequent damage phase.
    std::function<bool(AiBotMainOwner&,const AiLiveInformation&,uint32_t,AiBotRuntimeEntry&,unsigned,const AiFireWeapon&)> virtualInfantryShot;
    AiServerSoldierWorld(AiLiveInformationWorld&,const AiTemplateRegistry&,const AiPathfindingSetup&,
        AiKitRegistry&,AiHandWeaponWorld&,AiServerSoldierWorldSources);
    AiServerSoldierWorld(const AiServerSoldierWorld&)=delete;
    // Called from object initialization, before the player's entry/Kit attachment.
    void initialize(SoldierPlayerOwner& intendedOwner,SoldierPreview&,const SoldierVisualDefinition&);
    void entered(SoldierPlayerOwner&);
    // Call at the original pickup/cache notification, not at init or team assignment.
    void initializeKit(ObjectNode&,int kitType);
    bool remove(ObjectNode&);
    AiSoldierPrimaryWorld& primary(){return primary_;}
    AiSoldierKnowledge& knowledge(){return knowledge_;}
    AiLiveInformationWorld& information(){return live_;}
    // For the Main Information grid provider's Physical-bit branch, including
    // the first insertion during the neutral object's initialization.
    float physicalRadius(void* information);
    const AiServerSoldierWorldSources& sources()const{return sources_;}
    double time()const;
};
struct AiServerSpawnScheduleSources {
    const AiBehaviorRegistry& behaviors;
    AiBotProjectileSlots& projectiles;
    AiPlayerActionServices playerAction;
    std::function<float(const std::array<float,3>&)> terrainAltitude;
    std::function<AiWeaponRefillCallbacks(const HandWeaponState&)> weaponRefill;
};
class AiInfantryEncounterSight;
struct AiServerSpawnSenseSources {
    AiSenseCandidateSortState& sharedSort;
    std::function<double()> budgetTime;
    AiPlayerCameraServices playerCamera;
    std::function<float()> viewDistance;
    decltype(AiBotSenseServices::queryObjects) queryObjects;
    decltype(AiBotSenseServices::resolveTarget) resolveTarget={};
    AiSenseTargetServices target={};
    AiVisionRevisitServices propagation={};
    AiHearingServices hearing={};
    AiVisionMemoryPassServices revisit={};

};
// Per-registration adapter. Runtime fields (including current equipment, all four paths,
// the waypoint list, input and selector) remain on the registered BotMain across lives.
class AiServerSpawnedBot {
    AiRegisteredBot& registered_;
    AiServerSoldierWorld& soldiers_;
    AiInterpreterSetup& settings_;
    AiServerVehicleResolver vehicles_;
    AiServerVehiclePositions* vehicle(ObjectNode&)const;
    const AiUnitProperty& unitProperty(const AiLiveInformation&);
    AiBotEquipmentProviders equipmentProviders();
    AiBotEquipmentRefresh equipment_;
    std::function<void()> refreshBehaviors_,notifyStrategy_;
    AiStrategicAliveInformation aliveView_;
    AiMemoryUpdateServices memory_;
    AiSoundListener listener_;
public:
    AiServerSpawnedBot(AiRegisteredBot&,AiServerSoldierWorld&,AiInterpreterSetup&,AiAStarPool&);
    AiServerSpawnedBot(const AiServerSpawnedBot&)=delete;
    void bindVehicles(AiServerVehicleResolver resolver){vehicles_=std::move(resolver);}
    void bindSchedule(AiServerSpawnScheduleSources);
    void bindSensing(AiServerSpawnSenseSources,AiInfantryEncounterSight* spatialWorld=nullptr);
    const AiSoundListener& soundListener()const{return listener_;}
    bool updateEquipment();
    // The previous PCO is supplied on exit and is null on entry. The new equipment
    // declarations are obtained only after updateBotVehicle has published the handle.
    void bindEquipmentChanges(std::function<AiBotBehaviorSet&()> currentBehaviors,
        std::function<AiStrategicSide*()> side,const AiStrategicAreaRegistry&);
    void changedVehicle(ObjectNode* previousPco,bool strategicEnabled);
    const AiStrategicAliveInformation* aliveInformation(AiStrategicBot&);
    bool notify(AiBotBehaviorSet&,const std::function<bool()>& strategicEnabled,const AiStrategicAliveProviders&);
};
}

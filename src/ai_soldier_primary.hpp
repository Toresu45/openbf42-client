// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_soldier_binding.hpp"
#include "ai_soldier_armament_runtime.hpp"
#include "ai_physical_runtime.hpp"
#include "ai_mobile_runtime.hpp"
#include "ai_control_runtime.hpp"
#include "soldier_model.hpp"
namespace bf {
struct AiSoldierPrimaryServices {
    std::function<double()> time;
    AiMobilePortalServices portals;
    std::function<void(int,bool,uint32_t)> addToGrid,removeFromGrid,moveInGrid;
};
// Native owner for an admitted PrimaryReal BFSoldier generation. Authored
// class/plugin/hierarchy inputs are checked; other AI object classes are not
// replaced by a Soldier implementation. Live/Known Information stays in the
// supplied shared world. Actor, declarations and services outlive removal.
// Initialization binds the actual actor's grid-phase AI callback; removal
// detaches it before component destruction. The caller supplies original
// object IDs and enables the shared Soldier cohort phase separately.
class AiSoldierPrimaryWorld {
    struct Impl;std::unique_ptr<Impl> impl;
public:
    AiSoldierPrimaryWorld(AiLiveInformationWorld&,const AiTemplateRegistry&,
        const AiPathfindingSetup&,AiKitRegistry&,AiHandWeaponWorld&,AiSoldierPrimaryServices);
    ~AiSoldierPrimaryWorld();
    AiSoldierPrimaryWorld(const AiSoldierPrimaryWorld&)=delete;
    AiSoldierPrimaryWorld& operator=(const AiSoldierPrimaryWorld&)=delete;
    // Constructs all object plugins before publishing the neutral component.
    // Null is the authored empty AI-template gate, not an unknown declaration.
    const void* construct(AiSoldierBinding,const SoldierVisualDefinition&);
    bool initialize(ObjectNode&);
    bool enter(ObjectNode&,int actualTeam);
    // AIObjectReal::setTransformation through the actual on-foot BFSoldier.
    bool setTransformation(const AiLiveInformation&,const simd::float4x4&,int side);
    // AIObjectReal::update: Physical/Mobile/Control are original empty bodies;
    // Unit then Armament init/notification are the nonempty Soldier consumers.
    void updateObject(ObjectNode&);
    // Pickup's later KitTemplate initialization is distinct from Unit cache.
    bool initializeKit(ObjectNode&,int actualKitType);
    const void* identity(ObjectNode&)const;
    ObjectNode* objectForIdentity(const void*)const;
    AiSoldierPhysical& physical(ObjectNode&)const;
    AiSoldierMobile& mobile(ObjectNode&)const;
    AiSoldierUnit& unit(ObjectNode&)const;
    AiSoldierArmament& armament(ObjectNode&)const;
    AiSoldierControl& control(ObjectNode&)const;
    bool remove(ObjectNode&);
    void clear();
    size_t size()const;
    const AiTemplateRegistry& declarations()const;
    const AiTemplateDefinition& definition(ObjectNode&)const;
    SoldierPreview& actor(ObjectNode&)const;
};
}

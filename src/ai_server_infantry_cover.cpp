// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_server_spawn_behaviors.hpp"
#include "ai_server_bot_movement.hpp"
#include "ai_server_vehicle_positions.hpp"
#include "ai_server_vehicle_score.hpp"
#include "ai_infantry_encounter_sight.hpp"
#include "ai_infantry_target_context.hpp"
#include "ai_main_construction.hpp"
#include "ai_strategic_area_registry.hpp"
#include "ai_bot_capacity.hpp"
#include "terrain.hpp"

namespace bf {
void AiServerSpawnBehaviorCatalog::bindInfantryCoverWorld(const Terrain& terrain,AiMainConstruction& main,
        const ServerSoldierActors& actors,AiInfantryEncounterSight& sight,AiServerVehicleResolver vehicles){
    coverSight_=&sight;
    demand(navigation_.has_value(),"TakeCover requires the host's strategic areas");
    auto areas=std::make_shared<AiTakeCoverStrategicAreas>();
    bindAiTakeCoverStrategicAreas(*areas,navigation_->areas.areas());
    infantryCover=[this,&terrain,&main,&actors,&sight,areas,vehicles=std::move(vehicles)](AiRegisteredBot& registered,AiServerSoldierWorld& world){
        auto& bot=registered.bot();
        auto targets=std::make_shared<AiInfantryTargetInformation>(world.information(),world.primary(),world.knowledge(),
            actors,registered.lifecycle().player());
        AiInfantryTakeCoverBehaviorServices s;
        targets->bindInformation(s);
        demand(placements_,"Hosted TakeCover needs placed vehicle occupancy");
        auto stations=originalAiServerStationInformation(world,actors,*placements_,vehicles);
        auto vehicleDangers=std::make_shared<std::map<uint32_t,AiTakeCoverInformation>>();
        s.resolve=[targets,stations,vehicles,vehicleDangers](uint32_t h)->const AiTakeCoverInformation*{
            const auto* source=stations(h);
            if(!source){vehicleDangers->erase(h);return nullptr;}
            auto& node=source->real?*source->real->object:source->known->object();
            auto* vehicle=vehicles(node);
            if(!vehicle)return targets->danger(h);
            auto& result=(*vehicleDangers)[h];
            if(result.real!=source->real||result.known!=source->known){
                static_cast<AiFireTargetInformation&>(result)=*source;
                result.unitIsOccupied=source->unitIsOccupied;
                result.lastFiredWeapon=[vehicle,h]{return vehicle->lastFiredWeapon(h);};
                result.sector=[vehicle,h]{return vehicle->sector(h);};
            }
            return &result;
        };
        auto* grids=world.sources().grids();demand(grids,"Cover search requires the published environment grids");
        targets->bindCoverSelection(s,sight,navigation_->pathfinding,*grids,[vehicles](uint32_t h,ObjectNode& node){
            auto* v=vehicles?vehicles(node):nullptr;return v?v->coverSelection(h,node):nullptr;
        });
        s.time=[&world]{return world.time();};
        s.terrainHeight=[&terrain](float x,float z){return terrain.facetedCollisionSurfaceAt(x,z).height;};
        s.incoming=&bot.incomingFire;s.hearing=&bot.hearing;
        s.enemies=[&bot]()->const auto&{return bot.classifiedVision.enemies;};
        s.isOrderedBehavior=[&bot](uint8_t id){return bot.orders().isOrderedBehavior(id);};
        s.isTakingOrders=[&bot]{return bot.morale().takingOrders();};
        s.orderList=[&bot](uint8_t id)->const auto&{return bot.orders().targets(id);};
        s.isOrderedObject=[&bot](uint32_t h,uint8_t id){return bot.orders().isOrderedObject(h,id);};
        s.orderedMemoryFactor=[&bot]{return bot.memory().orderedFactor;};
        s.radioValue=[this,&bot](unsigned channel){
            auto* radio=navigation_->capacity.radio();demand(radio,"TakeCover requires the published radio");
            return radio->strength(channel,bot.id());
        };
        s.lod=registered.lifecycle().schedule().lod;
        s.strategicEnabled=[&main]{return main.actionState().strategicEnabled!=0;};
        s.assignedStrategicObject=[this,&main,&bot,areas]()->const AiTakeCoverStrategicObject*{
            auto* roster=main.strategicRoster(bot.side);
            demand(roster,"TakeCover requires the bot's strategic roster");
            auto* area=navigation_->areas.areaById(roster->orderedObject(bot.id()));
            return area?&areas->at(area):nullptr;
        };
        auto& selection=targets->coverSelection();
        selection.assignedArea=[assigned=s.assignedStrategicObject]()->const AiStrategicAreaSpatial*{
            auto* object=assigned();return object?&object->area->spatial:nullptr;
        };
        selection.isOrderedObject=s.isOrderedObject;selection.orderedMemoryFactor=s.orderedMemoryFactor;
        return s;
    };
}
AiInfantryTakeCoverPlanServices AiServerSpawnBehaviorCatalog::onFootCoverPlan(AiRegisteredBot& registered,
        AiServerSoldierWorld& world,const AiInfantryTakeCoverBehaviorServices& urgency){
    auto& bot=registered.bot();
    demand(coverSight_&&actorMain_&&navigation_&&bot.movement&&urgency.selection&&urgency.selection->resolve,
        "Soldier TakeCover plan requires its movement, map and observer-side selection");
    auto& player=registered.lifecycle().player();auto* actor=player.soldier();
    demand(actor&&player.controlledObject()==&actor->state().object,"TakeCover plan requires the equipped soldier");
    auto& primary=world.primary();auto& object=actor->state().object;
    AiInfantryTakeCoverPlanServices p;
    p.conditions.sight=urgency.sight;p.conditions.lod=urgency.lod;p.conditions.side=urgency.side;
    p.conditions.objectAiIdentity=[sight=coverSight_](ObjectNode& o){return sight->objectIdentity(o);};
    p.navigation=&navigation_->pathfinding;p.worldMapSettings=&actorMain_->worldMapSettings();
    p.terrainHeight=urgency.terrainHeight;p.clearContext=[&bot]{bot.clearScriptContext();};
    p.look.information=&world.information();p.look.control=&primary.control(object);
    p.look.currentHandle=[&bot]{return bot.currentEquipment;};
    p.look.playerCamera=[this,&bot]{return bot.player().getCameraTransformation(camera_);};
    p.conditions.player=[camera=p.look.playerCamera]()->std::optional<AiConditionPlayer>{
        return AiConditionPlayer{[camera]{auto m=camera();demand(bool(m),"TakeCover lost its player's camera");return *m;},{}};
    };
    // The resulting plan and its conditions can outlive the behavior row at
    // equipment change. Keep the generation-resolver owner with its consumers.
    auto selection=std::make_shared<AiInfantryTakeCoverBehaviorServices>(urgency);
    auto& aim=p.conditions.aim;
    aim.information=p.look.information;aim.currentHandle=p.look.currentHandle;
    aim.control=p.look.control;aim.mobile=&primary.mobile(object);
    aim.resolve=[selection](uint32_t h)->const AiFireTargetInformation*{return selection->selection->resolve(h);};
    aim.spotted=[&bot](uint32_t h){return bot.vision.find(h);};
    p.resolveCover=[selection](uint32_t h)->std::optional<AiTakeCoverObjectAdmission>{
        const auto* view=selection->selection->resolve(h);
        if(!view)return {};
        return AiTakeCoverObjectAdmission{bool(view->physical),bool(view->cover),view->cover};
    };
    coverSight_->bindCoverSampling(p);
    AiGotoWaypointPlanServices motion;bot.movement->bind(motion,nullptr);
    p.pathProgress=&bot.movement->progress();p.pose=std::move(motion.pose);
    p.createMovement=std::move(motion.createMovement);p.sharedUniform=std::move(motion.sharedUniform);
    return p;
}

}

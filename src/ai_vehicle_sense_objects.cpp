// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_vehicle_sense_objects.hpp"
#include "ai_server_spawn_selection.hpp"
#include "ai_server_vehicle_positions.hpp"
#include "player_ownership.hpp"
namespace bf {
AiVehicleSenseObjects::AiVehicleSenseObjects(AiServerPlacedSpawnWorld& placed,AiLiveInformationWorld& live)
    :placed_(placed),live_(live){}
ObjectNode* AiVehicleSenseObjects::controlAncestor(ObjectNode* node)const{
    while(node&&!controlObjects_.count(node))node=node->parent;
    return node;
}
ObjectNode* AiVehicleSenseObjects::occupier(ObjectNode& node)const{
    auto* pco=controlAncestor(&node);demand(pco,"Unit has no player-control ancestor");
    auto* player=placed_.occupyingPlayer(*pco);
    if(!player)return nullptr;
    auto* soldier=player->soldier();
    demand(soldier&&soldier->seated()&&controlAncestor(soldier->state().object.parent)==pco,
        "Occupied PCO has no matching seated BFSoldier");
    return &soldier->state().object;
}
void AiVehicleSenseObjects::bindOccupants(std::function<const AiSenseObject*(ObjectNode&)> object,
        std::function<const AiSenseTargetInformation*(ObjectNode&,int)> related){
    soldierObject_=std::move(object);related_=std::move(related);
}
void AiVehicleSenseObjects::remove(VehicleCollisionGraph& graph){
    for(auto& node:graph.nodes){
        if(node->binding)meshes_.erase(node->binding->vertices);
        controlObjects_.erase(&node->object);
        auto it=bodies_.find(&node->object);
        if(it==bodies_.end())continue;
        identities_.erase(it->second.object.identity);bodies_.erase(it);
    }
}
void AiVehicleSenseObjects::bind(VehicleCollisionGraph& graph,AiServerVehiclePositions& owner){
    for(size_t i=0;i<graph.nodes.size();++i){
        auto& node=*graph.nodes[i];auto& o=node.object;
        if(graph.model.nodes.at(i).type=="playercontrolobject")controlObjects_.insert(&o);
        if(node.binding)meshes_.bind(*node.binding,node.mesh->collisionLods,graph.selections.at(graph.model.nodes[i].mesh));
        if(!owner.owns(o))continue;
        auto [it,inserted]=bodies_.try_emplace(&o);demand(inserted,"Duplicate vehicle sight identity");
        auto& body=it->second;auto& pos=owner.position(o);
        identities_.emplace(&pos,&pos);
        auto& ai=body.object;ai.identity=&pos;
        ai.side=[this,&o]{return live_.attached(o)->side;};
        ai.position=[&body,&o]()->const V3&{body.currentPosition=o.worldPosition();return body.currentPosition;};
        ai.information=[&owner,&o](int side){return owner.informationForSide(o,side);};
        ai.pluginFlags=[this,&o]{return live_.objectPluginFlags(o);};
        ai.unit=[&body]{return &body.unit;};
        body.unit.hasExposedSoldier=[&owner,&o]{return owner.unit(o).objectProperty().hasExposedSoldier;};
        body.unit.isOccupied=[this,&o]{auto* pco=controlAncestor(&o);demand(pco,"Unit has no player-control ancestor");
            return placed_.occupyingPlayer(*pco)!=nullptr;};
        body.unit.occupier=[this,&o]()->const AiSenseObject*{
            auto* soldier=occupier(o);if(!soldier)return nullptr;
            demand(bool(soldierObject_),"Missing exposed soldier AI association");return soldierObject_(*soldier);
        };
        ai.nextChild=[this,&pos](uint32_t& cursor)->const AiSenseObject*{
            if(cursor>=pos.secondaries.size()){cursor=UINT32_MAX;return nullptr;}
            return &bodies_.at(&pos.secondaries[cursor++]->object).object;
        };
        ai.firstChild=[this,&pos](uint32_t& cursor)->const AiSenseObject*{
            if(pos.secondaries.empty()){cursor=UINT32_MAX;return nullptr;}
            cursor=1;return &bodies_.at(&pos.secondaries.front()->object).object;
        };
        body.targetUnit.hasExposedSoldier=body.unit.hasExposedSoldier;
        body.targetUnit.occupier=[this,&o](int side)->const AiSenseTargetInformation*{
            auto* soldier=occupier(o);if(!soldier)return nullptr;
            demand(bool(related_),"Missing exposed soldier Information resolver");return related_(*soldier,side);
        };
    }
}
const AiSenseObject* AiVehicleSenseObjects::object(ObjectNode& o)const{
    auto i=bodies_.find(&o);return i==bodies_.end()?nullptr:&i->second.object;
}
const AiRealPositions::Position* AiVehicleSenseObjects::identity(const void* id)const{
    auto i=identities_.find(id);return i==identities_.end()?nullptr:i->second;
}
void AiVehicleSenseObjects::target(AiSenseTargetInformation& view,ObjectNode& object,AiKnownInformationWorld& known,uint32_t handle)const{
    const auto& body=bodies_.at(&object);
    view={&object,[this,&known,handle]{if(auto* real=live_.lookup(handle))return real->types;return known.lookup(handle)->types();},[&object]{return object.boundingRadius({});},
        [&object]{return object.worldPosition();},[&body]{return &body.targetUnit;}};
}
void AiVehicleSenseObjects::sample(const AiSenseTargetInformation& target,V3 eye,CollisionTraversalContext& traversal,
        const std::function<float()>& uniform,AiSoldierSensePoint& out){
    auto& body=bodies_.at(target.object);
    AiObjectSightSamplePoint hit;
    originalAiObjectSightSample({[&]{return target.object;},target.boundingRadius,body.object.position},eye,traversal,meshes_,workspace_,uniform,hit);
    out.local=hit.local;out.world=hit.world;
}
AiSoldierVisionResult originalAiRecheckObjectVision(const AiSenseTargetInformation& target,const AiSpottedObject& old,
        const AiVisionFrustum& frustum,V3 eye,const std::function<std::optional<int>()>& targetLod,
        std::array<ObjectNode*,3>& exclusions,int side,const AiSenseTargetServices& services){
    AiSoldierVisionResult result;
    const float radius=target.boundingRadius();
    result.insideFrustum=(target.object->flags&(1u<<25))&&frustum.containsSphere(target.position(),radius);
    auto lod=targetLod();const bool coarse=lod&&*lod>=1;
    if(!result.insideFrustum)return result;
    exclusions[1]=target.object;
    const auto* unit=target.unit();
    if(unit&&unit->hasExposedSoldier())if(auto* crew=unit->occupier(side))exclusions[2]=crew->object;
    auto visible=[&]{return !services.collideLine(eye,result.point.world,{exclusions,3},coarse,.75f,true);};
    result.point.world=target.position();
    result.visible=visible();
    if(result.visible||coarse)return result;
    result.point.local=old.localPoint;
    result.point.world=originalAiVisionWorldPoint(target.object->worldTransform(),result.point.local);
    result.visible=visible();
    if(!result.visible){
        services.objectSample(target,eye,result.point);
        result.visible=visible();
    }
    return result;
}
}

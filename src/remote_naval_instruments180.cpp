// SPDX-License-Identifier: GPL-3.0-or-later
#include "remote_naval_instruments180.hpp"
#include "network_client_level143.hpp"
#include "remote_actor_world143.hpp"
#include "object_template_registry.hpp"
#include "passive_vehicle_forces.hpp"
#include "terrain.hpp"

namespace bf {
namespace {
ObjectSimpleOwner136* occupiedStation(RemoteGameWorld& world){
    auto* player=world.localPlayer();
    if(!player||!player->alive())return nullptr;
    auto* node=player->controlState().controlled;
    if(!node||node==player->identity().defaultVehicle())return nullptr;
    auto* part=world.simpleOwner(*node);
    return part&&part->pco()&&part->definition()->pco?part:nullptr;
}
VehicleSubmarine submarineState(ObjectSimpleOwner136& part){
    const auto& source=*part.definition()->pco;
    SubmarineSettings settings;
    settings.position=source.submarinePosition;
    settings.maximumDepth=source.maximumDepth;
    settings.hudDepthModifier=source.submarineHudDepthModifier;
    settings.hudDirectionModifier=source.submarineHudDirModifier;
    if(source.submarineData){
        const auto& data=*source.submarineData;
        settings.oxygenUsage=data[0];settings.oxygenFill=data[1];settings.oxygenDamage=data[2];
        settings.periscopeMinimum=data[3];settings.periscopeMaximum=data[4];settings.depthDamage=data[6];
    }
    VehicleSubmarine state(settings);
    if(auto oxygen=part.pco()->field198)state.oxygen=*oxygen;
    state.elapsed=part.pco()->field1bc;
    return state;
}
float immersion(const ObjectSimpleOwner136& owner){
    if(auto* dynamic=owner.dynamicPhysics())return dynamic->underwater;
    if(auto* point=owner.pointPhysics())return point->underwater;
    return 0; // The static SimpleObject physics node's virtual returns zero.
}
}

void RemoteActorWorld143::updateSonar(ObjectNode& node,float seconds){
    auto* listener=localSonarListener?localSonarListener():nullptr;
    auto* control=listener&&listener->templateClass==0xc4c2?owner(*listener):nullptr;
    if(!control||!control->definition()->pco)return;
    const auto& station=*control->definition()->pco;
    if(!station.submarinePosition&&!station.sonarPosition)return;
    auto* sensor=owner(node);auto& state=*sensor->sonar();
    const auto source=node.worldPosition();
    auto& root=node.root();auto* rootOwner=owner(root);
    const int team=rootOwner&&rootOwner->pco()?rootOwner->pco()->team:-1;
    state.update(source,seconds,[&](const VehicleSonarState::EchoVisitor& answer){
        GridResults candidates;
        queryCollisionSphereGrid(world_->collisionBinary().root(),world_->collisionQuad(),
            state.definition->candidateRequest(source),candidates);
        for(auto* candidate:candidates){
            auto* target=candidate->owner;if(!target||target==&root)continue;
            auto* object=groundCollisionOwner(*target);
            if(!object||!object->directArmorState())continue;
            auto* receiver=firstObjectSonar(*target,traversal_);
            if(!receiver||(receiver->flags&0x1001)!=0x1000)continue;
            auto* peer=groundCollisionOwner(*receiver);
            if(!peer||!peer->sonar()||peer->sonar()->definition->scanForEnemySonars)continue;
            if(object->pco()&&object->pco()->team==team)continue;
            answer(receiver->worldPosition());
        }
    },[&](std::optional<float> modifier){sensor->playSonar(modifier);});
}

VehicleRadarInput remoteVehicleRadarInput(RemoteGameWorld& world,net::NetworkClientLevel143& level){
    VehicleRadarInput out;
    auto* control=occupiedStation(world);
    if(!control||!control->definition()->pco->sonarPosition)return out;
    auto& station=control->object();
    out.enabled=true;out.controlledPosition=station.worldPosition();out.controlledId=control->identity()->id;
    out.registeredPosition=[registry=&level.identities()](uint32_t id)->std::optional<V3>{
        if(auto* node=registry->registeredObject(id))return node->worldPosition();
        return {};
    };
    auto* node=vehicleSeatSonar(station,*level.constructionServices().common.traversal);
    auto* owner=node?world.simpleOwner(*node):nullptr;
    if(!owner||!owner->sonar())return out;
    auto& settings=*owner->sonar()->definition;
    auto position=node->worldPosition();
    auto& registry=level.worldObjects();
    GridResults results;
    queryCollisionSphereGrid(registry.collisionBinary().root(),registry.collisionQuad(),settings.candidateRequest(position),results);
    for(const auto* match:results){
        auto& target=*match->owner;
        if(&target==&station||target.parent)continue;
        auto* part=world.simpleOwner(target);
        if(part&&settings.sense(position,target.worldPosition(),part->directArmorState()!=nullptr))
            out.sensed.push_back({part->identity()->id,target.worldPosition()});
    }
    return out;
}

bool updateRemoteSubmarineHud(RemoteGameWorld& world,net::NetworkClientLevel143& level,SubmarineHud& hud,V3 view,const Terrain& terrain){
    auto* control=occupiedStation(world);
    if(!control||!control->definition()->pco->submarinePosition){hud.hide();return false;}
    auto& station=control->object();
    float wanted=0;
    for(auto* child=station.child(*level.constructionServices().common.traversal);child;child=child->sibling){
        if(child->templateClass!=0x9478)continue;
        if(auto* part=world.simpleOwner(*child);part&&part->floater())wanted=-part->floater()->waterHeightControl;
        break;
    }
    const auto pos=station.worldPosition();
    return hud.update(submarineState(*control),immersion(*control),wanted,station.worldTransform(),view,
        terrain.facetedCollisionSurfaceAt(pos.x,pos.z).height,terrain.waterLevel);
}
void finishRemoteSubmarineFrame(RemoteGameWorld& world,net::NetworkClientLevel143& level,float seconds){
    if(seconds<=0)return;
    const auto& updates=level.worldObjects().updateObjects();
    for(const auto& [id,node]:level.constructionServices().common.pco.manager->objects()){
        if(node->parent||(node->flags&0x4001)!=0x4000)continue;
        auto* part=world.simpleOwner(*node);
        if(!part||!part->pco()||!part->pco()->field198||!updates.count(id))continue;
        auto state=submarineState(*part);
        state.frame(seconds,false,immersion(*part),false,{},{});
        part->pco()->field198=state.oxygen;
        part->pco()->field1bc=state.elapsed;
    }
}
}

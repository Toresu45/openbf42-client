// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_server_passenger_frame.hpp"
#include "ai_server_spawn_selection.hpp"
#include "player_manager.hpp"
#include "player_ownership.hpp"
#include "vehicle_entry.hpp"
#include "vehicle_seat.hpp"
#include "server_numbered_seat.hpp"
#include "passive_vehicle_physics.hpp"
#include "object_initialization.hpp"
#include "jeep_live.hpp"
#include "vehicle_registered_weapons.hpp"
#include <set>
namespace bf {
namespace {
AiServerOccupiedStation currentStation(PlayerConstruction& player,PlayerManager& players,AiServerPlacedSpawnWorld& placed){
    auto* owner=player.nativeOwner();
    demand(players.findId(player.identity().id())==&player&&owner&&owner->bot&&player.isAi()&&owner->player.alive&&
        owner->soldier()&&owner->soldier()->seated()&&!owner->soldier()->dead()&&!owner->soldier()->removed()&&
        player.controlState().controlled==owner->controlledObject(),"Passenger phase requires its living registered BFPlayer and occupied PCO");
    auto station=placed.occupiedStation(*owner);
    demand(player.controlState().selectedCamera==&station.graph.nodes.at(station.position.camera)->object,
        "BFPlayer selected a different passenger camera");
    return station;
}
const char* missingControlledEquipment(const AiServerPlacedSpawnWorld& placed,VehicleCollisionGraph& graph,const VehiclePosition& seat){
    auto* body=placed.dynamics(graph);
    auto* passive=dynamic_cast<PassiveVehiclePhysics*>(body);
    if(!dynamic_cast<WillyGroundPhysics*>(body)&&!(passive&&(passive->ship()||passive->aircraft()||passive->tracked()||passive->stationary())))
        return "Driver needs an occupied engine or static emplacement provider";
    if(seat.cameras.empty()||seat.cameras.front()!=seat.camera||(seat.seatless&&seat.seat!=seat.owner))
        return "Station needs its registered cameras and original attachment";
    // Both admitted providers implement selected-owner physics/collision and
    // the disjoint ordinary remainder, including a static PCO's mobile child.
    bool armed=false;
    forEachMountedWeapon(graph,seat.owner,[&](size_t,const auto&){armed=true;});
    if(armed&&(!placed.localWorld()||!placed.localWorld()->supportsIndependentVehicleWeapons(graph,seat.owner)))
        return "Armed station needs its configured server weapons";
    static const std::set<std::string> supported={"playercontrolobject","engine","wing","floatingbundle","bundle","simpleobject",
        "lodobject","rotationalbundle","camera","seatobject","entrypoint","animatedbundle","spring","landinggear","sonarobject",
        "firearms","firearmsbundle","supplydepot"};
    for(size_t i=0;i<graph.nodes.size();++i){
        if(graph.modelIndex.controlOwner(i)!=seat.owner)continue;
        if(graph.model.nodes[i].type=="spawnpoint"){
            // SpawnPoint/BFSpawnPoint vtable+4c both select SimpleObject
            // 0x194c38. An attached object without its OWN Armor returns
            // before the lifetime branch. Spawn eligibility/transform reads
            // remain in the existing SoldierSpawnCatalog/server manager.
            if(graph.nodes[i]->object.parent&&!body->armor.count(i))continue;
            return "SpawnPoint normal update requires its root or own-Armor lifetime provider";
        }
        if(!supported.count(graph.model.nodes[i].type)){
            static thread_local std::string reason;
            const auto& node=graph.model.nodes[i];
            reason="Station needs an unbound subtree update: "+node.name+" ("+node.type+") in "+graph.model.name;
            return reason.c_str();
        }
    }
    return nullptr;
}
void updateSnapshotCamera(AiServerOccupiedStation& station,size_t index,float dt){
    auto& camera=station.registeredCameras.at(index);
    auto& object=station.graph.nodes.at(index)->object;
    if(!(object.flags&1)&&camera.normalUpdate(dt,object.flags,{},object.parent!=nullptr))
        originalSetObjectRelativeTransformation(object,camera.relative());
}
const char* missingPassenger(const VehicleCollisionGraph& graph,const VehiclePosition& seat){
    if(!(seat.owner!=0&&!seat.seatless&&seat.cameras.size()==1&&seat.cameras.front()==seat.camera&&
        graph.model.nodes.at(seat.owner).type=="playercontrolobject"&&
        graph.modelIndex.controlOwner(seat.camera)==seat.owner&&graph.modelIndex.controlOwner(seat.seat)==seat.owner))return "Expected a nested single-camera passenger PCO";
    unsigned entries=0;
    for(size_t i=0;i<graph.nodes.size();++i){
        if(graph.modelIndex.controlOwner(i)!=seat.owner)continue;
        const auto& node=*graph.nodes[i];const auto& source=graph.model.nodes[i];const auto& type=source.type;
        if(type=="entrypoint")++entries;
        if(!(i==seat.owner||(i==seat.camera&&type=="camera")||(i==seat.seat&&type=="seatobject")||
            type=="entrypoint"||(type=="animatedbundle"&&source.animatedSkin.empty()&&source.mesh.empty())))
            return "Passenger update requires a separate controller for its equipment";
        if(!(!node.object.destroyed&&!(node.object.flags&1)&&!node.mobile&&!node.hasResponse&&
            (!source.properties.count("destroyed")||source.scalar("destroyed")==0)&&
            (!source.properties.count("hasarmor")||source.scalar("hasarmor")==0)))return "Passenger update reached an inactive, damaged, armored or physical child";
    }
    // Successful EntryPoint::enter dereferenced its cached parent PCO. The single entry
    // therefore completed its one-time handleUpdate and cleared flag 0x1000 before boarding.
    return entries==1?nullptr:"Additional passenger EntryPoints require their own live update state";
}
}
const char* missingServerStationUpdate(const AiServerPlacedSpawnWorld& placed,VehicleCollisionGraph& graph,const VehiclePosition& seat){
    if(seat.owner!=0&&!missingPassenger(graph,seat))return nullptr;
    return missingControlledEquipment(placed,graph,seat);
}
void validateServerUnarmedPassenger(const VehicleCollisionGraph& graph,const VehiclePosition& seat){
    if(const char* reason=missingPassenger(graph,seat))throw std::runtime_error(reason);
}
void updateServerVehicleControlNode(VehicleDynamics& body,size_t i,bool driver,const VehicleTurretInput& input){
    if(auto* passive=dynamic_cast<PassiveVehiclePhysics*>(&body))passive->updateStationNode(i,driver,input);
    else static_cast<WillyGroundPhysics&>(body).updateStationNode(i,driver,input);
}
static bool updateOccupiedStation(PlayerConstruction& player,PlayerManager& players,AiServerPlacedSpawnWorld& placed,float dt,double gameTime,
        const AiServerSeatSwitch& switchSeat,const std::function<bool(PlayerConstruction&)>& useVehicle,
        const std::function<bool()>& continueOnFoot,bool alreadyEntered,std::optional<uint32_t> actionIndex){
    demand(dt==1.f/30,"Passenger input requires the original 30 Hz interval");
    auto before=currentStation(player,players,placed);
    auto& actions=player.identity().actions();
    auto& owner=*player.nativeOwner();auto& actor=*owner.soldier();
    auto seatTarget=[&](const AiPlayerInput& packet){
        return originalServerBotSeatTarget(packet,before.position,before.registeredPositions,[&](size_t i){
            return placed.pcoOccupied(before.graph.nodes.at(i)->object);
        });
    };
    const VehiclePosition* target=nullptr;bool useRequested=false;
    const auto* next=alreadyEntered?nullptr:actions.nextQueued();
    if(alreadyEntered||next){
        const auto packet=alreadyEntered?owner.aiInput:originalServerActionInput(next->payload);
        useRequested=!alreadyEntered&&packet.test(10);
        if(useRequested)demand(useVehicle&&continueOnFoot,"Vehicle Use requires the server exit and restored soldier input");
        for(unsigned i=0;i<packet.values.size();++i){
            if(i<=5||(i>=8&&i<=12)||(i>=14&&i<=24)||i==28||i==29)continue;
            if(packet.values[i]!=0)throw std::runtime_error("Vehicle command "+std::to_string(i)+" value "+
                std::to_string(packet.values[i])+" on "+before.graph.model.nodes.at(before.position.owner).name+
                " requires its original trigger and control handlers");
        }
        if(!useRequested)target=seatTarget(packet);
        if(target&&!switchSeat)throw std::runtime_error("Numbered seat switch requires its server exit and entry");
    }
    auto validateStation=[&](const VehiclePosition& seat){
        if(const char* reason=missingServerStationUpdate(placed,before.graph,seat))throw std::runtime_error(reason);
        return placed.dynamics(before.graph);
    };
    auto* body=useRequested?nullptr:validateStation(target?*target:before.position);
    if(!alreadyEntered)owner.aiInput=actions.consume().input;
    // Use runs before the numbered controls. Re-query the controlled object:
    // an accepted exit switches numbered buttons to soldier weapon slots.
    if(useRequested){
        if(useVehicle(player)){
            if(!actor.seated()){
                demand(player.controlState().controlled==&actor.state().object,"Successful exit did not restore the soldier");
                return continueOnFoot();
            }
            // Guided exit returned to its reserved firing PCO; the current
            // input continues through that actual controlled object below.
            target=nullptr;
        }else{
            target=seatTarget(owner.aiInput);
            demand(!target||bool(switchSeat),"Numbered seat switch requires its server exit and entry");
            body=validateStation(target?*target:before.position);
        }
    }
    const auto& requested=target?*target:before.position;
    if(target)switchSeat(player,*target);
    // checkPlayerTriggers can replace the controlled PCO before BFPlayer::handleInput.
    auto station=currentStation(player,players,placed);
    (void)requested;
    if(const char* reason=missingServerStationUpdate(placed,station.graph,station.position))throw std::runtime_error(reason);
    body=placed.dynamics(station.graph);
    const auto seatLook=station.position.seatless?SoldierSeatLook{}:
        SoldierSeatLook::load(station.graph.model.nodes.at(station.position.seat).properties);
    actor.setWorldTime(gameTime);actor.advanceVehicleMessages(dt);
    const auto& packet=owner.aiInput;
    VehicleTurretInput input=VehicleTurretInput::sample(packet);
    const bool freeLook=packet.test(11);
    if(station.camera.togglesMouseLook()){
        if(freeLook)input.yaw=input.pitch=input.roll=0;
        else input.lookX=input.lookY=0;
    }
    SoldierPreviewInput soldierInput{input.throttle,input.yaw,input.lookX,input.lookY};
    // PCO::handlePlayerInput forwards the packet to the seated soldier.
    // These bits still drive its animation graph while its parent owns movement.
    soldierInput.fire=packet.test(8);soldierInput.alternateFire=packet.test(23);
    soldierInput.jump=packet.test(9);soldierInput.walk=packet.test(12);
    soldierInput.prone=packet.test(28);soldierInput.crouch=packet.test(29);
    actor.updateMountedLook(soldierInput,seatLook);
    if(auto* world=placed.localWorld())
        world->inputIndependentVehicleWeapons(owner,station.graph,station.position.owner,
            station.graph.nodes.at(station.position.camera)->object.worldTransform(),actionIndex);
    if(station.position.owner==0&&body){
        auto* world=placed.localWorld();
        auto* flight=dynamic_cast<PassiveVehiclePhysics*>(body);
        if(world&&world->aircraftControlExtension&&flight&&flight->aircraft())
            world->aircraftControlExtension(*body,input,uint8_t(packet.enabled&15),dt);
    }
    // PCO::handlePlayerInput updates weapon deviation before collected input
    // children. Retain this callback's old PCO through synchronous guided
    // transfer; the new PCO receives only the later normal update this frame.
    for(auto& [index,camera]:station.registeredCameras){
        if(station.graph.modelIndex.controlOwner(index)!=station.position.owner)continue;
        if(body&&(body->removed()||body->destroyed(station.position.owner)))continue;
        if(body)body->sampleCameraNode(index,input,freeLook,packet.test(10),packet.test(9));
        else if(camera.input(input,freeLook,false,packet.test(10),packet.test(9)))
            originalSetObjectRelativeTransformation(station.graph.nodes.at(index)->object,camera.relative());
    }
    auto normal=currentStation(player,players,placed);
    const bool changed=&normal.graph!=&station.graph||normal.position.owner!=station.position.owner;
    auto& graph=normal.graph;body=placed.dynamics(graph);
    if(changed)input={}; // The new PCO has not received the old PCO's input callback.
    if(!body){
        // Older detached probes can project an ordinary, non-physical passenger.
        actor.updateMountedNormal(dt);
        updateSnapshotCamera(normal,normal.position.camera,dt);
        return true;
    }
    const auto control=normal.position.owner;
    if(auto* passive=dynamic_cast<PassiveVehiclePhysics*>(body))passive->inputStationRotations(control,input);
    else if(auto* car=dynamic_cast<WillyGroundPhysics*>(body))car->inputStationRotations(control,input);
    // performHandleUpdate visits the controlled PCO, its soldier, then its children.
    // Each nested PCO and BFSoldier owns its own player update.
    auto visit=[&](auto&& self,size_t index)->void{
        auto& object=graph.nodes[index]->object;
        body->updateArmorNode(index,dt);
        updateServerVehicleControlNode(*body,index,control==0,input);
        if(index==control)actor.updateMountedNormal(dt);
        for(auto* child=object.child(graph.context);child;child=child->sibling){
            if(child->flags&1||child->templateClass==playerControlTemplateClass||child->templateClass==0x9493)continue;
            self(self,graph.index(*child));
        }
    };
    visit(visit,control);
    return true;
}
bool originalServerPassengerInputAndNormal(PlayerConstruction& player,PlayerManager& players,AiServerPlacedSpawnWorld& placed,float dt,double gameTime,
        const AiServerSeatSwitch& switchSeat,const std::function<bool(PlayerConstruction&)>& useVehicle,const std::function<bool()>& continueOnFoot,std::optional<uint32_t> actionIndex){
    return updateOccupiedStation(player,players,placed,dt,gameTime,switchSeat,useVehicle,continueOnFoot,false,actionIndex);
}
bool originalServerNewStationInputAndNormal(PlayerConstruction& player,PlayerManager& players,AiServerPlacedSpawnWorld& placed,float dt,
        double gameTime,const AiServerSeatSwitch& switchSeat,std::optional<uint32_t> actionIndex){
    return updateOccupiedStation(player,players,placed,dt,gameTime,switchSeat,{},{},true,actionIndex);
}
void originalServerPassengerPhysics(PlayerConstruction& player,PlayerManager& players,AiServerPlacedSpawnWorld& placed){
    auto station=currentStation(player,players,placed);
    const auto owner=station.position.owner;
    if(owner!=0&&station.graph.playerPhysicsOrder(owner).empty())return;
    auto* hull=placed.dynamics(station.graph);
    demand(hull,"Controlled vehicle integration requires its dynamic hull");
    hull->integratePlayer(owner);
}
void originalServerPassengerCollisions(PlayerConstruction& player,PlayerManager& players,AiServerPlacedSpawnWorld& placed,
        const std::function<void(VehicleDynamics&)>& beginVehicle){
    auto station=currentStation(player,players,placed);
    const auto owner=station.position.owner;
    if(owner==0||!station.graph.playerCollisionOrder(owner).empty()){
        auto* hull=placed.dynamics(station.graph);
        demand(hull&&beginVehicle,"Controlled station collision requires its hull and shared contacts");
        beginVehicle(*hull);hull->collidePlayerOwner(owner);
    }
    // A lethal hull contact can synchronously release and detach the driver.
    // Exposed corpses still attached to their seat do need its updated pose.
    auto* actor=player.nativeOwner()->soldier();
    if(actor&&actor->seated())actor->refreshVehicleSeat();
}
}

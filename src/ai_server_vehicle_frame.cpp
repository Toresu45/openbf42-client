// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_server_vehicle_frame.hpp"
#include "ai_infantry_encounter_sight.hpp"
#include "ai_server_passenger_frame.hpp"
#include "ai_server_spawn_selection.hpp"
#include "jeep_live.hpp"
#include "player_manager.hpp"
#include <set>
namespace bf {
AiServerVehicleFrame::AiServerVehicleFrame(AiServerPlacedSpawnWorld& placed,JeepLiveWorld& world,PlayerManager& players)
    :placed_(placed),world_(world),players_(players){
    try{placed_.visitDynamics([this](VehicleDynamics& b){addVehicle(b);});}
    catch(...){while(!bodies_.empty())removeVehicle(*bodies_.back());throw;}
}
void AiServerVehicleFrame::addVehicle(VehicleDynamics& body){
    if(!placed_.borrowsVehicleBodies())
        demand(!body.sharedScenery&&!body.soldierContacts&&!body.destruction,"Vehicle already belongs to a simulation world");
    previousContacts_.push_back({body.sharedScenery,[this,p=&body](size_t node,float dt){world_.collisions.gatherVehicle(*p,node,dt);}});
    bodies_.push_back(&body);
    body.sharedScenery=&world_.scenery;
    body.soldierContacts.swap(previousContacts_.back().contacts);
    if(!placed_.borrowsVehicleBodies()){
        body.configureDamage(world_.damageMaterials);
        body.destruction=[](size_t){throw std::runtime_error("Server vehicle destruction requires the registered occupants and wreck lifecycle");};
    }
}
std::vector<VehicleDynamics*> AiServerVehicleFrame::removedBodies()const{
    std::vector<VehicleDynamics*> removed;
    for(auto* b:bodies_)if(b->removed())removed.push_back(b);
    return removed;
}
void AiServerVehicleFrame::removeVehicle(VehicleDynamics& body){
    auto it=std::find(bodies_.begin(),bodies_.end(),&body);
    demand(it!=bodies_.end(),"Removing unknown server vehicle");
    auto previous=previousContacts_.begin()+std::distance(bodies_.begin(),it);
    body.soldierContacts.swap(previous->contacts);
    body.sharedScenery=previous->scenery;
    if(!placed_.borrowsVehicleBodies()){body.destruction={};body.configureDamage(nullptr);}
    controlled_.erase(&body);previousContacts_.erase(previous);bodies_.erase(it);
}
AiServerVehicleFrame::~AiServerVehicleFrame(){
    while(!bodies_.empty())removeVehicle(*bodies_.back());
}
void AiServerVehicleFrame::normal(){
    controlled_.clear();
    auto* local=placed_.localWorld();
    auto* humanBody=local&&local->driving()?&local->occupiedDynamics():nullptr;
    const auto humanSeat=humanBody?local->occupiedControlNode():std::nullopt;
    // The player phase has already visited every occupied station. Several
    // PCOs can share a body while owning disjoint ordinary child updates.
    std::map<VehicleDynamics*,std::set<size_t>> occupied;
    if(humanBody)occupied[humanBody].insert(*humanSeat);
    for(const auto* player:players_.players()){
        auto* owner=player->nativeOwner();
        if(!owner||!owner->player.alive||!owner->soldier()||!owner->soldier()->seated())continue;
        auto station=placed_.occupiedStation(*owner);
        auto* b=placed_.dynamics(station.graph);
        demand(b&&occupied[b].insert(station.position.owner).second,"Multiple players control one vehicle station");
    }
    for(auto* b:bodies_){
        if(auto selected=occupied.find(b);selected!=occupied.end()){
            const auto& seats=selected->second;
            // Entries mark every occupied PCO with separate physics and frequency 10
            // (disablePhysics 0x41838c). The ordinary remainder skips all marked
            // nodes, including a second gunner sharing a driver's hull.
            const size_t physical=seats.count(0)?0:b==humanBody?*humanSeat:*seats.begin();
            controlled_.emplace(b,physical);
            for(size_t i=0;i<b->graph.nodes.size();++i){
                if(b->graph.nodes[i]->object.flags&1)continue;
                const auto owner=b->graph.modelIndex.controlOwner(i);
                if(owner&&seats.count(*owner))continue;
                b->updateArmorNode(i,1.f/30);
                updateServerVehicleControlNode(*b,i,false,{});
            }
            continue;
        }
        b->updateArmor(1.f/30);
        b->input(false,0,0);
    }
    // Temporary projectiles made by the AI weapon initializers are destroyed
    // through the ordinary object manager, including their child graphs.
    world_.weaponUpdateWorld();
}
void AiServerVehicleFrame::integrate(){
    // PhysicsNodeManager inserts each mobile at the list head. The explicit
    // player phase has already integrated the controlled primary subtree.
    world_.projectileIntegrate();
    for(auto it=bodies_.rbegin();it!=bodies_.rend();++it){
        if(auto owner=controlled_.find(*it);owner!=controlled_.end())(*it)->integrateWorldRemainder(owner->second);
        else (*it)->integrate(false);
    }
}
void AiServerVehicleFrame::prepareGrids(AiInfantryEncounterSight& sight){
    world_.scenery.beginFrame();
    for(auto* b:bodies_){
        placed_.refreshEntryCuller(b->graph);
        sight.refreshPlacedVehicle(b->graph);
    }
}
void AiServerVehicleFrame::notifyGridAi(AiLiveInformationWorld& live){
    // The second mover-map walk follows spatial updates and precedes contact gathering.
    for(auto* b:bodies_){
        if(!b->graph.nodes.front()->mobile)continue;
        auto& root=b->graph.nodes.front()->object;
        if(!(root.flags&1)&&(root.flags&ObjectNode::rootFlag)&&(root.flags&0x00600002)&&live.attached(root))
            live.positionChanged(root);
    }
}
void AiServerVehicleFrame::collide(){
    // Response registration appends. All ordinary contacts are gathered before
    // the first body is solved, including contacts between different hulls.
    world_.projectileGatherPoints();
    for(auto* b:bodies_){
        world_.scenery.beginVehicle();world_.collisions.beginVehicle(*b);
        if(auto owner=controlled_.find(b);owner!=controlled_.end())b->gatherWorldRemainder(owner->second);
        else b->gatherWorld();
    }
    world_.projectileGatherBodies();
    world_.projectileSolvePoints();
    for(auto* b:bodies_){
        if(auto owner=controlled_.find(b);owner!=controlled_.end())b->solveWorldRemainder(owner->second);
        else b->solveWorld();
    }
    world_.projectileSolveBodies();
}
void AiServerVehicleFrame::finish(){
    // Explicit player contacts use the same grids and callback bindings as
    // the ordinary remainder, before the once-per-hull frame tail.
    if(auto* local=placed_.localWorld();local&&local->driving()){
        auto& body=local->occupiedDynamics();
        world_.scenery.beginVehicle();world_.collisions.beginVehicle(body);
        body.collidePlayerOwner(*local->occupiedControlNode());
    }
    for(auto* b:bodies_)b->finishFrame();
    world_.projectileFinish();
    ++world_.ticks;
}
}

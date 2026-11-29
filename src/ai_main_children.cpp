// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_main_children.hpp"
namespace bf {
AiCollisionHandlerOwner::Publication::Publication(AiMainChildGlobals& g,AiCollisionHandlerOwner* value):globals(g){
    globals.collision=value;
}
AiCollisionHandlerOwner::Publication::~Publication(){globals.collision=nullptr;}
AiCollisionHandlerOwner::AiCollisionHandlerOwner(AiMainChildGlobals& globals,
    const std::function<int32_t()>& maximumBots,std::function<V3(const ObjectNode&)> absolutePosition):publication_(globals,this){
    projectiles_=std::make_unique<AiBotProjectileSlots>(maximumBots,std::move(absolutePosition));
}
AiCollisionHandlerOwner::~AiCollisionHandlerOwner(){
    // Concrete slots are freed in ascending order before the base clears its
    // global. Actual gameplay projectiles remain owned by the game world.
    projectiles_.reset();
}
AiBotProjectileSlots& AiCollisionHandlerOwner::projectiles(){
    demand(bool(projectiles_),"AICollisionHandler slot table not constructed");return *projectiles_;
}
const AiBotProjectileSlots& AiCollisionHandlerOwner::projectiles()const{
    demand(bool(projectiles_),"AICollisionHandler slot table not constructed");return *projectiles_;
}
AiPathfindingOwner::PrimaryPublication::PrimaryPublication(AiMainChildGlobals& g,AiPathfindingOwner* value):globals(g){
    globals.pathfinding=value;
}
AiPathfindingOwner::PrimaryPublication::~PrimaryPublication(){globals.pathfinding=nullptr;}
AiPathfindingOwner::SetupPublication::SetupPublication(AiMainChildGlobals& g,AiPathfindingSetupInterface* value):globals(g){
    globals.pathfindingSetup=value;
}
AiPathfindingOwner::SetupPublication::~SetupPublication(){globals.pathfindingSetup=nullptr;}
AiPathfindingOwner::AiPathfindingOwner(AiMainChildGlobals& globals,Vfs& vfs,std::string prefix,
    AiWorldMapBits bits,AiAStarRandom random):primaryPublication_(globals,this),setupInterface_{*this},
    setupPublication_(globals,&setupInterface_){
    setup_=std::make_unique<AiPathfindingSetup>(vfs,std::move(prefix),bits.x,bits.z);
    resources_=std::make_unique<AiAStarPool>(std::move(random));
    setup_->bindAStarResources(*resources_);
}
AiPathfindingOwner::~AiPathfindingOwner(){
    // Original D1 calls clearMaps before disposing resource/list storage, then
    // setup-base followed by primary-base destruction. Native setup owns its
    // map data and arrays together. Native AStar owners also free live searches
    // rather than reproduce the retail pair-vector's leaked raw pointees.
    setup_.reset();
    resources_.reset();
}
AiPathfindingSetup& AiPathfindingOwner::setup(){
    demand(bool(setup_),"AIPathfinding setup not constructed");return *setup_;
}
const AiPathfindingSetup& AiPathfindingOwner::setup()const{
    demand(bool(setup_),"AIPathfinding setup not constructed");return *setup_;
}
AiAStarPool& AiPathfindingOwner::resources(){
    demand(bool(resources_),"AIPathfinding resource storage not constructed");return *resources_;
}
const AiAStarPool& AiPathfindingOwner::resources()const{
    demand(bool(resources_),"AIPathfinding resource storage not constructed");return *resources_;
}
AiPathfindingSetup& AiPathfindingSetupInterface::setup()const{return owner.setup();}
}

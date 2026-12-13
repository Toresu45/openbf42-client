// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_hosted_bot_lives.hpp"
#include "ai_strategic_side.hpp"
#include "player_manager.hpp"

namespace bf {
namespace {
// SAI::BotInfo::remove 0x6289cc, removeAssigned(true) and free(true).
void removeMember(AiStrategicBotInfo& info,AiStrategicSide& side,const AiStrategicAreaRegistry& areas){
    const int id=info.bot->id();
    const unsigned team=unsigned(side.side()-1);
    auto* present=areas.areaById(info.presentObject);
    if(auto* assigned=areas.areaById(info.assignedObject)){
        demand(present,"Assigned bot lost its present strategic area");
        demand(assigned->assignedUnits.at(team).erase(info.bot->id())==1,"Missing assigned strategic unit");
        demand(side.assignedOrAvailable().erase(info.bot->id())==1,"Missing committed strategic unit");
        info.assignedObject=-1;info.field14=0;
    }else if(present&&side.assignedOrAvailable().count(id)){
        const int available=info.bot->id();
        info.assignedObject=-1;
        if(!present->availableAttackers.at(team).erase(available))present->availableDefenders.at(team).erase(available);
        side.assignedOrAvailable().erase(available);
        side.activeUnits().insert(info.bot->id());
    }
    if(present)present->presentUnits.at(team).erase(id);
    side.activeUnits().erase(id);
}
}
AiHostedBotLives::AiHostedBotLives(AiServerSoldiers& world,PlayerManager& players,RespawnClock& clock,
        ConquestState& conquest,const PlayerControlServices& controls,const AiStrategicAreaRegistry& areas,
        decltype(registered_) registered,decltype(side_) side,decltype(camera_) camera,AiServerPlacedSpawnWorld& placed)
    :world_(world),players_(players),respawn_(clock),conquest_(conquest),controls_(controls),areas_(areas),
     registered_(std::move(registered)),side_(std::move(side)),camera_(std::move(camera)),placed_(placed){}
AiHostedBotLives::~AiHostedBotLives(){
    for(auto* p:players_.players())if(auto* owner=p->nativeOwner())if(owner->soldier())owner->soldier()->observeDeath({});
    for(auto& actor:previous_)retire(*actor);
}
void AiHostedBotLives::observe(SoldierPlayerOwner& owner){
    owner.soldier()->observeDeath([this,&owner]{killed(owner);});
}
void AiHostedBotLives::killed(SoldierPlayerOwner& owner,bool endGame){
    if(!owner.player.alive)return;
    auto& p=*players_.findId(owner.player.id);
    auto& actor=*owner.soldier();
    auto& camera=camera_(**p.controlState().defaultCamera);
    const auto controlled=owner.controlledObject()->worldTransform();
    const auto speed=actor.seated()?placed_.rootBody(placed_.occupiedStation(owner).graph).linear.velocity:actor.state().physics.velocity;
    PlayerFreeCamera::validateDeath(controlled,speed);
    respawn_.killed(owner.player);
    auto& inventory=world_.inventoryWorld();
    if(inventory.playerScored)inventory.playerScored(owner.player.id,owner.player.team,endGame?4u:actor.deathScoreEvent());
    inventory.dropIndependentPlayerKit(owner);
    SoldierDeathCamera placement;placement.begin(controlled,speed,{0,0,0});
    camera.object().setRootAbsoluteTransformation(placement.objectTransformation());
    if(actor.seated()){
        auto complete=placed_.releaseDeadStation(p,camera.object(),controls_,world_.soldiers.time());
        if(complete)inventory.deferObjectRemoval(reinterpret_cast<uintptr_t>(&actor.state().object),std::move(complete));
    }else{
        PlayerControlTransitions::setVehicle(p,&camera.object(),-1,controls_);
    }
    world_.actors.releaseDeadCrew(owner);
    camera.enter(&p,false,[this](auto& player,auto* object,int id){
        PlayerControlTransitions::setVehicle(player,object,id,controls_);
    });
    conquest_.playerDied(owner.player.team,true);
    auto* side=side_(owner.player.team);
    AiStrategicRosterProviders providers;
    providers.removeFromAreas=[&,side](auto& info){removeMember(info,*side,areas_);};
    registered_(owner.player.id).lifecycle().killed([side]{return side!=nullptr;},providers);
}
void AiHostedBotLives::clearRoundPlayer(SoldierPlayerOwner& owner){
    if(!owner.player.alive)return;
    // killPlayer(false), never ordinary damage: end-game skips the armor hit.
    killed(owner,true);
    auto* object=owner.controlledObject();demand(object,"Ended AI player lost its default camera");
    auto pose=object->worldTransform();pose.columns[3]=simd::float4{0,0,0,1};
    object->setRootAbsoluteTransformation(pose);
}
void AiHostedBotLives::teleport(SoldierPlayerOwner& owner,const AiSpawnEnvironment& environment,
        const std::function<void()>& transfer){
    auto* side=side_(owner.player.team);demand(side,"Ship teleport lost its strategic side");
    auto& registered=registered_(owner.player.id);
    AiStrategicRosterProviders p;
    p.removeFromAreas=[&](auto& info){removeMember(info,*side,areas_);};
    side->roster().teleport(int(registered.lifecycle().index()),side->side(),environment,p,
        [&](int group){players_.findId(owner.player.id)->setSpawnGroup(group);},transfer);
}
void AiHostedBotLives::retire(SoldierPreview& actor){
    world_.inventoryWorld().collisions.removeSoldier(actor);
    world_.soldiers.remove(actor.state().object);
    if(world_.actors.owns(actor))world_.actors.remove(actor);
}
void AiHostedBotLives::destroyExpired(SoldierPreview& actor){
    if(auto complete=placed_.destroyExpiredSoldier(actor))
        world_.inventoryWorld().deferObjectRemoval(reinterpret_cast<uintptr_t>(&actor.state().object),std::move(complete));
}
void AiHostedBotLives::retain(SoldierPlayerOwner&,std::unique_ptr<SoldierPreview> actor){
    demand(actor&&actor->dead(),"Hosted respawn must retain the previous dead soldier");
    actor->observeDeath({});actor->observeHandWeaponInput({});actor->observeWeaponAnimation({});actor->observeWeaponVisual({});
    if(actor->removed())destroyExpired(*actor);
    if(actor->objectDestructionComplete())retire(*actor);
    else previous_.push_back(std::move(actor));
}
std::vector<SoldierPreview*> AiHostedBotLives::retained()const{
    std::vector<SoldierPreview*> actors;
    for(auto& life:previous_)if(!life->removed())actors.push_back(life.get());
    return actors;
}
void AiHostedBotLives::normal(double time){
    ordinary_.clear();
    for(auto iter=previous_.begin();iter!=previous_.end();){
        if((*iter)->removed())destroyExpired(**iter);
        if((*iter)->objectDestructionComplete()){retire(**iter);iter=previous_.erase(iter);}
        else {if(!(*iter)->removed())ordinary_.push_back(iter->get());++iter;}
    }
    for(auto* p:players_.players())if(!p->alive()){
        auto* actor=p->nativeOwner()->soldier();
        if(actor&&actor->objectDestructionComplete()&&world_.actors.owns(*actor))retire(*actor);
        else if(actor&&actor->dead()){
            if(actor->removed())destroyExpired(*actor);
            else ordinary_.push_back(actor);
        }
    }
    std::sort(ordinary_.begin(),ordinary_.end(),[](auto* a,auto* b){return a->worldGridObjectId()<b->worldGridObjectId();});
    for(auto* actor:ordinary_){
        if(actor->playerSimulationPending())actor->releasePlayerSimulation();
        actor->setWorldTime(time);actor->updateRetainedNormal(1.f/30);
        // SimpleObject0x194db0/194f64 dispatches destruction in this normal
        // update, before the subsequent grid and response-chain queries.
        if(actor->removed())destroyExpired(*actor);
    }
}
void AiHostedBotLives::integrate(){for(auto i=ordinary_.rbegin();i!=ordinary_.rend();++i)(*i)->integrateRetained();}
void AiHostedBotLives::collide(){
    for(auto* actor:ordinary_)actor->gatherRetainedContacts([this,actor](float dt){world_.inventoryWorld().collisions.gatherSoldier(*actor,dt);});
    for(auto* actor:ordinary_)actor->solveRetainedContacts();
}
}

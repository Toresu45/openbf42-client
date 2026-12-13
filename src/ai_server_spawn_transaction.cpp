// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_server_spawn_transaction.hpp"
#include "conquest.hpp"
#include "player_construction.hpp"
namespace bf {
namespace {
void validateNewActor(const SoldierPreview& actor,const IndependentSoldierSpawn& request){
    demand(actor.healthEnabled()&&actor.projectileGeometry()&&actor.canBeginPlayerSimulation()&&
        !actor.dead()&&actor.frames()==0,"Server factory returned an incomplete or previously simulated soldier");
    auto world=actor.state().object.worldTransform();
    for(unsigned column=0;column<4;++column)
        demand(simd::all(world.columns[column]==request.creationWorld.columns[column]),
            "Server actor creation changed the supplied spawn pose");
}
}
bool originalServerReSpawnBot(SoldierPlayerOwner& owner,const SoldierSpawnCatalog& catalog,const AiServerReSpawnServices& s){
    auto& player=owner.player;
    if(!player.alive||!player.requestedGroup)return false;
    auto clear=[&]{player.requestedGroup=0;return false;};
    const auto found=catalog.groups.find(player.requestedGroup);if(found==catalog.groups.end())return clear();
    const auto& group=found->second;
    auto active=[&](size_t index,bool bot){const auto& point=catalog.points.at(index);
        if(!point.active)return false;
        demand(bool(s.pointInputs),"reSpawn requires actual point eligibility");
        return originalSpawnPointActive(point,s.pointInputs(point,group.team),bot);
    };
    // 3f2980 passes false to getActive even for an AI player. The subsequent
    // getSpawnPoint passes isAi: these scans have different authored gates.
    if(!group.active||group.disableHumans||std::none_of(group.points.begin(),group.points.end(),[&](size_t i){return active(i,false);})||group.team!=player.team)return clear();
    std::vector<size_t> points;for(auto i:group.points)if(active(i,owner.bot))points.push_back(i);
    if(points.empty())return clear();
    demand(bool(s.random),"reSpawn requires the shared rand stream");
    const auto random=s.random();demand(random<=0x7fff,"reSpawn rand exceeds original range");
    const auto& point=catalog.points.at(points[random%points.size()]);
    demand(owner.soldier()&&owner.controlledObject(),"Living reSpawn lost its existing soldier/control");
    if(owner.controlledObject()!=&owner.soldier()->state().object){demand(bool(s.exitVehicle),"reSpawn requires exitVehicle(false)");s.exitVehicle();}
    player.alive=false;
    demand(bool(s.pointWorld)&&bool(s.reposition),"reSpawn requires the current marker and soldier pose setters");
    const auto marker=s.pointWorld(point);
    s.reposition(placementTransform(marker.columns[3].xyz,originalSoldierSpawnAngles(marker)));
    player.requestedGroup=0;player.lastVehicleToggle=-9999;
    if(point.parachute){demand(bool(s.parachute),"reSpawn requires the soldier parachute action");s.parachute();}
    else if(point.enterOnSpawn||(owner.bot&&point.aiEnterOnSpawn)){demand(bool(s.enterAtSpawn),"reSpawn requires forced marker entry");s.enterAtSpawn();}
    demand(bool(s.publishReSpawn),"reSpawn requires event recipient dispatch");s.publishReSpawn();
    player.alive=true;
    if(owner.bot){demand(bool(s.spawned),"reSpawn requires BotManager notification");s.spawned();}
    return true;
}
bool originalServerSpawnBot(SoldierPlayerOwner& owner,const SoldierSpawnCatalog& catalog,const ConquestState* conquest,
    const AiServerSpawnTransactionServices& services){
    auto& player=owner.player;
    demand(owner.bot&&!player.alive,"Server bot spawn requires a registered unspawned player");
    if(services.canonicalPlayer)
        demand(services.canonicalPlayer->nativeOwner()==&owner&&services.canonicalPlayer->isAi(),
            "Server spawn reached a different BFPlayer owner");
    if(player.requestedGroup==0||player.team==0)return false;
    if(conquest&&conquest->tickets().at(size_t(player.team))<=0)return false;
    auto skin=catalog.soldierTemplates.find(player.team);
    const std::string soldierName=skin==catalog.soldierTemplates.end()?"USSoldier":skin->second;
    if(services.canonicalPlayer)services.canonicalPlayer->setSpawnTemplateName(soldierName);
    auto clearRequest=[&]{player.requestedGroup=0;return false;};
    auto found=catalog.groups.find(player.requestedGroup);
    if(found==catalog.groups.end())return clearRequest();
    const auto& group=found->second;
    auto pointActive=[&](size_t i){
        const auto& point=catalog.points.at(i);
        if(!point.active)return false;
        demand(bool(services.pointInputs),"Server spawn requires point eligibility from the actual world");
        return originalSpawnPointActive(point,services.pointInputs(point,group.team),true);
    };
    // The outer group call short-circuits on the first active point. Even
    // a subsequently rejected wrong-team group performs that first scan.
    if(!group.active||group.disableBots||
        std::none_of(group.points.begin(),group.points.end(),pointActive)||group.team!=player.team)
        return clearRequest();
    std::vector<size_t> eligible;
    for(auto i:group.points)if(pointActive(i))eligible.push_back(i);
    if(eligible.empty())return clearRequest();
    demand(bool(services.random),"Server spawn requires the shared rand stream");
    const auto random=services.random();demand(random<=0x7fff,"Server spawn rand exceeds original 15-bit range");
    const auto index=eligible[random%eligible.size()];const auto& point=catalog.points.at(index);
    if(conquest)for(size_t n=0;n<conquest->catalog().points.size();++n){
        if(conquest->catalog().points[n].spawnGroup==player.requestedGroup&&
            conquest->points().at(n).team!=player.team)return clearRequest();
    }
    demand(bool(services.pointWorld),"Server spawn requires the selected point's current transform");
    const M4 pointWorld=services.pointWorld(point);
    IndependentSoldierSpawn request;request.playerId=player.id;request.team=player.team;
    demand(owner.requestedKit.has_value(),"Server spawn requires the BFPlayer's requested KitType");
    request.kitIndex=*owner.requestedKit;request.pointIndex=index;request.soldierTemplate=soldierName;
    auto kit=catalog.kits.find({player.team,request.kitIndex});
    if(kit!=catalog.kits.end())request.kitTemplate=kit->second;
    request.creationWorld=placementTransform(pointWorld.columns[3].xyz,originalSoldierSpawnAngles(pointWorld));
    if(point.vehicle>=0){
        demand(bool(services.pointVelocity),"Mounted spawn requires root point velocity");
        request.inheritedVelocity=services.pointVelocity(point,pointWorld.columns[3].xyz);
    }
    demand(bool(services.create),"Server spawn requires the authored soldier factory");
    auto fresh=services.create(request);if(!fresh)return clearRequest();
    validateNewActor(*fresh,request);
    if(owner.soldier())demand(bool(services.retain),"Server respawn requires previous corpse ownership");
    if(auto old=owner.replaceOwnedSoldier(std::move(fresh)))services.retain(owner,std::move(old));
    demand(bool(services.entered),"Server spawn requires original soldier entry and control ownership");
    services.entered(owner);
    if(services.canonicalPlayer)demand(owner.controlledObject()==&owner.soldier()->state().object,
        "Original soldier entry failed to publish actual BFPlayer control");
    player.alive=true;
    // Original kit lookup can fail after soldier creation and alive publication.
    demand(owner.requestedKit.has_value(),"Server Kit pickup lost the registered BFPlayer request");
    kit=catalog.kits.find({player.team,*owner.requestedKit});
    if(kit==catalog.kits.end())return false;
    demand(bool(services.equip),"Server spawn requires the actual Kit factory and pickup");
    services.equip(owner,kit->second);
    player.remaining=-9999;player.lastVehicleToggle=-9999;
    if(point.parachute){
        owner.soldier()->finishParatrooperSpawn();
    }else if(point.enterOnSpawn||point.aiEnterOnSpawn){
        demand(bool(services.enterAtSpawn),"Server spawn requires the original forced vehicle toggle");
        services.enterAtSpawn(owner);
    }else{
        auto& soldier=*owner.soldier();
        soldier.finishRootSpawn(originalSoldierSpawnPosition(soldier.state().object.worldTransform()),request.inheritedVelocity);
    }
    player.requestedGroup=0;
    demand(bool(services.spawned),"Server spawn requires BotManager alive notification");
    services.spawned(owner);
    return true;
}
}

// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_spawner.hpp"
#include "soldier_lifecycle.hpp"
#include "binary.hpp"
#include "console_arguments.hpp"
#include "original_object_template_methods160.hpp"
#include <cmath>
#include <sstream>
#include <utility>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
template<class T>T number(const std::string& text){T out;std::string rest;std::istringstream in(text);demand(bool(in>>out)&&!(in>>rest),"Invalid ObjectSpawner number");return out;}
float scalar(const std::string& text){auto out=number<float>(text);demand(std::isfinite(out),"Nonfinite ObjectSpawner property");return out;}
bool boolean(const std::string& text){auto out=number<int>(text);demand(out==0||out==1,"Unresolved ObjectSpawner boolean");return out!=0;}
float distance(simd::float3 a,simd::float3 b){
    auto d=a-b;float square=std::fma(d.x,d.x,d.y*d.y);square=std::fma(d.z,d.z,square);
    return std::fabs(float(std::sqrt(double(square))));
}
}
simd::float4x4 originalSpawnerVehiclePose(const M4& spawner,V3 worldOffset) {
    // ObjectSpawner::spawnObject 0x151a04..0x151d68 calls the same angle
    // extraction as the soldier spawn path. createObjectOnAllClients then
    // applies setRotation to a new basis, including for a moving ship spawner.
    return placementTransform(spawner.columns[3].xyz+worldOffset,originalSoldierSpawnAngles(spawner));
}
bool ObjectSpawnerDefinition::command(const std::string& property,const std::string& args) {
    const auto key=originalObjectTemplateMember(property);
    if(key=="spawndelay"||key=="setspawndelay")minDelay=maxDelay=scalar(args);
    else if(key=="minspawndelay")minDelay=scalar(args);
    else if(key=="maxspawndelay")maxDelay=scalar(args);
    else if(key=="spawndelayatstart")delayAtStart=boolean(args);
    else if(key=="timetolive")timeToLive=scalar(args);
    else if(key=="distance")distance=scalar(args);
    else if(key=="radius")radius=scalar(args);
    else if(key=="usebuttonradius")useButtonRadius=scalar(args);
    else if(key=="damagewhenlost")damageWhenLost=scalar(args);
    else if(key=="team"){
        const auto words=originalConsoleArguments(args);
        originalConsoleArgumentCount(words.size(),0,1);
        if(!words.empty())team=static_cast<int32_t>(number<uint32_t>(words.front()));
    }
    else if(key=="nrofobjecttospawn")numberToSpawn=number<int>(args);
    else if(key=="maxnrofobjectspawned"){
        auto count=number<int>(args);demand(count>=0,"Negative ObjectSpawner capacity");maxSpawned=unsigned(count);
    }else if(key=="holdobject")holdObject=boolean(args);
    else if(key=="teamonvehicle")teamOnVehicle=boolean(args);
    else if(key=="effectonspawn")effectOnSpawn=canonical(args);
    else if(key=="spawnoffset"){
        auto text=args;for(auto& c:text)if(c=='/')c=' ';std::istringstream in(text);std::string extra;float x,y,z;
        demand(bool(in>>x>>y>>z)&&!(in>>extra)&&std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z),"Invalid ObjectSpawner offset");
        spawnOffset={x,y,z};
    }else if(key=="objecttemplate"||key=="setobjecttemplate"){
        const auto words=originalConsoleArguments(args);
        const bool explicitSide=key=="setobjecttemplate";
        originalConsoleArgumentCount(words.size(),explicitSide?2:0,explicitSide?2:1);
        if(words.empty())return true; // The property getter leaves the declaration intact.
        // The one-argument setter supplies zero at 0x823b48. Both setters
        // reach the same unsigned map::insert at 0x152774.
        const uint32_t side=explicitSide?number<uint32_t>(words.front()):0;
        templates.emplace(side,canonical(words.back()));
    }else return false;
    return true;
}
float objectSpawnerDelay(const ObjectSpawnerDefinition& d,int players,int maximum) {
    demand(maximum>0&&players>=0,"Unresolved original player capacity/count");
    const float ratio=float(players)/float(maximum),weight=1.f-ratio,span=d.maxDelay-d.minDelay;
    return std::fma(weight,span,d.minDelay);
}
ObjectSpawnerState::ObjectSpawnerState(ObjectSpawnerDefinition d,int players,int maximum):definition(std::move(d)) {
    demand(definition.maxSpawned<=1000000,"ObjectSpawner capacity exceeds native allocation boundary");
    slots.resize(definition.maxSpawned);slotLife.resize(definition.maxSpawned,definition.timeToLive);
    team=teamOnStart=definition.team;reset(players,maximum);
}
void ObjectSpawnerState::setTeam(int value,unsigned state) {
    team=value;if(state==3){delay=-1;teamOnStart=value;}
}
void ObjectSpawnerState::setActive(bool value,int players,int maximum) {
    active=value;demand(delay.has_value(),"Uninitialized inactive ObjectSpawner delay");
    if(*delay!= -1.f)delay=objectSpawnerDelay(definition,players,maximum);
}
void ObjectSpawnerState::reset(int players,int maximum) {
    active=definition.active;lastSpawned.reset();remaining=definition.numberToSpawn;holding=definition.holdObject;team=teamOnStart;
    for(auto& id:slots)id.reset();for(auto& life:slotLife)life=definition.timeToLive;
    if(active)delay=definition.delayAtStart?objectSpawnerDelay(definition,players,maximum):-1.f;
    // Original reset preserves the use-trigger and group ID.
}
void ObjectSpawnerState::created(int players,int maximum) {
    if(remaining>0)--remaining;delay=objectSpawnerDelay(definition,players,maximum);
}
void ObjectSpawnerState::adoptInitial(size_t slot,Identity id,int players,int maximum) {
    demand(slot<slots.size()&&!slots[slot],"Invalid initial ObjectSpawner slot");
    slots[slot]=lastSpawned=id;created(players,maximum);holding=definition.holdObject;
}
void ObjectSpawnerState::frame(float dt,const Calls& calls) {
    demand(std::isfinite(dt)&&dt>=0,"Invalid ObjectSpawner frame interval");
    if(!calls.frameEnabled||!calls.server||!active||remaining==0)return;
    demand(delay.has_value()&&bool(calls.lookup),"ObjectSpawner frame lacks resolved state");
    bool firstEmpty=true;
    for(auto& id:slots) {
        if(id){auto object=calls.lookup(*id);if(!object||(object->armorDestroyed&&*object->armorDestroyed))id.reset();continue;}
        if(!firstEmpty)continue;firstEmpty=false;
        if(*delay>0){
            bool advance=!lastSpawned;
            if(lastSpawned){auto object=calls.lookup(*lastSpawned);
                if(!object){lastSpawned.reset();advance=true;}
                else advance=(object->armorDestroyed&&*object->armorDestroyed)||distance(calls.position,object->position)>definition.radius;
            }
            if(advance)*delay-=dt;
        }else{
            if(lastSpawned)if(auto object=calls.lookup(*lastSpawned);object&&object->armorDestroyed&&*object->armorDestroyed&&distance(calls.position,object->position)<definition.radius){
                demand(bool(calls.retire),"ObjectSpawner requires nearby wreck retirement");calls.retire(*lastSpawned);
            }
            if(definition.useButtonRadius>0&&!useTriggered)continue;
            std::optional<Identity> spawned;
            if(auto selected=definition.templates.find(team);selected!=definition.templates.end()){
                demand(bool(calls.create),"ObjectSpawner has no live object factory");spawned=calls.create(selected->second,team);
                if(spawned){created(calls.players,calls.maxPlayers);if(calls.afterCreate)calls.afterCreate(*spawned,team);}
            }
            holding=definition.holdObject;id=lastSpawned=spawned;
        }
    }
    if(calls.afterSlots)calls.afterSlots();useTriggered=false;
}
}

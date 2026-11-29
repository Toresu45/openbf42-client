// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "remote_actor_world143.hpp"
#include "remote_vehicle_body175.hpp"
#include "object_engine149.hpp"
#include "object_initialization.hpp"
#include "object_rotational149.hpp"
#include "object_selection.hpp"
#include "player.hpp"

namespace bf {
// Mutable marine component state beyond the rotational, motor and pose
// fields already saved by the common vehicle history.
struct RemoteMarineWingState {
    RateVehicleAxis pitch;
    float regulator,excess;
    M4 force;
};
struct RemoteMarineFloatState {
    RateVehicleAxis pitch;
    float input,height,sinkingOffset;
};
struct RemoteMarineState {
    std::optional<RemoteMarineWingState> wing;
    std::optional<RemoteMarineFloatState> floater;
};
inline RemoteMarineState captureRemoteMarineState(ObjectSimpleOwner136& part){
    RemoteMarineState state;
    if(auto* w=part.wing())state.wing=RemoteMarineWingState{w->pitch,w->regulatorInput,w->excessInput,w->forceBasis};
    if(auto* f=part.floater())state.floater=RemoteMarineFloatState{f->pitch,f->sampledPitch,f->waterHeightControl,f->sinkingOffset};
    return state;
}
inline void restoreRemoteMarineState(ObjectSimpleOwner136& part,const RemoteMarineState& state){
    if(state.wing){
        auto& w=*part.wing();const auto& s=*state.wing;
        w.pitch=s.pitch;w.regulatorInput=s.regulator;w.excessInput=s.excess;w.forceBasis=s.force;
    }
    if(state.floater){
        auto& f=*part.floater();const auto& s=*state.floater;
        f.pitch=s.pitch;f.sampledPitch=s.input;f.waterHeightControl=s.height;f.sinkingOffset=s.sinkingOffset;
    }
}
inline bool sampleRemoteMarinePart(ObjectSimpleOwner136& part,const AiPlayerInput& input,const VehicleTurretInput& controls){
    if(auto* motor=part.engine()){
        auto* ship=std::get_if<ShipVehicleEngine>(&motor->drive);
        if(!ship)return false;
        ship->input(controls);return true;
    }
    if(!part.wing()&&!part.floater())return false;
    auto& rot=*part.rotational();const auto& d=*part.definition()->rotational;
    for(unsigned axis=0;axis<3;++axis){
        const float value=d.maximumSpeed[axis]!=0?input.get(d.input[axis]):0;
        rot.inputs[axis]=part.criticallyDamaged()?float(.2*double(value)):value;
    }
    return true;
}
inline bool updateRemoteMarinePart(ObjectNode& node,ObjectSimpleOwner136& part,float dt){
    auto* rot=part.rotational();
    if(auto* w=part.wing()){
        w->pitch.angle=rot->angles.y;w->pitch.speed=rot->speeds.y;w->excessInput=rot->excess.y;
        const auto pose=w->inputUpdate(node.parent->worldTransform(),part.wingRestPose(),dt,rot->inputs.y);
        rot->angles.y=w->pitch.angle;rot->speeds.y=w->pitch.speed;rot->excess.y=w->excessInput;
        originalSetObjectRelativeTransformation(node,pose);return true;
    }
    if(auto* f=part.floater()){
        f->pitch.angle=rot->angles.y;f->pitch.speed=rot->speeds.y;f->sampledPitch=rot->inputs.y;
        f->normalUpdate(dt,node.parent!=nullptr);rot->angles.y=f->pitch.angle;rot->speeds.y=f->pitch.speed;
        return true;
    }
    if(auto* motor=part.engine())if(auto* ship=std::get_if<ShipVehicleEngine>(&motor->drive)){
        ship->update(dt);return true;
    }
    return false;
}
inline bool applyRemoteMarinePart(RemoteActorWorld143& actors,ObjectNode& root,ObjectNode& node,
        ObjectSimpleOwner136& part,VehicleRootPhysics& body,CollisionTraversalContext& traversal,
        float waterLevel,uint8_t frames,V3 wind){
    PassiveVehicleForce force;const auto start=root.worldPosition();
    if(auto* motor=part.engine()){
        auto* ship=std::get_if<ShipVehicleEngine>(&motor->drive);if(!ship)return false;
        body.engineWake(ship->state.rpm,frames);
        force=ship->physics(node.worldTransform(),body.linear.velocity,waterLevel);force.wake=false;
    }else if(auto* wing=part.wing()){
        force=wing->physics(root.worldTransform(),node.parent->worldTransform(),part.wingRestPose(),
            node.relativeTransform().columns[3].xyz,body.linear.velocity,body.angular.velocity,Player::gravity,waterLevel,wind);
    }else if(auto* f=part.floater()){
        const auto* parent=actors.owner(*node.parent)->dynamicPhysics();
        force=f->physics(node.worldPosition(),waterLevel,body.sleepiness,
            [&]{return remoteVehiclePhysicsBounds175(*node.parent,traversal);},parent->drag,parent->mass,
            rootTangentSpeed(node.worldPosition(),start,body.linear.velocity,body.angular.velocity).y,Player::gravity);
    }else return false;
    if(force.wake)body.sleepiness=frames;
    if(force.apply)body.angular.addAcceleration(body.linear,force.point-start,force.acceleration);
    part.dynamicPhysics()->sleepiness=body.sleepiness;
    return true;
}
}

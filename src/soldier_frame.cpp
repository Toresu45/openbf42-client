// SPDX-License-Identifier: GPL-3.0-or-later
#include "soldier_frame.hpp"
#include "binary.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
bool finite(simd::float3 v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
void observe(const SoldierFrameCalls& calls,SoldierFrameStage stage){if(calls.observe)calls.observe(stage);}
}
void applyRootSoldierLandRequest(RootSoldierFrame& state,simd::float3 speed) {
    demand(!state.object.parent,"Soldier land request requires a root object");
    demand(finite(speed),"Nonfinite soldier movement request");
    demand(simd::all(state.centerOfMass==simd::float3{0,0,0}),"Offset center of mass requires original input torque path");
    // BFSoldier::handlePlayerInput 0xd8b00..0xd8bd4, no-jump branch.
    // The collision count is read BEFORE this frame's collision phase. Do not
    // replace it with grounded, grip flags or the last frame's contact count.
    if(state.response.count==0)for(unsigned i=0;i<3;++i) {
        float acceleration=speed[i]*0.75f;
        state.physics.acceleration[i]+=acceleration;
    }
    // 0xd9014..0xd9028 -> ResponsePhysics::setSurfacePositionalSpeed.
    state.response.surfaceSpeed=speed;
}
void applyRootSoldierJumpRequest(RootSoldierFrame& state,simd::float3 speed,float fps) {
    demand(!state.object.parent,"Soldier jump requires a root object");
    demand(simd::all(state.centerOfMass==simd::float3{0,0,0}),"Offset center of mass requires original input torque path");
    auto acceleration=soldierJumpAcceleration(speed,state.support.normal,fps);
    state.physics.acceleration+=acceleration;
    // 0xd8ad0..0xd8af8, then 0xd9014..0xd9028. Preserve signed zero and
    // preceding force accumulators; the no-jump 0.75 branch is not run.
    state.response.surfaceSpeed=speed*0.0f;
}
void applyRootSoldierSwimRequest(RootSoldierFrame& state,simd::float3 speed) {
    demand(!state.object.parent&&finite(speed),"Invalid root swimming request");
    // handlePlayerInput 0xd8e0c..0xd8ec4. IN ADDITION to the ordinary no-jump
    // force, using the flags captured before this input's state transitions.
    demand(simd::all(state.centerOfMass==simd::float3{0,0,0}),"Unresolved swimming torque");
    state.physics.acceleration+=speed*5.0f;
}
void integrateRootSoldierFrame(RootSoldierFrame& state,const SoldierNodeParameters& p) {
    demand(!state.object.parent&&(state.object.flags&ObjectNode::rootFlag),"Unresolved soldier root hierarchy");
    demand((state.object.flags&0x04000000)||p.dragBounds.has_value(),"Missing resolved soldier drag geometry");
    demand(std::isfinite(p.simulationFps)&&p.simulationFps>0&&std::isfinite(p.gravity)&&
        std::isfinite(p.gravityModifier)&&std::isfinite(p.drag)&&std::isfinite(p.mass)&&p.mass>0&&finite(p.wind),"Invalid resolved soldier node parameters");
    demand(simd::all(state.physics.rotationalFriction==simd::float3{0,0,0}),"Nonzero torque requires original rotational solver");
    demand(simd::all(state.angularVelocity==simd::float3{0,0,0})&&simd::all(state.angularAcceleration==simd::float3{0,0,0})&&
        simd::all(state.centerOfMass==simd::float3{0,0,0}),"Unresolved soldier angular motion or center of mass");
    const float dt=1.0f/p.simulationFps;
    if(!(state.object.flags&1)) {
        // Root BFSoldier skips automatic sleep-count decay at 0x360a8..0x360e0.
        // The explicit sleep state still gates integration at 0x3624c..0x3626c.
        if(state.sleeping()) {
            state.physics.velocity=state.physics.acceleration=state.physics.friction={0,0,0};
            state.physics.finishRotationalFriction(); // 0x362a4..0x362f4.
        } else {
            state.physics.position=state.object.worldPosition();
            if(p.drag>0) {
                if(state.object.flags&0x04000000)state.physics.applySimpleDrag(p.wind,.1f,1,p.drag,p.mass);
                else {
                    auto matrix=state.object.worldTransform();
                    state.physics.applyAdvancedDrag(p.wind,{matrix.columns[0].xyz,matrix.columns[1].xyz,matrix.columns[2].xyz},
                        p.dragBounds->minimum,p.dragBounds->maximum,state.underWater,p.drag,p.mass);
                }
            }
            state.physics.updatePosition(dt,[&](auto position){state.object.setPhysicsPosition(position);});
            state.physics.position=state.object.worldPosition();
            // With angular velocity, acceleration and torque all zero, the
            // rotational branch makes no pose write and reaches this tail.
            state.physics.finishRotationalFriction();
            state.physics.queueGravity(p.gravity,p.gravityModifier);
        }
    }
 }
namespace {
SingleObjectResponseCalls rootSoldierResponseCalls(RootSoldierFrame& state,const SoldierNodeParameters& p,const SoldierFrameCalls& calls) {
    SingleObjectResponseCalls responseCalls;
    responseCalls.setCollisionChecked=[&](uint32_t value){state.checkedStamp=value;};
    responseCalls.isSleeping=[&]{return state.sleeping();};
    responseCalls.objectContacts=[&](float step){observe(calls,SoldierFrameStage::ObjectContacts);calls.objectContacts(step);};
    responseCalls.terrainContacts=[&](float step){observe(calls,SoldierFrameStage::TerrainContacts);calls.terrainContacts(step);};
    responseCalls.solveImpulse=[&] {
        observe(calls,SoldierFrameStage::Impulse);
        state.response.solveRootSoldierImpulse(p.simulationFps,[&](auto delta) {
            // Solve uses a fresh object position, including contact-callback writes.
            state.object.setPhysicsPosition(state.object.worldPosition()+delta);
            state.physics.position=state.object.worldPosition();
        },[&](auto acceleration){state.physics.acceleration+=acceleration;});
    };
    responseCalls.addFriction=[&] {
        observe(calls,SoldierFrameStage::Friction);
        SoldierResponse::FrictionCalls apply;
        apply.friction=[&](auto acceleration) {
            state.physics.position=state.object.worldPosition();
            state.physics.addFriction(state.physics.position,acceleration);
        };
        apply.resistance=[&](auto acceleration){state.physics.acceleration+=acceleration;};
        apply.wake=[&]{state.sleepiness=p.framesBeforeSleep;};
        state.response.frictionResponse(p.gravity,p.simulationFps,state.sleepiness,apply);
    };
    return responseCalls;
}
}
void solveRootSoldierResponse(RootSoldierFrame& state,const SoldierNodeParameters& p,const SoldierFrameCalls& calls) {
    if((state.object.flags&1)||!(state.object.flags&0x200))return;
    auto response=rootSoldierResponseCalls(state,p,calls);
    response.solveImpulse();response.addFriction();
}
void advanceRootSoldierFrame(RootSoldierFrame& state,const SoldierNodeParameters& p,const SoldierFrameCalls& calls) {
    demand(bool(calls.worldCollision)&&bool(calls.objectContacts)&&bool(calls.terrainContacts),"Incomplete soldier frame providers");
    integrateRootSoldierFrame(state,p);
    observe(calls,SoldierFrameStage::Integrated);
    const float dt=1.f/p.simulationFps;
    const uint32_t stamp=calls.worldCollision(dt);
    observe(calls,SoldierFrameStage::WorldCollision);
    collideRootSoldierFrame(state,p,stamp,calls);
}
void collideRootSoldierFrame(RootSoldierFrame& state,const SoldierNodeParameters& p,uint32_t stamp,const SoldierFrameCalls& calls) {
    demand(bool(calls.objectContacts)&&bool(calls.terrainContacts),"Incomplete player collision providers");
    auto response=rootSoldierResponseCalls(state,p,calls);
    dispatchSingleObjectResponse({state.object.flags,true,true},1.f/p.simulationFps,stamp,response);
}
}

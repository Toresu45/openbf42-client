// SPDX-License-Identifier: GPL-3.0-or-later
#include "soldier_ladder.hpp"
#include "collision_transform.hpp"
#include "binary.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
using V3=simd::float3;using M4=simd::float4x4;
V3 localPosition(V3 p,const SoldierLadderGeometry& ladder) {
    auto world=ladder.transformation();
    return originalTransformDirection(originalRigidInverse(world),p-world.columns[3].xyz);
}
M4 attachedPose(M4 body,const SoldierLadderGeometry& ladder,float& lateral) {
    auto out=ladder.transformation();out.columns[3].xyz=ladderClosestPosition(body.columns[3].xyz,lateral,ladder);return out;
}
}
V3 ladderClosestPosition(V3 p,float& lateral,const SoldierLadderGeometry& ladder) {
    // 0xe06fc..0xe09cc. Keep local Y, clamp local X within the geometry,
    // and use the fixed original local-Z body offset. No terrain snapping.
    auto local=localPosition(p,ladder);const bool first=lateral==-4711.0f;
    if(!first)local.x=lateral;
    float minimum=ladder.bounds.minimum.x+.4f,maximum=ladder.bounds.maximum.x-.4f;
    if(local.x<minimum)local.x=minimum;else if(local.x>maximum)local.x=maximum;
    if(first)lateral=local.x;
    local.z=-.47999998927116394f;
    auto world=ladder.transformation();return originalTransformDirection(world,local)+world.columns[3].xyz;
}
void SoldierLadder::collision(const SoldierLadderGeometry* geometry,unsigned material) {
    // handleCollision 0xdea4c..0xdea90: both the material AND collision group.
    if(!target&&geometry&&geometry->available()&&material>=192&&material<=195){target=geometry;contactMaterial=material;}
}
SoldierLadder::Result SoldierLadder::input(M4 body,V3 cachedForward,float throttle,bool jump,
    float pitch,const std::string& state,const std::function<float(float,float)>& ground) {
    demand(std::isfinite(throttle)&&std::isfinite(pitch)&&bool(ground),"Invalid ladder input");
    Result result{body,cachedForward,throttle,jump};bool leave=false;
    if(target&&!target->available()){
        // Native lifetime guard for the incomplete object-destruction manager.
        // Do not query freed nodes, teleport to a removed ladder or manufacture
        // a carrier velocity/exit impulse. Resume ordinary unmounted movement.
        target=nullptr;contactMaterial=0;lateral=-4711;excludesLadders=false;result.invalidated=true;
    }
    if(target) {
        if(std::abs(throttle)<.001f)result.throttle=0;
        if(contactMaterial>0) {
            if(result.throttle>0) {
                auto direction=target->transformation().columns[2].xyz;
                float dot=direction.y*cachedForward.y;dot=std::fma(direction.x,cachedForward.x,dot);dot=std::fma(direction.z,cachedForward.z,dot);
                auto p=body.columns[3].xyz;float height=target->transformation().columns[3].y;
                if(ground(p.x,p.z)-p.y<.47999998927116394f&&
                    ((height>p.y&&dot>.800000011920929f)||(height<p.y&&dot<-.800000011920929f))) {
                    contactMaterial=0;result.entered=true;excludesLadders=true;
                    // Entering from above moves the body down two world units.
                    if(double(dot)<-.8){result.world.columns[3].y-=2;result.world=attachedPose(result.world,*target,lateral);}
                }
            }
            if(contactMaterial>0){target=nullptr;result.throttle=throttle;}
        } else leave=state=="StopClimbing"||jump;
        if(target&&contactMaterial==0) {
            result.world=attachedPose(result.world,*target,lateral);
            result.poseWritten=true;
            if(result.throttle!=0){if(pitch<0)result.throttle=-1;if(pitch>0)result.throttle=1;}
            result.forward=target->transformation().columns[1].xyz;
            const auto& activeState=result.entered?std::string("Lb_ClimbLadder1"):state;
            auto p=result.world.columns[3].xyz;auto local=localPosition(p,*target);
            if(local.y<target->bounds.minimum.y+1.600000023841858f&&result.throttle<0)leave=true;
            if(local.y>target->bounds.maximum.y-.800000011920929f) {
                if(result.throttle>0&&activeState!="Lb_ClimbLadderExit"&&activeState!="StopClimbing")leave=true;
                if(activeState=="Lb_ClimbLadderExit"||activeState=="Lb_ClimbLadderEnd1")result.throttle=1;
            }
            if(result.throttle<0&&ground(p.x,p.z)-p.y>.5f)leave=true;
        }
    } else excludesLadders=false;
    if(leave) {
        excludesLadders=false;
        if(target&&localPosition(result.world.columns[3].xyz,*target).y>target->bounds.maximum.y-.800000011920929f) {
            // stopClimbing 0xe1728..0xe18b0: up two WORLD units then one
            // current body-forward vector onto the landing.
            auto forward=result.world.columns[2].xyz;result.world.columns[3].y+=2;
            result.world=attachedPose(result.world,*target,lateral);result.world.columns[3].xyz+=forward;
        }
        target=nullptr;contactMaterial=0;lateral=-4711.0f;
        result.exited=true;result.jump=false;result.forward=cachedForward;
    }
    contactMaterial=0;return result;
}
}

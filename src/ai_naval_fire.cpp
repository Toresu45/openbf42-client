// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_naval_fire.hpp"
#include <cmath>
#include <limits>
#pragma STDC FP_CONTRACT OFF
namespace bf {
bool AiIndirectFireSight::clear(const AiWeaponTemplate& weapon,float worldGravity,V3 start,V3 target,
    const std::function<double()>& time,const std::function<V3()>& weaponPosition,const std::function<bool(V3,V3)>& blocked){
    demand(weapon.initialized&&time&&weaponPosition&&blocked,"Indirect fire sight requires the actual weapon, clock and collision world");
    aimer_.drag=weapon.drag;
    aimer_.speed=weapon.exitVelocity;
    aimer_.gravity=worldGravity*weapon.gravityModifier;
    const V3 relative=target-start;
    aimer_.addTargetSample(relative,V3{},float(time()-.1f));
    aimer_.addTargetSample(relative,V3{},time());
    V3 direction{},predicted{};
    if(!aimer_.firingDirection(time(),.5f,true,direction,predicted))return false;
    const float length2=std::fma(float(direction.z),float(direction.z),
        std::fma(float(direction.x),float(direction.x),float(direction.y*direction.y)));
    const float epsilon=std::numeric_limits<float>::epsilon();
    if(!(std::fabs(length2-1.f)<epsilon)){
        if(std::fabs(length2)<epsilon)direction=V3{};
        else direction*=1.f/float(std::sqrt(double(length2)));
    }
    // 0x671a0c..0x671ae0 reconstructs the two rays using the weapon's
    // current position and world gravity; only the preceding solver uses
    // projectile-specific gravity and drag.
    const float halfFlight=*aimer_.verticalExtreme();
    const V3 displacement=(direction*weapon.exitVelocity)*halfFlight;
    V3 middle=weaponPosition()+displacement;
    middle.y+=.5f*((worldGravity*halfFlight)*halfFlight);
    return !blocked(start,middle)&&!blocked(middle,target);
}
AiFire2dMode originalAiFire2dMode(bool mobile,float distance,float maxRange,
    bool spottedAndVisible,const std::function<bool()>& hasIndirectLineOfFire){
    if(!(double(distance)>.95*double(maxRange))){ // ble at 0x681aa4 also takes unordered.
        if(spottedAndVisible)return AiFire2dMode::Spotted;
        demand(bool(hasIndirectLineOfFire),"Fire2d requires the Environment's indirect sight test");
        if(hasIndirectLineOfFire())return AiFire2dMode::Indirect;
    }
    return mobile?AiFire2dMode::Approach:AiFire2dMode::NoShot;
}
}

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_damage.hpp"
namespace bf {
// BFSoldier's ObstacleTemplate contact branch applies to the original template
// type, not to an arbitrary mesh material or a name containing "wire".
struct SoldierObstacleProfile {
    float slowDownMod=.4000000059604645f; // BFSoldierTemplate ctor, 0xdcffc.
    ArmorParameters armor;
    static SoldierObstacleProfile load(const std::string& commonSoldierData);
};
class SoldierObstacleContacts {
    bool pendingSlowdown_=false;
    float slowDownMod_=.4000000059604645f;
    std::optional<ArmorState> armor_;
public:
    size_t contacts=0,damageEvents=0;
    void configure(const SoldierObstacleProfile&);
    // Called at the original handleCollision notification point. A false
    // return suppresses the response impulse; notifications are speed-gated
    // by checkObjectVsObject, not by this method.
    bool contact(uint64_t object,float damage,simd::float3 hitPlace={0,0,0});
    // The contact flag is consumed once, AFTER signed movement-byte updates
    // and BEFORE both velocity axes and the speed cap (0xd8658..0xd8670).
    float consumeMovementScale();
    // Original Armor::update collision-list phase. Soldier death animation,
    // periodic hazards and respawn remain outside this bounded projection.
    void updateCollisionHistory(float dt);
    const ArmorState* armor() const {return armor_?&*armor_:nullptr;}
    ArmorState* armor() {return armor_?&*armor_:nullptr;}
};
}

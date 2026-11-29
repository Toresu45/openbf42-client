// SPDX-License-Identifier: GPL-3.0-or-later
#include "barbed_wire.hpp"
#include <cmath>
#include <sstream>
namespace bf {
SoldierObstacleProfile SoldierObstacleProfile::load(const std::string& script) {
    SoldierObstacleProfile out;unsigned seen=0;bool block=false;
    std::istringstream lines(script);std::string line;
    while(std::getline(lines,line)) {
        std::istringstream tokens(line);std::string key;tokens>>key;key=canonical(key);
        if(key=="beginrem"){block=true;continue;}if(key=="endrem"){block=false;continue;}if(block||key=="rem")continue;
        float* value=nullptr;
        if(key=="objecttemplate.hitpoints"){value=&out.armor.hitpoints;seen|=1;}
        else if(key=="objecttemplate.maxhitpoints"){value=&out.armor.maxHitpoints;seen|=2;}
        else if(key=="objecttemplate.damagemod")value=&out.armor.damageMod;
        else if(key=="objecttemplate.slowdownmod"||key=="objecttemplate.setslowdownmod")value=&out.slowDownMod;
        else if(key=="objecttemplate.hasarmor") {
            int enabled;std::string extra;
            demand(bool(tokens>>enabled)&&!(tokens>>extra)&&enabled==1,"Soldier obstacle health requires original armor");seen|=4;
        }
        if(value){std::string extra;demand(bool(tokens>>*value)&&!(tokens>>extra)&&std::isfinite(*value),"Invalid soldier obstacle setting");}
    }
    demand(seen==7&&out.armor.hitpoints>0&&out.armor.maxHitpoints>0&&out.armor.damageMod==1,
        "Missing or unsupported soldier obstacle settings");
    return out;
}
void SoldierObstacleContacts::configure(const SoldierObstacleProfile& p) {
    demand(std::isfinite(p.slowDownMod),"Invalid soldier obstacle slowdown");
    slowDownMod_=p.slowDownMod;armor_.emplace(p.armor);pendingSlowdown_=false;contacts=damageEvents=0;
}
bool SoldierObstacleContacts::contact(uint64_t object,float damage,simd::float3 hitPlace) {
    demand(object!=0&&std::isfinite(damage),"Invalid soldier obstacle contact");
    pendingSlowdown_=true;++contacts;
    // 0xde980..0xde9b0: one direct damage call per Armor collision-list entry.
    // Keep this distinct from speed/material-scaled ordinary collision damage.
    if(armor_&&!armor_->collisions.contains(object)) {
        armor_->collisions.add(object);++damageEvents;armor_->environmentalDamage(damage,hitPlace);
    }
    return false;
}
float SoldierObstacleContacts::consumeMovementScale() {
    const float result=pendingSlowdown_?slowDownMod_:1;pendingSlowdown_=false;return result;
}
void SoldierObstacleContacts::updateCollisionHistory(float dt) {
    if(armor_)armor_->collisions.update(dt);
}
}

// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_vehicle_urgency.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#pragma STDC FP_CONTRACT OFF

namespace bf {
namespace {
using Services=AiVehicleUrgencyServices;
using Info=AiVehicleScoreInformation;
using Strength=std::array<float,6>;

Info requireInfo(const Services& s,uint32_t h){
    const auto info=s.resolve(h);
    if(!info||info->handle!=h)throw std::runtime_error("Vehicle score requires a valid Information generation");
    return *info;
}

size_t category(int n){
    if(n<0||n>=6)throw std::runtime_error("Vehicle score Physical category exceeds battle strength array");
    return size_t(n);
}

void addCrew(Strength& total,const Strength& crew,float scale){
    for(size_t i=0;i<total.size();++i)total[i]=std::fma(scale,crew[i],total[i]);
}

bool validateDirection(const Services& s,uint32_t candidate,AiDirection direction){
    const float squared=std::fma(direction[2],direction[2],std::fma(direction[0],direction[0],direction[1]*direction[1]));
    if(std::abs(squared-1.f)>=0x1p-23f){
        if(std::abs(squared)<0x1p-23f)return false;
        const float inverse=1.f/float(std::sqrt(double(squared)));
        for(float& axis:direction)axis*=inverse;
    }
    return s.canAim(candidate,direction);
}

float combat(const Services& s,const Info& candidate,bool different){
    const auto spotted=s.spotted();
    const AiDirection origin=s.position(candidate.handle);
    const auto hull=candidate.primary?candidate:requireInfo(s,s.primaryInformation(candidate.handle));
    bool hasMobile=false,needsDirection=true;
    if(candidate.primary){
        hasMobile=candidate.mobile;
        needsDirection=!hasMobile;
    }else if(hull.unit&&s.current!=hull.handle&&s.occupied(hull.handle)){
        hasMobile=hull.mobile;
        needsDirection=false;
    }

    const size_t ownClass=category(s.strengthType(candidate.handle));
    const bool exposed=s.exposedSoldier(candidate.handle);
    const size_t soldierClass=exposed?category(s.soldierStrengthType()):0;
    const auto threat=[&](const Strength& strength){
        return exposed?std::max(strength[ownClass],strength[soldierClass]):strength[ownClass];
    };

    Strength combined{};
    if(candidate.handle!=s.current||!different)combined=s.battle(candidate.handle);
    const float crewWeight=candidate.primary&&!(candidate.flags&0x10u)?.9f:.4f;
    if(!candidate.primary&&(hull.handle!=s.current||!different)&&s.occupied(hull.handle))
        addCrew(combined,s.battle(hull.handle),.4f);
    s.visitChildren(hull.handle,[&](uint32_t child){
        if(!s.resolve(child))return false;
        if(child!=candidate.handle&&(child!=s.current||!different)&&s.occupied(child))
            addCrew(combined,s.battle(child),crewWeight);
        return true;
    });

    const auto checkEnemies=[&](const std::vector<uint32_t>& enemies,bool spottedList){
        bool canAim=true,negativeMatch=false;
        float enemyThreat=0;
        for(const auto handle:enemies){
            const auto target=s.resolve(handle);
            if(!target)continue;
            const auto physical=target->primary?*target:requireInfo(s,s.primaryInformation(handle));
            if(!target->unit||!physical.physical)continue;
            if(!spottedList||!hasMobile){
                auto direction=s.position(handle);
                for(size_t i=0;i<direction.size();++i)direction[i]-=origin[i];
                canAim=validateDirection(s,candidate.handle,direction);
                if(canAim&&spottedList)needsDirection=false;
            }
            const float value=combined[category(s.strengthType(physical.handle))];
            // 0x6dc20c compares zero on the left. Reversing this comparison
            // would turn every positive-strength match into a combat penalty.
            if(canAim&&value<0.f){
                negativeMatch=true;
                enemyThreat=threat(s.battle(handle));
            }else if(value==0.f){
                enemyThreat=std::max(enemyThreat,threat(s.battle(handle)));
            }
        }
        return std::pair{negativeMatch,enemyThreat};
    };

    if(!spotted.empty()){
        const auto [negativeMatch,enemyThreat]=checkEnemies(spotted,true);
        if(needsDirection)return 0;
        if(negativeMatch)return 0.f-enemyThreat;
    }else if(!hasMobile){
        if(!candidate.armament)return 0;
        const auto nearby=s.nearbyEnemies(s.longestWeaponRange(candidate.handle));
        if(!nearby.empty()){
            // The range-query path calls the direction and strength getters,
            // then rejoins the global strength scan at 0x6dc9d8.
            checkEnemies(nearby,false);
        }else{
            for(const auto& direction:s.strategicDirections())
                if(validateDirection(s,candidate.handle,direction))needsDirection=false;
            if(!needsDirection)return 5.f;
        }
    }
    float best=0,againstPresent=0;
    for(size_t i=0;i<combined.size();++i){
        const float squared=combined[i]*combined[i];
        best=std::max(best,squared);
        if(s.enemyTypes[i]>0)againstPresent=std::max(againstPresent,squared);
    }
    return againstPresent>0?againstPresent-threat(s.enemyStrength):.5f*best;
}

float strategic(const Services& s,const Info& candidate,bool different){
    auto hull=candidate;
    float scale=4.f;
    if(!candidate.primary)hull=requireInfo(s,s.primaryInformation(candidate.handle));
    if(!(hull.flags&4u))return 0;
    if(!candidate.primary){
        if((different&&hull.handle==s.current)||!s.occupied(hull.handle))return 0;
        const auto driver=s.driverBotId(hull.handle);
        if(driver){
            const int driverArea=s.targetArea(*driver);
            if(driverArea!=s.targetArea(s.botId))scale=2.5f;
        }
    }
    const float speed=s.maxSpeed(hull.handle);
    const float heat=s.engineHeat(hull.handle);
    const float factor=heat<=.95f?1.f:std::fma(-20.f,heat-.95f,1.f);
    return (scale*speed)*factor;
}
}

float originalAiVehicleUrgency(uint32_t handle,bool different,float combatInclination,
        float moveInclination,const AiVehicleUrgencyServices& s){
    const Info candidate=requireInfo(s,handle);
    if(different&&s.occupied(handle)){
        const int lock=s.teamLockSide(handle);
        if(!lock||lock==s.side)return 0;
    }
    const auto hull=s.resolve(s.primaryInformation(handle));
    if(hull&&(hull->flags&4u)&&(hull->types&0x10u)&&s.engineHeat(hull->handle)>=1.f)return 0;
    const float attack=(.15f+combatInclination)*combat(s,candidate,different);
    const float movement=moveInclination*strategic(s,candidate,different);
    float score=(attack+movement)*originalAiSCurve(s.health(handle));
    score+=candidate.temperature;
    const double now=s.time();
    const float requestAge=float(now-s.lastRequestTime());
    if(requestAge<15.f){
        if(s.lastRequest()==handle)score*=.06667f*requestAge;
    }else s.clearRequest();
    if(candidate.side==s.side){
        const float age=float(now-s.unitLockTime(handle));
        if(age<15.f)score*=.06667f*age;
    }
    return score;
}
}

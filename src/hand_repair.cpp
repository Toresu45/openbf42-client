// SPDX-License-Identifier: GPL-3.0-or-later
#include "hand_repair.hpp"
#include <cmath>
#include <sstream>
#pragma STDC FP_CONTRACT OFF
namespace bf {
SoldierRepairParameters SoldierRepairParameters::load(const std::string& text) {
    SoldierRepairParameters out;bool distance=false,disarm=false,factor=false,comment=false;
    std::istringstream lines(text);std::string line;size_t lineNumber=0;
    while(std::getline(lines,line)) {
        ++lineNumber;std::istringstream in(line);std::string command;in>>command;command=canonical(command);
        if(command=="endrem"){comment=false;continue;}
        if(command=="beginrem"){comment=true;continue;}
        if(comment||command.empty()||command=="rem")continue;
        float* value=nullptr;bool* found=nullptr;
        if(command=="objecttemplate.repairdistance"){value=&out.distance;found=&distance;}
        else if(command=="objecttemplate.disarmminesdistance"){value=&out.disarmDistance;found=&disarm;}
        else if(command=="objecttemplate.repairfactor"){value=&out.factor;found=&factor;}
        if(!value)continue;
        // Original console numbers extract a double then round to float.
        double parsed=0;in>>parsed;
        if(in.fail()||!std::isfinite(float(parsed)))
            throw std::runtime_error("CommonSoldierData:"+std::to_string(lineNumber)+": invalid "+command);
        *value=float(parsed);*found=true;
    }
    demand(distance&&disarm&&factor,"Missing authored repair settings in CommonSoldierData");
    demand(!comment,"Unterminated CommonSoldierData comment");
    return out;
}
CollisionCandidateRequest repairCandidateRequest(const SoldierRepairParameters& p,simd::float3 position) {
    // 0xd91c0..d9240: fcmpo/bge chooses disarmMinesDistance on equality.
    const float radius=p.disarmDistance>=p.distance?p.disarmDistance:p.distance;
    return {CollisionCandidateRequest::Kind::Sphere,position,{0,0,0},radius,0x02000000};
}
namespace {
float squareDistance(simd::float3 a,simd::float3 b) {
    auto d=a-b;return std::fma(d.z,d.z,std::fma(d.x,d.x,d.y*d.y));
}
bool matches(const std::optional<uint64_t>& id,uint64_t value){return id&&*id==value;}
}
RepairResult originalUseRepairPack(const SoldierRepairParameters& p,const RepairUser& user,
    const std::vector<const RepairTarget*>& candidates) {
    if(!user.hasPlayer)return {};
    const RepairTarget* selected=nullptr;
    float bestDistance=9999800320.f,bestRadius=0;
    uint64_t last=0;
    for(const auto* target:candidates) {
        demand(target!=nullptr,"Null original repair grid candidate");
        last=target->identity;
        if(target->soldierTemplate||target->identity==user.identity)continue;
        if(user.pose==1) {
            const bool explosive=matches(user.explosiveTemplateIdentity,target->templateIdentity);
            if(!explosive&&!matches(user.mineTemplateIdentity,target->templateIdentity))continue;
            const float range=p.disarmDistance+target->radius;
            if(squareDistance(target->position,user.position)>range*range)continue;
            // Original reads slot4 before the ExpPack test, then reads slot5
            // for Landmine. A missing matching weapon still permits disarm.
            auto item=user.item?user.item(4):std::nullopt;
            if(!explosive)item=user.item?user.item(5):std::nullopt;
            demand(bool(target->resetProjectile),"Repair disarm requires original projectile-reset consumer");
            if(item&&item->handFireArmsTemplate&&matches(item->projectileTemplateIdentity,target->templateIdentity)) {
                demand(bool(item->reloadAmmo),"Repair disarm refund requires FireArms::reloadAmmo consumer");
                item->reloadAmmo(1);
            }
            const uint64_t identity=target->identity;
            target->resetProjectile();
            return {RepairResult::Kind::Disarmed,identity,std::nullopt,0};
        }
        if(!target->armor)continue;
        const RepairControl* control=nullptr;
        for(auto* ancestor=target;ancestor;ancestor=ancestor->parent)
            if(ancestor->control){control=&*ancestor->control;break;}
        if(!control||(control->team!=0&&control->team!=user.team))continue;
        const float distance=squareDistance(target->position,user.position);
        const float range=p.distance+target->radius;
        if(distance>range*range||target->armor->destroyed)continue;
        auto& armor=*target->armor;
        if(armor.hitpoints>=armor.maxHitpoints)continue;
        if(control->category&&*control->category==1&&armor.hitpoints<=armor.parameters.criticalDamage)continue;
        // 0xd9708..d9730 is a partial order: nearer AND no larger. Replacing
        // this with nearest-only, distance-to-surface, or a sort changes it.
        if(selected&&(!(distance<bestDistance)||bestRadius<target->radius))continue;
        selected=target;bestDistance=distance;bestRadius=target->radius;
    }
    if(!selected)return {};
    auto& armor=*selected->armor;
    if(user.hasGameServer)armor.heal(p.factor);
    const float critical=armor.parameters.criticalDamage;
    const float denominator=armor.maxHitpoints-critical,numerator=armor.hitpoints-critical;
    return {RepairResult::Kind::Repaired,selected->identity,numerator/denominator,last};
}
bool forwardRepairPackMessage(int ammo,float reloadTime,const std::function<bool()>& use) {
    // fctiwz's exceptional integer result is outside admitted authored input.
    demand(std::isfinite(reloadTime)&&double(reloadTime)>=INT32_MIN&&double(reloadTime)<=INT32_MAX,
        "Repair reloadTime outside recovered finite integer conversion");
    if(ammo<=int(reloadTime))return true;
    demand(bool(use),"Repair message requires useRepairPack consumer");
    return use();
}
}

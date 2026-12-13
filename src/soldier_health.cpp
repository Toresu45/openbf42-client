// SPDX-License-Identifier: GPL-3.0-or-later
#include "soldier_health.hpp"
#include <cmath>
#include <algorithm>
#include <sstream>
#include <limits>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
float dot(V3 a,V3 b){return std::fma(a.z,b.z,std::fma(a.x,b.x,a.y*b.y));}
float length(V3 v){return float(std::sqrt(double(dot(v,v))));}
V3 unit(V3 v){float s=dot(v,v),e=std::numeric_limits<float>::epsilon();if(std::fabs(s-1)<e)return v;if(std::fabs(s)<e)return {0,0,0};return v*(1/float(std::sqrt(double(s))));}
float finalDamage(const DamageMaterials& m,const ArmorParameters& armor,const SoldierImpact& i,float speed,float angle,bool gate=true) {
    // 0x3fbf28..0x3fc084 / 0x3fcd84..0x3fce74. Height is the
    // original Armor last-collision-height, not a newly estimated fall height.
    float height=(i.lastCollisionHeight-i.soldierY)-1;
    float factor=angle;
    if(height<1)height=1;
    else {factor=1;if(height<2)factor=std::fma(1-angle,height-1,angle);}
    float damping=std::max(height*i.kitDamping,1.f);
    if(speed>30)factor=1;
    else if(speed>10)factor=std::fma(1-factor,(speed-10)/20,factor);
    float speedFactor=speed*(speed*armor.speedMod);
    float result=factor*speedFactor;
    result=m.damageMod(i.attackerMaterial,i.defenderMaterial)*result;
    result=m.damageFor(i.attackerMaterial)*result;
    result=damping*result;result=damping*result;
    return !gate||result>1?result:0;
}
}
ArmorParameters loadSoldierArmor(const std::string& script) {
    VehicleNode node;std::istringstream lines(script);std::string line;bool block=false;
    while(std::getline(lines,line)) {
        std::istringstream in(line);std::string key,value;in>>key;key=canonical(key);
        if(key=="beginrem"){block=true;continue;}if(key=="endrem"){block=false;continue;}
        if(block||key.rfind("objecttemplate.",0)!=0)continue;
        std::getline(in,value);auto first=value.find_first_not_of(" \t\r");auto last=value.find_last_not_of(" \t\r");
        node.properties[key.substr(15)]=first==std::string::npos?std::string{}:value.substr(first,last-first+1);
    }
    auto armor=ArmorParameters::fromNode(node);
    demand(armor.enabled&&armor.hitpoints>0&&armor.maxHitpoints>0,"Missing soldier Armor profile");return armor;
}
float soldierTerrainDamage(const DamageMaterials& m,const ArmorParameters& armor,const SoldierImpact& i) {
    float speed=length(i.velocity)-8;if(speed<0)return 0;
    float a=std::fabs(dot(unit(i.velocity),unit(i.normal)));
    if(i.attackerMaterial==1) {
        if(!armor.damageFromWater)return 0;
        return finalDamage(m,armor,i,speed,a*a,false);
    }
    return finalDamage(m,armor,i,speed,a*(a*a));
}
float soldierObjectDamage(const DamageMaterials& m,const ArmorParameters& armor,const SoldierImpact& i) {
    float speed=length(i.velocity);if(speed<8)return 0;
    if(i.attackerVelocity) {
        float defender=0,attacker=0;
        if(i.defenderVelocity) {
            float square=dot(i.velocity,i.velocity);
            if(square!=0) {
                defender=length(i.velocity*(dot(*i.defenderVelocity,i.velocity)/square));
                attacker=length(i.velocity*(dot(*i.attackerVelocity,i.velocity)/square));
            }
        }
        speed=attacker+std::max(float(double(defender)-8.0),0.f);
    }
    float a=std::fabs(dot(unit(i.velocity),unit(i.normal)));
    float angle=std::fma(float(std::sin(double(std::clamp(1.5707963705062866f*a,-1000.f,1000.f)))),1-armor.angleMod,armor.angleMod);
    return finalDamage(m,armor,i,speed,angle);
}
SoldierDamageHit soldierDamageHit(V3 forward,int lastBone,int headBone,V3 delta) {
    return {lastBone>=0&&dot(forward,unit(delta))>0,lastBone==headBone};
}
SoldierDamageAnimation soldierDamageAnimation(bool dead,bool destroyed,float damage,unsigned pose,uint32_t flags,
    bool seated,bool parachuting,bool parachuteFall,bool explosion,bool back,bool head,const AnimationRandom& random) {
    SoldierDamageAnimation out;if(dead||damage<=0)return out;out.stopClimbing=true;
    if(!destroyed) {
        if(explosion)return out;
        out.upper=pose==2?"Ub_HitLie":std::string(back?"Ub_HitBack":"Ub_HitChest")+(pose==1?"Crouch":"Stand");return out;
    }
    out.died=true;
    if(seated){out.upper="Ub_DieInVehicle";return out;}
    std::string suffix;
    if(parachuting)suffix="ParachuteDie";
    else if(flags&8)suffix="DieSwim";
    else if(parachuteFall)suffix="DieHitGround";
    else if(pose==2)suffix="DieLie";
    else if(pose==1)suffix=back?"DieBackCrouch":"DieChestCrouch";
    else if(head)suffix="DieHead";
    else {demand(bool(random),"Missing original death random stream");suffix=(random()&3)==0?"DieSlow":back?"DieBackStand":"DieChestStand";}
    out.lower="Lb_"+suffix;out.upper="Ub_"+suffix;return out;
}
SoldierLandingAnimation soldierExplosionLanding(bool dead,const std::string& lower,V3 normal,V3 forward,bool ai) {
    bool front=lower=="Lb_ExplosionForward",back=lower=="Lb_ExplosionBackward";
    if(!front&&!back)return {};
    std::string suffix;
    if(!dead) {
        if(!ai)return {"Lb_Stand","Ub_StandAim"};
        suffix=front?"ExplosionLandFrontSurvive":"ExplosionLandBackSurvive";
    }else if(double(normal.y)>.3) {
        // Retail compares a float normal against a DOUBLE .3 constant.
        suffix=front?"ExplosionLandFront":"ExplosionLandBack";
    }else if(std::fabs(normal.y)<.1f) {
        if(dot(normal,forward)>0) {if(back)suffix="ExplosionBounceBack";}
        else if(front)suffix="ExplosionBounceFront";
    }
    if(suffix.empty())return {};
    return {"Lb_"+suffix,"Ub_"+suffix};
}
}

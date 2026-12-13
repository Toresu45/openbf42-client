// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_projectile_template143.hpp"
#include "object_template_registry.hpp"
#include "original_console_float.hpp"
#include <cmath>
#include <sstream>
namespace bf {
AiStartupCommandResult applyOriginalProjectileTemplate143(ObjectTemplateDeclaration& d,const AiStartupCommand& command){
    auto name=canonical(command.name);if(name.rfind("objecttemplate.",0))return {AiStartupCommandStatus::Unsupported,{}};
    name.erase(0,15);if(name.rfind("set",0)==0)name.erase(0,3);
    const auto property=name.rfind("get",0)==0?name.substr(3):name;
    if(property=="hascollisioneffect"||property=="forceonexplosion"||property=="mindamage"||
       property=="disttostartlosedamage"||property=="disttomindamage"){
        // OldConsole checks the active ProjectileTemplate before argument
        // conversion. Retail scripts also issue these commands on hand items.
        if(!d.projectile)throw OriginalConsoleError("Method is not active!");
        name=property;
        if(command.args.size()>1)throw OriginalConsoleError("Too many arguments, the max no of arguments is 1!");
        if(command.args.empty())return {AiStartupCommandStatus::Applied,{}};
    }
    if(!d.projectile)return {AiStartupCommandStatus::Unsupported,{}};
    auto& p=*d.projectile;
    static const std::map<std::string,float ObjectProjectileTemplate143::*> floats={
        {"gravitymodifier",&ObjectProjectileTemplate143::gravityModifier},{"explodenearenemydistance",&ObjectProjectileTemplate143::explodeNearEnemyDistance},
        {"mindamage",&ObjectProjectileTemplate143::minDamage},{"disttostartlosedamage",&ObjectProjectileTemplate143::distToStartLoseDamage},
        {"disttomindamage",&ObjectProjectileTemplate143::distToMinDamage},{"proximityfuseprimer",&ObjectProjectileTemplate143::proximityFusePrimer},
        {"forceonexplosion",&ObjectProjectileTemplate143::forceOnExplosion},{"ymodonexplosion",&ObjectProjectileTemplate143::yModOnExplosion},
        {"tracerscaler",&ObjectProjectileTemplate143::tracerScaler},{"mindist",&ObjectProjectileTemplate143::minDist},
        {"maxdist",&ObjectProjectileTemplate143::maxDist},{"mindistalpha",&ObjectProjectileTemplate143::minDistAlpha},
        {"maxdistalpha",&ObjectProjectileTemplate143::maxDistAlpha},{"timetoremovetk",&ObjectProjectileTemplate143::timeToRemoveTK}};
    static const std::map<std::string,bool ObjectProjectileTemplate143::*> flags={
        {"fadeondist",&ObjectProjectileTemplate143::fadeOnDist},{"noffsound",&ObjectProjectileTemplate143::noFFSound},
        {"hascollisioneffect",&ObjectProjectileTemplate143::hasCollisionEffect},{"hasontimeeffect",&ObjectProjectileTemplate143::hasOnTimeEffect},
        {"invisibleatendeffect",&ObjectProjectileTemplate143::invisibleAtEndEffect},{"dieaftercoll",&ObjectProjectileTemplate143::dieAfterColl},
        {"dieatobjecthit",&ObjectProjectileTemplate143::dieAtObjectHit},{"stopatendeffect",&ObjectProjectileTemplate143::stopAtEndEffect},
        {"invisible",&ObjectProjectileTemplate143::invisible},{"issticky",&ObjectProjectileTemplate143::isSticky},
        {"damageowner",&ObjectProjectileTemplate143::damageOwner},{"detonateonwatercollision",&ObjectProjectileTemplate143::detonateOnWaterCollision},
        {"addtoprojectilelist",&ObjectProjectileTemplate143::addToProjectileList}};
    const auto f=floats.find(name);const auto b=flags.find(name);
    const bool integer=name=="damagetype"||name=="material2"||name=="projectiletype"||name=="radius";
    const bool string=name=="starteffecttemplate"||name=="endeffecttemplate";
    if(f==floats.end()&&b==flags.end()&&!integer&&!string&&name!="timetolive"&&name!="usemmonendeffect")return {AiStartupCommandStatus::Unsupported,{}};
    try{
        demand(command.args.size()==1,"Projectile property requires one defined argument; getter is not bound");
        const auto& argument=command.args[0];std::istringstream input(argument);
        if(name=="timetolive"){
            const auto value=ParticleDistribution::parse(argument);
            demand(std::isfinite(value.first)&&std::isfinite(value.second),"Native guard: nonfinite Projectile lifetime");p.lifetime=value;
        }else if(string)(name=="starteffecttemplate"?p.startEffectTemplate:p.endEffectTemplate)=argument;
        else if(integer){int value=0;demand(bool(input>>value),"Projectile property requires a defined signed integer");
            if(name=="radius")p.radius=static_cast<float>(value);
            else (name=="damagetype"?p.damageType:name=="material2"?p.material2:p.projectileType)=value;
        }else if(f!=floats.end()){
            float value=0;demand(readOriginalConsoleFloat(input,value)&&std::isfinite(value),"Projectile property requires a defined finite float");p.*(f->second)=value;
        }else{
            bool value=false;demand(bool(input>>value),"Projectile flag requires a defined boolean");
            if(name=="usemmonendeffect")p.useMMOnEndEffect=value;else p.*(b->second)=value;
        }
        d.propertySources[name]=command.source;return {AiStartupCommandStatus::Applied,{}};
    }catch(const std::exception& e){return {AiStartupCommandStatus::Rejected,e.what()};}
}
}

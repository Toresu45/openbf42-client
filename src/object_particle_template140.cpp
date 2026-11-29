// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_particle_template140.hpp"
#include "object_template_registry.hpp"
#include "original_console_float.hpp"
#include <sstream>
#include <cmath>
namespace bf {
AiStartupCommandResult applyOriginalParticleTemplate140(ObjectTemplateDeclaration& d,const AiStartupCommand& command){
    if(!d.particle&&!d.spriteParameters)return {AiStartupCommandStatus::Unsupported,{}};
    const auto full=canonical(command.name);if(full.rfind("objecttemplate.",0))return {AiStartupCommandStatus::Unsupported,{}};
    auto property=full.substr(15);if(property.rfind("set",0)==0||property.rfind("get",0)==0)property.erase(0,3);
    const bool distribution=property=="timetolive"||property=="size"||property=="gravitymodifier"||property=="drag";
    const bool curve=property=="sizeovertime"||property=="gravitymodifierovertime"||property=="dragovertime"||property=="alphaovertime";
    if(distribution||property=="sizeovertime"){
        if(command.args.size()>1)throw OriginalConsoleError("Too many arguments, the max no of arguments is 1!");
        if(command.args.empty())return {AiStartupCommandStatus::Applied,{}};
        auto& settings=d.spriteParameters?*d.spriteParameters:static_cast<ObjectParticleParameters&>(*d.particle);
        if(distribution){
            const auto value=ParticleDistribution::parse(command.args.front());
            demand(std::isfinite(value.first)&&std::isfinite(value.second),"Particle distribution needs finite values");
            auto& field=property=="timetolive"?settings.lifetime:property=="size"?settings.size:
                        property=="gravitymodifier"?settings.gravity:settings.drag;
            field=value;
        }else settings.sizeOverTime=ParticleCurve::parse(command.args.front());
        d.propertySources[property]=command.source;return {AiStartupCommandStatus::Applied,{}};
    }
    if(!d.particle)return {AiStartupCommandStatus::Unsupported,{}};
    if(!curve&&property!="sizemodifier"&&property!="mesh"&&property!="hascollisionphysics")return {AiStartupCommandStatus::Unsupported,{}};
    try{
        demand(d.particle&&command.args.size()==1,"Particle property requires its actual constructor and one defined argument");
        auto& p=*d.particle;
        if(property=="hascollisionphysics"){int value=0;std::istringstream input(command.args[0]);demand(bool(input>>value)&&(value==0||value==1),"Particle collision flag requires defined bool0/1");p.hasCollisionPhysics=value!=0;}
        else if(property=="mesh")d.geometryName="MRMMesh:"+command.args[0];
        else if(curve){auto value=ParticleCurve::parse(command.args[0]);
            (property=="gravitymodifierovertime"?p.gravityOverTime:property=="dragovertime"?p.dragOverTime:p.alphaOverTime)=value;
        }else{std::istringstream input(command.args[0]);float x=0,y=0,z=0;char a,b;
            demand(readOriginalConsoleFloat(input,x)&&bool(input>>a)&&readOriginalConsoleFloat(input,y)&&bool(input>>b)&&readOriginalConsoleFloat(input,z)&&std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z),"Particle sizeModifier requires three defined floats");p.sizeModifier={x,y,z};}
        d.propertySources[property]=command.source;return {AiStartupCommandStatus::Applied,{}};
    }catch(const std::exception& e){return {AiStartupCommandStatus::Rejected,e.what()};}
}
}

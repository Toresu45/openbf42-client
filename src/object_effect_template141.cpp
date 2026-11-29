// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_effect_template141.hpp"
#include "object_template_registry.hpp"
#include "original_console_float.hpp"
#include <cmath>
#include <sstream>
namespace bf {
AiStartupCommandResult applyOriginalEffectTemplate141(ObjectTemplateDeclaration& d,const AiStartupCommand& command){
    if(!d.effect&&!d.emitter)return {AiStartupCommandStatus::Unsupported,{}};
    auto name=canonical(command.name);if(name.rfind("objecttemplate.",0))return {AiStartupCommandStatus::Unsupported,{}};
    name.erase(0,15);if(name.rfind("set",0)==0)name.erase(0,3);
    ParticleDistribution* axisDistribution=nullptr;
    if(d.emitter){
        const std::array<std::string,3> axes={"dof","up","right"};
        for(size_t i=0;i<axes.size();++i){
            if(name=="relativepositionin"+axes[i])axisDistribution=&d.emitter->relativePosition[i];
            else if(name=="positionalspeedin"+axes[i])axisDistribution=&d.emitter->positionalSpeed[i];
            else if(name=="rotationalspeedin"+axes[i])axisDistribution=&d.emitter->rotationalSpeed[i];
        }
    }
    // The existing particle runtime recovers these distributions/curves and
    // emitter fields. Keep the declaration here; construction does not start
    // emission or resolve an emitted template before the original start event.
    const bool distribution=axisDistribution||name=="timetolive"||(d.emitter&&(name=="delay"||name=="intensity"||name=="startrotation"));
    const bool flag=d.emitter&&(name=="addemitterspeed"||name=="startatcreation"||name=="looping");
    const bool scalar=d.emitter&&(name=="loddistance"||name=="emitterspeedscale"||name=="startprobability"||name=="intensityatspeed");
    const bool curve=d.emitter&&name=="intensityovertime";
    if(!distribution&&!flag&&!scalar&&!curve)return {AiStartupCommandStatus::Unsupported,{}};
    // ConsoleClass getter0x99f4c copies the current curve into its return
    // scratch, without changing the template or opening any resources. The
    // ordered script driver does not consume the interactive console output.
    if(curve&&command.args.empty())return {AiStartupCommandStatus::Applied,{}};
    try{
        demand(command.args.size()==1,"Effect declaration property requires one defined argument; getter not yet bound");
        if(distribution){
            const auto value=ParticleDistribution::parse(command.args[0]);
            demand(std::isfinite(value.first)&&std::isfinite(value.second),"Native guard: nonfinite effect distribution");
            if(axisDistribution)*axisDistribution=value;
            else if(name=="startrotation")d.emitter->startRotation=value;
            else if(d.effect)d.effect->lifetime=value;
            else (name=="delay"?d.emitter->delay:name=="intensity"?d.emitter->intensity:d.emitter->lifetime)=value;
        }else if(curve)d.emitter->intensityOverTime=ParticleCurve::parse(command.args[0]);
        else {
            std::istringstream input(command.args[0]);
            if(flag){bool value=false;demand(bool(input>>value),"Emitter flag requires a defined boolean argument");
                (name=="addemitterspeed"?d.emitter->addEmitterSpeed:name=="looping"?d.emitter->looping:d.emitter->alwaysStart)=value;
            }else{float value=0;demand(readOriginalConsoleFloat(input,value)&&std::isfinite(value),"Emitter property requires a defined finite float");
                (name=="loddistance"?d.emitter->lodDistance:name=="emitterspeedscale"?d.emitter->emitterSpeedScale:name=="intensityatspeed"?d.emitter->intensityAtSpeed:d.emitter->startProbability)=value;
            }
        }
        d.propertySources[name]=command.source;return {AiStartupCommandStatus::Applied,{}};
    }catch(const std::exception& e){return {AiStartupCommandStatus::Rejected,e.what()};}
}
}

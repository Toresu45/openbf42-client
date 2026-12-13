// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_armor_template141.hpp"
#include "object_template_registry.hpp"
#include "original_console_float.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>
namespace bf {
AiStartupCommandResult applyOriginalArmorTemplate141(ObjectTemplateDeclaration* d,const AiStartupCommand& command,
        std::map<std::string,OriginalConsoleBoolArgument>& boolArguments){
    auto name=canonical(command.name);if(name.rfind("objecttemplate.",0))return {AiStartupCommandStatus::Unsupported,{}};
    name.erase(0,15);if(name.rfind("set",0)==0||name.rfind("get",0)==0)name.erase(0,3);
    const bool hp=name=="hitpoints"||name=="maxhitpoints";
    const bool flag=name=="damagefromwater"||name=="fadeattimetoliveafterdeath";
    const auto scalar=std::find_if(std::begin(armorScalarProperties),std::end(armorScalarProperties),
        [&](const auto& property){return name==property.name;});
    const bool direct=scalar!=std::end(armorScalarProperties);
    if(!hp&&!flag&&!direct&&name!="timetostartfadeafterdeath"&&name!="sinkintolandafterdeathspeed")
        return {AiStartupCommandStatus::Unsupported,{}};
    if(!d)throw OriginalConsoleError("Method is not active!");
    if(command.args.size()>1)throw OriginalConsoleError("Too many arguments, the max no of arguments is 1!");
    // The zero-argument invocation publishes the value in OldConsole's display
    // scratch only. File execution has no return-value consumer for this call.
    if(command.args.empty())return {AiStartupCommandStatus::Applied,{}};
    try{
        std::istringstream input(command.args[0]);auto& a=d->armor;auto& p=a.parameters;
        if(flag){const bool value=boolArguments[name].extract(command.args.front());
            (name=="damagefromwater"?p.damageFromWater:p.fadeAtTimeToLiveAfterDeath)=value;
        }else{
            float value=0;demand(readOriginalConsoleFloat(input,value)&&std::isfinite(value),"Armor property requires a defined finite float");
            if(hp){
                // Both original console wrappers parse float, round upward,
                // convert to signed64, then retain the low32 unsigned bits.
                const long double rounded=std::ceil(value);
                demand(rounded>=-0x1p63L&&rounded<0x1p63L,"Armor HP exceeds the defined original integer conversion");
                const auto raw=uint32_t(int64_t(rounded));
                if(name=="hitpoints"){a.hitpoints=raw;p.hitpoints=float(raw);}
                else{a.maxHitpoints=raw;p.maxHitpoints=float(raw);}
            }else if(direct)p.*scalar->member=value;
            else if(name=="timetostartfadeafterdeath"){p.fadeAtTimeToLiveAfterDeath=true;p.timeToStartFadeAfterDeath=value;}
            else {
                // Mac0x19c45c and Linux0x81ddfb0 ignore the supplied speed.
                // Their only stores restore the three original fade defaults.
                p.timeToLiveAfterDeath=10;p.timeToStartFadeAfterDeath=8;p.fadeAtTimeToLiveAfterDeath=true;
            }
        }
        d->propertySources[name]=command.source;return {AiStartupCommandStatus::Applied,{}};
    }catch(const std::exception& e){return {AiStartupCommandStatus::Rejected,e.what()};}
}
}

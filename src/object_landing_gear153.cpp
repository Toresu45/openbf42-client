// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_landing_gear153.hpp"
#include "object_template_registry.hpp"
#include "original_console_float.hpp"
#include <cmath>
#include <map>
#include <sstream>

namespace bf {
bool applyOriginalLandingGearProperty153(ObjectTemplateDeclaration& d,const std::string& property,const AiStartupCommand& command){
    auto name=property;
    if(name.rfind("set",0)==0||name.rfind("get",0)==0)name.erase(0,3);
    static const std::map<std::string,float LandingGearThresholds153::*> fields{
        {"geardownheight",&LandingGearThresholds153::downHeight},{"gearupheight",&LandingGearThresholds153::upHeight},
        {"geardownengineinput",&LandingGearThresholds153::downRPM},{"gearupengineinput",&LandingGearThresholds153::upRPM}
    };
    const auto field=fields.find(name);
    if(field==fields.end())return false;
    if(!d.landingGear)throw OriginalConsoleError("Method is not active!");
    if(command.args.size()>1)throw OriginalConsoleError("Too many arguments, the max no of arguments is 1!");
    if(command.args.empty())return true;
    std::istringstream input(command.args.front());
    float value;
    demand(readOriginalConsoleFloat(input,value)&&std::isfinite(value),"Unresolved landing gear scalar argument");
    (*d.landingGear).*(field->second)=value;
    d.propertySources[name]=command.source;
    return true;
}
ObjectLandingGear153 originalConstructLandingGear153(simd::float3 angles,ObjectConstructionSoundObject* sound){
    if(sound){
        demand(bool(sound->stop),"LandingGear constructor requires the existing SoundObject stop operation");
        sound->stop();
    }
    return {false,angles};
}
}

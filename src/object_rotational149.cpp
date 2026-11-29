// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_rotational149.hpp"
#include "object_engine149.hpp"
#include "object_template_registry.hpp"
#include "console_reused_float.hpp"
#include "original_console_float.hpp"
#include <map>
#include <sstream>

namespace bf {
namespace {
V3 readVector(const std::string& argument,const std::string& property) {
    const auto axes=originalConsoleReusedFloatComponents<3>(argument,property);
    return {axes[0],axes[1],axes[2]};
}
float readFloat(const std::string& argument) {
    std::istringstream stream(argument);
    float value;
    demand(readOriginalConsoleFloat(stream,value)&&std::isfinite(value),"Unresolved rotational scalar argument");
    return value;
}
int readInteger(const std::string& argument) {
    std::istringstream stream(argument);
    int value;
    demand(bool(stream>>value),"Unresolved rotational integer argument");
    return value;
}
}

ObjectRotationalConstruction149 originalConstructRotational149(ObjectNode& object) {
    ObjectRotationalConstruction149 result;
    object.updateFlags(0x1000);
    object.updateFlags(8);
    return result;
}

ObjectEngineState originalConstructEngine149(const ObjectTemplateDeclaration& d) {
    demand(d.engine&&d.rotational,"Engine requires its physical and rotational declarations");
    const auto& e=*d.engine;const auto& r=*d.rotational;
    auto axis=[&](unsigned i)->RateVehicleAxis{
        return {r.minimum[i],r.maximum[i],r.maximumSpeed[i],r.acceleration[i],r.constantSpeed[i],0,0,r.rememberExcess,0};
    };
    CarEngine state({axis(2),e.torque,e.differential,e.gearUp,e.gearDown,e.gearChangeTime,e.gears});
    state.yaw=axis(0);state.pitch=axis(1);state.bindings=r.input;state.automaticReset=r.automaticReset;
    state.feedbackType=uint8_t(e.type);state.heatIncrement=e.heatIncrement;state.coolingFactor=e.coolingFactor;
    if(e.type==2||e.type==6)return {std::move(state)};
    const bool autonomous=(e.type&16)!=0;
    if(e.type==1||e.type==17)return {AircraftEngine(std::move(state),e.noPropellerEffectAtSpeed,autonomous)};
    if(e.type==9||e.type==25)return {ShipVehicleEngine(std::move(state),e.noPropellerEffectAtSpeed,autonomous)};
    throw std::runtime_error("Ordered Engine requires the original physics owner for engine type "+std::to_string(e.type));
}

PassiveVehicleWing originalConstructWing149(const ObjectTemplateDeclaration& d) {
    demand(d.wing&&d.rotational,"Wing requires its own and its rotational base declaration");
    auto result=*d.wing;
    result.authoredWingLift=result.wingLift;
    result.authoredFlapLift=result.flapLift;
    const auto& rotation=*d.rotational;
    result.pitch={rotation.minimum.y,rotation.maximum.y,rotation.maximumSpeed.y,
                  rotation.acceleration.y,rotation.constantSpeed.y};
    result.automaticReset=rotation.automaticReset;
    result.rememberExcessInput=rotation.rememberExcess;
    return result;
}

bool applyOriginalRotationalProperty149(ObjectTemplateDeclaration& d,const std::string& property,const AiStartupCommand& command,
                                        std::map<std::string,OriginalConsoleBoolArgument>& boolArguments) {
    const auto nameWithoutPrefix=property.rfind("set",0)==0||property.rfind("get",0)==0?property.substr(3):property;
    static const std::map<std::string,float ObjectEngineTemplate149::*> engineScalars={
        {"torque",&ObjectEngineTemplate149::torque},{"differential",&ObjectEngineTemplate149::differential},
        {"nopropellereffectatspeed",&ObjectEngineTemplate149::noPropellerEffectAtSpeed},
        {"gearup",&ObjectEngineTemplate149::gearUp},{"geardown",&ObjectEngineTemplate149::gearDown},
        {"gearchangetime",&ObjectEngineTemplate149::gearChangeTime},{"heatincrement",&ObjectEngineTemplate149::heatIncrement},
        {"coolingfactor",&ObjectEngineTemplate149::coolingFactor}};
    const auto engineScalar=engineScalars.find(nameWithoutPrefix);
    if(nameWithoutPrefix=="inverseheatbar"||nameWithoutPrefix=="heatbartype"){
        if(!d.engine)throw OriginalConsoleError("Method is not active!");
        if(command.args.size()>1)throw OriginalConsoleError("Too many arguments, the max no of arguments is 1!");
        if(command.args.empty())return true;
        if(nameWithoutPrefix=="inverseheatbar"){
            d.engine->inverseHeatBar=boolArguments[nameWithoutPrefix].extract(command.args.front());
        }else{
            std::istringstream input(command.args.front());std::string token;input>>token;
            token=canonical(token);
            if(token=="g"||token=="1"||token=="5")d.engine->heatBarType=5;
            else if(token=="b"||token=="2"||token=="6")d.engine->heatBarType=6;
            else d.engine->heatBarType=4;
        }
        d.propertySources[nameWithoutPrefix]=command.source;return true;
    }
    if(engineScalar!=engineScalars.end()||nameWithoutPrefix=="enginetype"||nameWithoutPrefix=="numberofgears"){
        if(!d.engine)throw OriginalConsoleError("Method is not active!");
        if(command.args.size()>1)throw OriginalConsoleError("Too many arguments, the max no of arguments is 1!");
        if(command.args.empty())return true;
        if(engineScalar!=engineScalars.end())(*d.engine).*(engineScalar->second)=readFloat(command.args.front());
        else{
            const int value=readInteger(command.args.front());
            if(nameWithoutPrefix=="numberofgears")d.engine->gears=unsigned(std::clamp(value,1,5));
            else if(value>=0&&value<=26)d.engine->type=value;
        }
        d.propertySources[nameWithoutPrefix]=command.source;
        return true;
    }
    // Module_WorldObjTemplVehicle registers the full set-prefixed names as
    // methods, each with exactly one argument. They have no getter overload.
    static const std::map<std::string,float PassiveVehicleWing::*> wingScalars={
        {"setwinglift",&PassiveVehicleWing::wingLift},{"setflaplift",&PassiveVehicleWing::flapLift},
        {"setpitchoffset",&PassiveVehicleWing::pitchOffset},{"setregulatetolift",&PassiveVehicleWing::regulateToLift},
        {"setwingtoregulatorratio",&PassiveVehicleWing::wingToRegulatorRatio}};
    const auto scalar=wingScalars.find(property);
    if(scalar!=wingScalars.end()||property=="setpositionoffset"){
        if(!d.wing)throw OriginalConsoleError("Method is not active!");
        if(command.args.empty())throw OriginalConsoleError("Too few arguments, the min no of arguments is 1!");
        if(command.args.size()>1)throw OriginalConsoleError("Too many arguments, the max no of arguments is 1!");
        if(scalar==wingScalars.end())d.wing->positionOffset=readVector(command.args.front(),property);
        else{
            (*d.wing).*(scalar->second)=readFloat(command.args.front());
            if(property=="setregulatetolift")d.wing->regulated=true;
        }
        d.propertySources[property]=command.source;
        return true;
    }
    if(!d.rotational){
        if(nameWithoutPrefix=="automaticreset"||nameWithoutPrefix=="automaticyawstabilization"||nameWithoutPrefix=="automaticpitchstabilization")throw OriginalConsoleError("Method is not active!");
        return false;
    }
    const auto name=property.rfind("set",0)==0||property.rfind("get",0)==0?property.substr(3):property;
    static const std::map<std::string,V3 ObjectRotationalTemplate149::*> vectors={
        {"minrotation",&ObjectRotationalTemplate149::minimum},{"maxrotation",&ObjectRotationalTemplate149::maximum},
        {"pivotposition",&ObjectRotationalTemplate149::pivot},{"maxspeed",&ObjectRotationalTemplate149::maximumSpeed},
        {"acceleration",&ObjectRotationalTemplate149::acceleration},{"continousrotationspeed",&ObjectRotationalTemplate149::constantSpeed}};
    static const std::map<std::string,unsigned> bindings={{"inputtoyaw",0},{"inputtopitch",1},{"inputtoroll",2}};
    const auto vector=vectors.find(name);
    const auto binding=bindings.find(name);
    if(vector==vectors.end()&&binding==bindings.end()&&name!="automaticreset"&&name!="rememberexcessinput"&&
        name!="automaticyawstabilization"&&name!="automaticpitchstabilization"&&name!="lesseryawatspeed")
        return false;
    if(command.args.size()>1)throw OriginalConsoleError("Too many arguments, the max no of arguments is 1!");
    if(command.args.empty())return true;
    const auto& argument=command.args.front();
    auto& rotation=*d.rotational;
    if(vector!=vectors.end()){
        // Same undefined-first-component repair as the installed vehicle loader.
        // The original converter otherwise reuses the preceding component at EOF.
        if(name=="maxrotation"){
            std::istringstream input(argument);float first;
            if(!(input>>first))return true;
        }
        rotation.*(vector->second)=readVector(argument,name);
    }else if(binding!=bindings.end())rotation.input[binding->second]=unsigned(readInteger(argument));
    else if(name=="lesseryawatspeed"){
        // Setter 0x199b24 keeps the previous enabled threshold for later non-positive writes.
        const float threshold=readFloat(argument);
        if(threshold>0)rotation.lesserYawAtSpeed=threshold;
    }else{
        const auto value=readInteger(argument);
        demand(value==0||value==1,"Rotational flag requires a defined boolean argument");
        if(name=="automaticreset")rotation.automaticReset=value!=0;
        else if(name=="rememberexcessinput")rotation.rememberExcess=value!=0;
        else if(name=="automaticyawstabilization")rotation.automaticYawStabilization=value!=0;
        else rotation.automaticPitchStabilization=value!=0;
    }
    d.propertySources[name]=command.source;
    return true;
}
}

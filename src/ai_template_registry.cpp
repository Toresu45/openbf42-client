// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_template_registry.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <stdexcept>
namespace bf {
namespace {
std::string lower(std::string s){for(char& c:s)if(c>='A'&&c<='Z')c+=32;return s;}
float scalar(const std::string& s){size_t n=0;float f=std::stof(s,&n);if(n!=s.size()||!std::isfinite(f))throw std::invalid_argument("invalid finite float");return f;}
// The original Unit console wrappers extract each numeric argument as int;
// authored strength values such as 4.0 therefore become 4 (prefix extraction).
int unitInteger(const std::string& s){std::istringstream in(s);int value=0;if(!(in>>value))throw std::invalid_argument("invalid Unit integer");return value;}
int integer(const std::string& s){size_t n=0;int i=std::stoi(s,&n);if(n!=s.size())throw std::invalid_argument("invalid integer");return i;}
AiDirection angles(std::string s){std::replace(s.begin(),s.end(),'/',' ');std::istringstream in(s);std::string a,b,c,extra;
    if(!(in>>a>>b>>c)||(in>>extra))throw std::invalid_argument("expected three rotation components");
    AiDirection out{{scalar(a),scalar(b),scalar(c)}};for(float& f:out){f*=0x1.1df46ap-6f;f=std::max(-0x1.921fb6p+1f,std::min(0x1.921fb6p+1f,f));}return out;}
constexpr const char* controlScalars[]={"throttlesensitivity","pitchsensitivity","rollsensitivity","yawsensitivity",
    "throttlelookahead","pitchlookahead","rolllookahead","yawlookahead","throttlescale","pitchscale","rollscale","yawscale",
    "lookverticalsensitivity","lookhorizontalsensitivity","lookverticallookahead","lookhorizontallookahead","lookverticalscale","lookhorizontalscale","maxspeedbumpinessfalloff"};
constexpr const char* controlInputs[]={"drivethrottlecontrol","driveturncontrol","aimverticalcontrol","aimhorizontalcontrol","lookverticalcontrol","lookhorizontalcontrol"};
std::optional<unsigned> pluginSlot(const std::string& type){
    if(type=="Cover")return 0;if(type=="Physical")return 1;if(type=="Mobile")return 2;
    if(type=="Unit")return 3;if(type=="Armament")return 4;if(type=="ControlInfo"||type=="ControlInfo3d")return 5;return {};
}
}
int originalAiInputMap(const std::string& name){
    static const std::map<std::string,int> names={
        {"PIYaw",0},
        {"PIPitch",1},
        {"PIRoll",2},
        {"PIThrottle",3},
        {"PIMouseLookX",4},
        {"PIMouseLookY",5},
        {"PICameraX",6},
        {"PICameraY",7},
        {"PIFire",8},
        {"PIAction",9},
        {"PIUse",10},
        {"PIMouseLook",0xb},
        {"PIWalk",0xc},
        {"PIRun",0xd},
        {"PISayAll",0x2c},
        {"PISayTeam",0x2d},
        {"PINextItem",0x2e},
        {"PIPrevItem",0x2f},
        {"PICommunication",0x30},
        {"PIMenuSelect1",0xe},
        {"PIMenuSelect2",0xf},
        {"PIMenuSelect3",0x10},
        {"PIMenuSelect4",0x11},
        {"PIMenuSelect5",0x12},
        {"PIMenuSelect6",0x13},
        {"PIMenuSelect7",0x14},
        {"PIMenuSelect8",0x15},
        {"PIMenuSelect9",0x16},
        {"PIAltFire",0x17},
        {"PIReload",0x18},
        {"PIDrop",0x19},
        {"PIMap",0x32},
        {"PIZoomMap",0x33},
        {"PIToggleCameraMode",0x1a},
        {"PIToggleCamera",0x1b},
        {"PILie",0x1c},
        {"PICrouch",0x1d},
        {"PINone",0x37}
    };auto i=names.find(name);return i==names.end()?-1:i->second;
}
int originalAiInformationType(const std::string& name){
    static const std::map<std::string,int> names={
        {"ITProduction",0},
        {"ITAmmunition",1},
        {"ITRepair",2},
        {"ITUnit",3},
        {"ITAir",4},
        {"ITGround",5},
        {"ITNaval",6},
        {"ITControlpoint",7},
        {"ITRadar",8},
        {"ITAirfield",9},
        {"ITTransportation",10},
        {"ITArtillery",0xb},
        {"ITFixed",0xc},
        {"ITCover",0xd},
        {"ITMobile",0xe},
        {"ITEditors",0xf},
        {"ITTopography",0x10},
        {"ITUnmanned",0x11},
        {"ITLowPriority",0x12},
        {"ITStructure",0x13},
        {"ITBiological",0x14},
        {"ITVegetation",0x15},
        {"ITSoldier",0x16},
        {"ITObstructedView",0x17},
        {"ITNoTemperature",0x18},
        {"ITNoRender",0x19},
        {"ITNoChildRender",0x1a},
        {"ITScaleRender",0x1b},
        {"ITSampling",0x1c},
        {"ITTargetTemperature",0x1d}
    };auto i=names.find(name);return i==names.end()?-1:i->second;
}
int originalAiCombatStrengthType(const std::string& name){
    if(name=="0"||name=="CSTInfantry"||name=="CSTInfantery"||name=="Infantry"||name=="Infantery")return 0;
    const char* suffix[]={"LightArmour","HeavyArmour","NavalArmour","Submarine","Air"};
    for(int i=0;i<5;++i)if(name==std::to_string(i+1)||name==suffix[i]||name==std::string("CST")+suffix[i])return i+1;
    return 6; // includes All, CSTNumberOfTypes and the original unknown branch
}
AiControlProperty::AiControlProperty(){for(auto name:controlScalars)scalars.emplace(name,0.f);scalars.at("maxspeedbumpinessfalloff")=.002f;}
AiInfantryControl AiControlProperty::infantry() const{
    return {scalars.at("throttlesensitivity"),scalars.at("pitchsensitivity"),scalars.at("rollsensitivity"),
        scalars.at("pitchscale"),scalars.at("rollscale"),controls[4],controls[5],cameraMinimum[0],cameraMaximum[0]};
}
const AiTemplatePlugin* AiTemplateRegistry::plugin(const std::string& name) const{auto i=plugins_.find(name);return i==plugins_.end()?nullptr:i->second.get();}
const AiTemplateDefinition* AiTemplateRegistry::definition(const std::string& name) const{auto i=templates_.find(name);return i==templates_.end()?nullptr:&i->second;}
AiObjectClass originalAiObjectClass(const AiTemplateDefinition& definition){
    if(definition.secondary)return definition.commonKnowledge?AiObjectClass::SecondaryShared:AiObjectClass::SecondaryReal;
    return definition.commonKnowledge?AiObjectClass::PrimaryShared:AiObjectClass::PrimaryReal;
}
std::optional<AiInfantryProperties> AiTemplateRegistry::infantryProperties(const std::string& name) const{
    auto t=definition(name);if(!t)return {};auto& m=t->plugins[2];auto& c=t->plugins[5];
    if(!m||!c||m->retired||c->retired||!m->mobile||!c->control||c->type!="ControlInfo")return {};
    return AiInfantryProperties{c->control->infantry(),m->mobile->maxSpeed};
}
AiCommandResult AiTemplateRegistry::command(const std::string& name,const std::vector<std::string>& args,AiDeclarationSource source){
    const auto n=lower(name);auto result=[&](AiCommandStatus status,const std::string& why){return AiCommandResult{status,source.file+":"+std::to_string(source.line)+": "+name+": "+why};};
    auto count=[&](size_t required){if(args.size()!=required)throw std::invalid_argument("wrong argument count");};
    try {
        if(n=="aitemplateplugin.create"){
            count(2);activePlugin_.reset();if(plugins_.count(args[1]))return result(AiCommandStatus::Rejected,"TemplatePlugIn already exists: "+args[1]);
            auto slot=pluginSlot(args[0]);if(!slot)return result(AiCommandStatus::Rejected,"TemplatePlugIn type does not exist: "+args[0]);
            auto p=std::make_shared<AiTemplatePlugin>();p->name=args[1];p->type=args[0];p->slot=*slot;p->source=source;
            if(p->slot==5)p->control.emplace();
            if(p->type=="ControlInfo3d")p->control3d.emplace();
            if(p->type=="Mobile")p->mobile.emplace();
            if(p->type=="Unit")p->unit.emplace();if(p->type=="Armament")p->armament.emplace();
            if(p->type=="Cover")p->cover.emplace();
            plugins_.emplace(p->name,p);activePlugin_=p;return {};
        }
        if(n=="aitemplate.create"){
            count(1);activeTemplate_=nullptr;if(templates_.count(args[0]))return result(AiCommandStatus::Rejected,"Template already exists: "+args[0]);
            AiTemplateDefinition d;d.name=args[0];d.source=source;activeTemplate_=&templates_.emplace(args[0],std::move(d)).first->second;return {};
        }
        if(n=="aitemplateplugin.active"){
            count(1);auto p=plugins_.find(args[0]);activePlugin_=p==plugins_.end()?nullptr:p->second;return {};
        }
        if(n=="aitemplate.active"){
            count(1);auto p=templates_.find(args[0]);activeTemplate_=p==templates_.end()?nullptr:&p->second;return {};
        }
        if(n=="aitemplate.addplugin"){
            count(1);if(!activeTemplate_)return result(AiCommandStatus::Rejected,"No active template");
            auto p=plugins_.find(args[0]);if(p==plugins_.end())return result(AiCommandStatus::Rejected,"TemplatePlugIn does not exist: "+args[0]);
            if(p->second->retired)return result(AiCommandStatus::Rejected,"TemplatePlugIn was deleted by original slot replacement");
            auto slot=p->second->slot;auto old=activeTemplate_->plugins[slot];
            if(old.get()==p->second.get())return result(AiCommandStatus::Rejected,"Native guard: original same-plugin replacement would use a deleted object");
            if(old)plugins_.at(old->name)->retired=true;
            activeTemplate_->plugins[slot]=p->second;activeTemplate_->pluginMask|=1u<<slot;return {};
        }
        if(n.rfind("aitemplate.",0)==0){
            const auto method=n.substr(11);
            if(method=="secondary"){
                if(args.size()!=1)return result(AiCommandStatus::Unsupported,"secondary getter requires the original console result");
                // num_get(bool) 0x802d00..34 writes the retained byte only for 0 or 1.
                // The console invokes the setter even when numeric extraction sets failbit.
                std::istringstream in(args.front());int parsed;
                if((in>>parsed)&&(parsed==0||parsed==1))secondaryArgument_=parsed!=0;
                if(!activeTemplate_)return result(AiCommandStatus::Rejected,"No active template");
                activeTemplate_->secondary=secondaryArgument_;return {};
            }
            if(method!="addtype"&&method!="degeneration"&&method!="allowedtimediff"&&method!="basictemp"&&method!="commonknowledge")return result(AiCommandStatus::Unsupported,"template command not recovered");
            count(1);if(!activeTemplate_)return result(AiCommandStatus::Rejected,"No active template");
            if(method=="addtype"){const int type=originalAiInformationType(args[0]);if(type>=0)activeTemplate_->informationTypes|=1u<<unsigned(type);}
            else if(method=="commonknowledge")activeTemplate_->commonKnowledge=integer(args[0])!=0;
            else if(method=="degeneration")activeTemplate_->degeneration=scalar(args[0]);
            else if(method=="allowedtimediff")activeTemplate_->allowedTimeDiff=scalar(args[0]);
            else activeTemplate_->basicTemp=scalar(args[0]);return {};
        }
        if(n.rfind("aitemplateplugin.",0)!=0)return result(AiCommandStatus::Unsupported,"not an AI template command");
        if(!activePlugin_)return result(AiCommandStatus::Rejected,"No active template plugin");
        auto& p=*activePlugin_;if(p.retired)return result(AiCommandStatus::Rejected,"TemplatePlugIn was deleted by original slot replacement");
        const auto method=n.substr(17);bool handled=false;
        if(p.cover&&(method=="covervalue"||method=="transparency")){
            count(1);(method=="covervalue"?p.cover->coverValue:p.cover->transparency)=scalar(args[0]);handled=true;
        }
        if(p.control){
            auto& c=*p.control;auto value=c.scalars.find(method);
            if(value!=c.scalars.end()){count(1);value->second=scalar(args[0]);handled=true;}
            for(size_t i=0;i<6;++i)if(method==controlInputs[i]){count(1);c.controls[i]=unsigned(originalAiInputMap(args[0]));handled=true;}
            if(method=="setcamerarelativeminrotationdeg"){count(1);c.cameraMinimum=angles(args[0]);handled=true;}
            if(method=="setcamerarelativemaxrotationdeg"){count(1);c.cameraMaximum=angles(args[0]);handled=true;}
        }
        if(p.control3d){
            auto& c=*p.control3d;
            if(method=="maxclimbangle"||method=="maxrollangle"){
                count(1);
                (method=="maxclimbangle"?c.maxClimbAngle:c.maxRollAngle)=scalar(args[0]);
                handled=true;
            }
            std::optional<unsigned>* input=nullptr;
            if(method=="driverollcontrol")input=&c.driveRoll;
            if(method=="drivepitchcontrol")input=&c.drivePitch;
            if(method=="aimthrottlecontrol")input=&c.aimThrottle;
            if(method=="aimrollcontrol")input=&c.aimRoll;
            if(input){count(1);*input=unsigned(originalAiInputMap(args[0]));handled=true;}
        }
        if(p.mobile){
            auto& m=*p.mobile;
            if(method=="vehiclenumber"){count(1);m.vehicleNumber=integer(args[0]);handled=true;}
            auto setFloat=[&](const char* key,float& field){if(method==key){count(1);field=scalar(args[0]);handled=true;}};
            setFloat("maxspeed",m.maxSpeed);setFloat("turnradius",m.turnRadius);
            setFloat("coversearchradius",m.coverSearchRadius);setFloat("lodheight",m.lodHeight);setFloat("avoidcollisionlookahead",m.avoidCollisionLookAhead);
            if(method=="isturnable"){count(1);m.isTurnable=integer(args[0])!=0;handled=true;}
            if(method=="setsoundsphereradius"||method=="sethearingprobability"){count(2);std::array<float,2> values{{scalar(args[0]),scalar(args[1])}};
                (method=="setsoundsphereradius"?m.soundSphereRadius:m.hearingProbability)=values;handled=true;}
        }
        if(p.unit){
            auto& u=*p.unit;
            if(method=="equipmenttype"){count(1);u.equipmentType=unitInteger(args[0]);handled=true;}
            if(method=="selectkey"||method=="setselectkey"){count(1);u.selectKey=unsigned(originalAiInputMap(args[0]));handled=true;}
            if(method=="setbattlestrength"||method=="setstrategicstrength"){
                count(2);const int index=method=="setbattlestrength"?originalAiCombatStrengthType(args[0]):unitInteger(args[0]);
                const int value=unitInteger(args[1]);const int size=method=="setbattlestrength"?6:2;
                if(index<0||index>=size)throw std::invalid_argument("native guard: Unit strength index outside original allocation");
                if(method=="setbattlestrength")u.battleStrength[size_t(index)]=value;else u.strategicStrength[size_t(index)]=value;
                handled=true;
            }
            if(method=="setusenopathfindingtogettoobject"||method=="sethasexposedsoldier"||method=="setalwaystargetsoldier"){
                count(1);const bool value=unitInteger(args[0])!=0;
                if(method=="setusenopathfindingtogettoobject")u.useNoPathfindingToGetToObject=value;
                else if(method=="sethasexposedsoldier")u.hasExposedSoldier=value;else u.alwaysTargetSoldier=value;
                handled=true;
            }
        }
        if(p.armament&&method=="setisantiaircraft"){count(1);p.armament->isAntiAircraft=unitInteger(args[0])!=0;handled=true;}
        if(p.type=="Physical"&&method=="setstrtype"){count(1);p.strengthType=originalAiCombatStrengthType(args[0]);handled=true;}
        if(!handled)return result(AiCommandStatus::Unsupported,"property not recovered for "+p.type);
        p.propertySources[method]=std::move(source);return {};
    }catch(const std::exception& e){return result(AiCommandStatus::Rejected,e.what());}
}
}

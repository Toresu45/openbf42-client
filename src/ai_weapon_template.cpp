// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_weapon_template.hpp"
#include <cmath>
#include <sstream>
#include <stdexcept>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
std::string lower(std::string s){for(char& c:s)if(c>='A'&&c<='Z')c+=32;return s;}
float scalar(const std::string& s){size_t n=0;const float v=std::stof(s,&n);if(n!=s.size()||!std::isfinite(v))throw std::invalid_argument("invalid finite float");return v;}
int integer(const std::string& s){std::istringstream stream(s);int value=0;if(!(stream>>value))throw std::invalid_argument("invalid integer");return value;}
}
bool originalAiInitializeWeaponTemplate(AiWeaponTemplate& t,float drag,float gravity,float velocity,int material,int ammo,int product){
    if(t.initialized)return false;
    t.drag=drag;t.gravityModifier=gravity;if(t.exitVelocity==0)t.exitVelocity=velocity;
    t.initialized=true;t.material=material;t.ammunitionProduct=product;t.ammunition=ammo;return true;
}
std::shared_ptr<AiWeaponTemplate> AiWeaponTemplateRegistry::named(const std::string& name)const{const auto i=templates_.find(name);return i==templates_.end()?nullptr:i->second;}
AiCommandResult AiWeaponTemplateRegistry::command(const std::string& name,const std::vector<std::string>& args,AiDeclarationSource source){
    const auto n=lower(name);auto result=[&](AiCommandStatus status,const std::string& why){return AiCommandResult{status,source.file+":"+std::to_string(source.line)+": "+name+": "+why};};
    auto count=[&](size_t value){if(args.size()!=value)throw std::invalid_argument("wrong argument count");};
    try {
        if(n.rfind("weapontemplate.",0)!=0)return result(AiCommandStatus::Unsupported,"not a weapon template command");
        const auto method=n.substr(15);
        if(method=="create"){
            count(1);active_.reset();if(templates_.count(args[0]))return result(AiCommandStatus::Rejected,"Weapon template already exists: "+args[0]);
            active_=std::make_shared<AiWeaponTemplate>();active_->name=args[0];active_->source=source;templates_.emplace(args[0],active_);return {};
        }
        if(method=="active"){count(1);active_=named(args[0]);return {};}
        if(!active_)return result(AiCommandStatus::Rejected,"No active weapon template");
        auto& t=*active_;bool handled=false;
        auto boolean=[&](const char* key,bool& field){if(method==key){count(1);field=integer(args[0])!=0;handled=true;}};
        boolean("burst",t.burst);boolean("indirect",t.indirect);boolean("isthrown",t.isThrown);boolean("healing",t.healing);boolean("useaimeronly",t.useAimerOnly);
        auto number=[&](const char* key,float& field){if(method==key){count(1);field=scalar(args[0]);handled=true;}};
        number("drag",t.drag);number("minrange",t.minimumRange);number("maxrange",t.maximumRange);number("setsoundsphereradius",t.soundSphereRadius);
        number("exitvelocity",t.exitVelocity);number("deviation",t.deviation);
        if(method=="deviationcorrectiontime"){count(1);t.deviationCorrectionTime=scalar(args[0]);t.inverseDeviationCorrectionTime=t.deviationCorrectionTime==0?0:1.f/t.deviationCorrectionTime;handled=true;}
        if(method=="weaponactivate"||method=="weaponfire"){
            count(1);const unsigned input=unsigned(originalAiInputMap(args[0]));
            (method=="weaponactivate"?t.activationInput:t.fireInput)=input;handled=true;
        }
        if(method=="setstrength"){
            count(2);const int type=originalAiCombatStrengthType(args[0]);
            if(type<0||type>=6)return result(AiCommandStatus::Rejected,"Native guard: original strength setter would index outside its six fields");
            t.battleStrength[size_t(type)]=integer(args[1]);handled=true;
        }
        if(!handled)return result(AiCommandStatus::Unsupported,"weapon template command not recovered");
        t.propertySources[method]=std::move(source);return {};
    }catch(const std::exception& e){return result(AiCommandStatus::Rejected,e.what());}
}
}

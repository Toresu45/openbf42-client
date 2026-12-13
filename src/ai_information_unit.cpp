// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_information_unit.hpp"
#include "binary.hpp"
#include <cmath>
namespace bf {
float originalAiInformationAmmoAt(AiInformationUnitState& state,double time,const AiInformationUnitProviders& p){
    if(time<=state.lastAmmoTime)return state.ammoFraction;
    state.lastAmmoTime=time;
    if(!p.hasArmament)return 1; // original early return does not write cached fraction
    demand(bool(p.weapons)&&bool(p.templateAmmunition),"Missing original IPIArmament ammo providers");
    const auto* list=&p.weapons();size_t index=0;float total=0;
    for(;;){const auto& current=p.weapons();demand(&current==list,"Native guard: original ammo vector storage changed mid-traversal");if(index==current.size())break;demand(index<current.size(),"Native guard: original ammo iterator passed end");
        auto* weapon=current[index++];if(!weapon)continue;demand(bool(weapon->getAmmo),"Missing original weapon ammo query");const float amount=float(weapon->getAmmo());if(amount<0)return 1;total+=amount;
    }
    const float initial=float(p.templateAmmunition());state.ammoFraction=initial<=0?1:total/initial;return state.ammoFraction;
}
float originalAiInformationUnitFactor(float cachedAmmo,float health){
    const float first=float(std::fma(.5,double(originalAiSCurve(cachedAmmo)),.25));
    return float(std::fma(.25,double(originalAiSCurve(health)),double(first)));
}
void originalAiUpdateInformationUnitAt(AiInformationUnitState& state,double time,const AiInformationUnitProviders& p){
    demand(bool(p.physicalHealth)&&bool(p.unit),"Missing original Information physical/Unit providers");
    originalAiInformationAmmoAt(state,time,p);const float health=p.physicalHealth();
    state.factor=originalAiInformationUnitFactor(state.ammoFraction,health);
    // calculateStrengths clamps the stored factor, then converts the original
    // integer Unit arrays to float before each single-precision multiply.
    if(state.factor<0)state.factor=0;else if(1<state.factor)state.factor=1;
    const auto& unit=p.unit();for(unsigned i=0;i<6;++i)state.battle[i]=state.factor*float(unit.battleStrength[i]);
    for(unsigned i=0;i<2;++i)state.strategic[i]=state.factor*float(unit.strategicStrength[i]);
}
void originalAiInitializeInformationUnitAt(AiInformationUnitState& state,const std::function<double()>& time,const AiInformationUnitProviders& p){
    demand(bool(time),"Missing original AI timer provider");state={};state.ammoFraction=originalAiInformationAmmoAt(state,time(),p);state.factor=1;
    originalAiUpdateInformationUnitAt(state,time(),p);
}
float originalAiInformationAmmo(AiInformationUnitState& s,float t,const AiInformationUnitProviders& p){return originalAiInformationAmmoAt(s,t,p);}
void originalAiUpdateInformationUnit(AiInformationUnitState& s,float t,const AiInformationUnitProviders& p){originalAiUpdateInformationUnitAt(s,t,p);}
void originalAiInitializeInformationUnit(AiInformationUnitState& s,const std::function<float()>& t,const AiInformationUnitProviders& p){
    demand(bool(t),"Missing original AI timer provider");originalAiInitializeInformationUnitAt(s,[&]{return double(t());},p);
}

}

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_template_registry.hpp"
namespace bf {
// WeaponTemplate is shared and mutated by the FIRST actual IWeapon::init.
// It is separate from an AIObject/AITemplate or the FireArms object template.
struct AiWeaponTemplate {
    std::string name;AiDeclarationSource source;
    bool burst=false,indirect=false,initialized=false,isThrown=false,healing=false,useAimerOnly=false;
    int material=-1,ammunitionProduct=0,ammunition=0;
    float drag=0,minimumRange=0,maximumRange=0,projectileStrength=0,soundSphereRadius=0,exitVelocity=0,gravityModifier=0;
    float deviation=5,deviationCorrectionTime=10,inverseDeviationCorrectionTime=.1f;
    std::array<int,6> battleStrength{};
    // Constructor0x66d698 does not initialize +40/+44. An absent declaration
    // is an unavailable value, not an invented PINone/PIFire default.
    std::optional<unsigned> activationInput,fireInput;
    std::map<std::string,AiDeclarationSource> propertySources;
};
// Exact WeaponTemplate::init one-shot cache; projectile lifecycle is owned by
// the actual IWeapon initializer, before these values are committed.
bool originalAiInitializeWeaponTemplate(AiWeaponTemplate&,float drag,float gravityModifier,float exitVelocity,
    int material,int ammunition,int ammunitionProduct);
class AiWeaponTemplateRegistry {
    std::map<std::string,std::shared_ptr<AiWeaponTemplate>> templates_;
    std::shared_ptr<AiWeaponTemplate> active_;
public:
    // Receives existing ordered CON execution; never independently scans files.
    AiCommandResult command(const std::string&,const std::vector<std::string>&,AiDeclarationSource={});
    std::shared_ptr<AiWeaponTemplate> named(const std::string&)const;
    const AiWeaponTemplate* active()const{return active_.get();}
    size_t size()const{return templates_.size();}
};
}

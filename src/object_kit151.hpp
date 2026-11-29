// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_template_registry.hpp"
namespace bf {
struct ObjectKitTemplate151 {
    int type=6,kitTeam=0,itemType=-1,itemIndex=-1,itemTeam=-1;
    float timeToLiveAfterDeath=30;
    // Retail leaves this byte unwritten. Only an explicit 1 enables subsequent team changes.
    std::optional<bool> teamChange;
    std::string healthBarIcon,healthBarFullIcon;
    std::vector<std::string> weaponIcons;
    std::map<int,std::string> icons,names,activeNames;
    mutable std::vector<int> priority; // Kit constructor fills the empty template vector.
};
struct ObjectKitPartTemplate151 {
    // The original bone-manager ordinal resolves to this case-insensitive
    // name. No session-independent numeric ordinal can be inferred from it.
    std::optional<std::string> bone;
    std::optional<int> copyLinksCount; // The template ctor does not initialize this word.
    std::map<int,std::string> teamGeometry;
    bool overrideAirMovementInhibitations=false; // ActiveKitPartTemplate +1c8.
    struct ActiveProperties {
        simd::float3 activeAcceleration{},passiveAcceleration{};
        int trigger=55,activater=55;
        uint32_t positiveMask=0,negativeMask=0;
        std::optional<float> burstTime,burstInterval; // Unwritten by the original constructor.
        float activeHeatPerTick=0,passiveHeatPerTick=0,coolingPerTick=0,damping=1,effectPersistenceFrames=0;
        std::string defaultEffect;
        struct Animations { std::string fallback,lower,upper; };
        Animations standing,airborne,crouching,lying;
    };
    std::shared_ptr<ActiveProperties> active;
};
struct ObjectKitItem151 {
    int team=-1,ownerId=-1,type=-1,index=-1;
    bool enabled=true;
};
bool applyOriginalKitProperty151(ObjectTemplateDeclaration&,const std::string&,const AiStartupCommand&,
    std::map<std::string,std::string>& retained,OriginalConsoleBoolArgument&);
void originalConstructKit151(ObjectNode&,const ObjectKitTemplate151&,ObjectKitItem151&,
    const std::function<std::optional<int>(ObjectNode&)>& itemIndex,
    const std::function<void(const std::string&)>& report);
}

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstdint>
#include <string>
namespace bf {
struct OriginalObjectTemplateClass132 {const char* name;uint32_t classId;};
// Exact names/CIDs registered by the eight original ObjTempl modules. This is
// metadata, not an implemented factory and not cross-module prefix-match order.
// Successful construction precedes template-ID publication in the original.
inline constexpr std::array<OriginalObjectTemplateClass132,42> originalObjectTemplateClasses132{{
    {"ANDCompositeObjectiveTemplate",0x94b8},
    {"ActiveKitPart",0x94bc},
    {"AnimatedBundle",0x949c},
    {"AreaObject",0x94b3},
    {"BFSoldier",0x9493},
    {"Bundle",0x9471},
    {"Camera",0x9472},
    {"ControlPoint",0x94a5},
    {"DestroyTargetObjectiveTemplate",0x94b6},
    {"EffectBundle",0x9474},
    {"Emitter",0x9475},
    {"Engine",0x9476},
    {"EntryPoint",0x9477},
    {"FireArms",0x9494},
    {"FireArmsBundle",0x9499},
    {"Flag",0x949a},
    {"FlagBase",0x94a2},
    {"FloatingBundle",0x9478},
    {"FreeCamera",0x948b},
    {"HandFireArms",0x9497},
    {"Item",0x9492},
    {"Kit",0x9496},
    {"KitPart",0x94a3},
    {"LandingGear",0x94ae},
    {"LensFlare",0x9479},
    {"Light",0x947a},
    {"LodObject",0x94a7},
    {"ObjectSpawner",0x94a1},
    {"Obstacle",0x94af},
    {"Particle",0x947b},
    {"PlayerControlObject",0xc4c2},
    {"Projectile",0x9495},
    {"RotationalBundle",0x947d},
    {"SeatObject",0xc4c6},
    {"SimpleObject",0x947e},
    {"SonarObject",0xc4c9},
    {"SpawnPoint",0x949d}, // BFSpawnSystemModule replaces the base module's same-name registration.
    {"Spring",0x9481},
    {"SpriteParticle",0x94a0},
    {"SupplyDepot",0x94a4},
    {"TimerObjectiveTemplate",0x94bb},
    {"Wing",0x9483},
}};
inline const OriginalObjectTemplateClass132* originalObjectTemplateClass132(const std::string& name){
    for(const auto& type:originalObjectTemplateClasses132){
        size_t i=0;for(;i<name.size()&&type.name[i];++i){
            auto a=name[i],b=type.name[i];if(a>='A'&&a<='Z')a+='a'-'A';if(b>='A'&&b<='Z')b+='a'-'A';
            if(a!=b)break;
        }
        if(i==name.size()&&!type.name[i])return &type;
    }
    return nullptr;
}
}

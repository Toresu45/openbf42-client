// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_template_constructors140.hpp"
#include "object_template_registry.hpp"
#include <stdexcept>

namespace bf {
namespace {
constexpr std::array<ObjectTemplateConstructor140,32> constructors{{
    {"ANDCompositeObjectiveTemplate",0x94b8,0x94bd,0x000e2510,false},
    {"ActiveKitPart",0x94bc,0x94a3,0x000c3c24,true},
    {"AnimatedBundle",0x949c,0x9471,0x000c87b4,true},
    {"AreaObject",0x94b3,0x9471,0x000caee4,true},
    {"BFSoldier",0x9493,0x9471,0x000dce4c,true},
    {"ControlPoint",0x94a5,0x949c,0x000e368c,true},
    {"DestroyTargetObjectiveTemplate",0x94b6,0x94b5,0x000e4844,false},
    {"Engine",0x9476,0x947d,0x00051e58,true},
    {"EntryPoint",0x9477,0x947e,0x00168568,false},
    {"FireArms",0x9494,0x949c,0x000eb6c4,true},
    {"FireArmsBundle",0x9499,0x9471,0x000ef3b4,true},
    {"Flag",0x949a,0x9492,0x000f0234,true},
    {"FlagBase",0x94a2,0x947e,0x000f0c08,false},
    {"FloatingBundle",0x9478,0x947d,0x00055ed4,true},
    {"HandFireArms",0x9497,0x9494,0x000f1a3c,true,2},
    {"Item",0x9492,0x9471,0x000f2918,true},
    {"Kit",0x9496,0x9492,0x000f3688,true},
    {"KitPart",0x94a3,0x9471,0x000f3d90,true},
    {"LandingGear",0x94ae,0x947d,0x00056908,true},
    {"LensFlare",0x9479,0x947e,0x000c206c,false},
    {"Light",0x947a,0x947e,0x0008e5b0,false},
    {"ObjectSpawner",0x94a1,0x947e,0x00152660,false},
    {"Obstacle",0x94af,0x9471,0x00153638,true},
    {"PlayerControlObject",0xc4c2,0x9471,0x00159074,true},
    {"Projectile",0x9495,0x9471,0x0015ce14,true,0x42,0x1f,8},
    {"SeatObject",0xc4c6,0x9471,0x0015dfd8,true},
    {"SonarObject",0xc4c9,0x9471,0x0015f0b4,true},
    {"SpawnPoint",0x949d,0x947e,0x003c85b4,false},
    {"Spring",0x9481,0x9471,0x00057074,true,0,0x10,8},
    {"SupplyDepot",0x94a4,0x947e,0x0016137c,false},
    {"TimerObjectiveTemplate",0x94bb,0x94b5,0x001621ac,false},
    {"Wing",0x9483,0x947d,0x000579d4,true},
}};
bool sameName(std::string_view a,std::string_view b){
    if(a.size()!=b.size())return false;
    for(size_t i=0;i<a.size();++i){
        const auto lower=[](char c){return c>='A'&&c<='Z'?char(c-'A'+'a'):c;};
        if(lower(a[i])!=lower(b[i]))return false;
    }
    return true;
}
}
const std::array<ObjectTemplateConstructor140,32>& originalTemplateConstructors140(){return constructors;}
const ObjectTemplateConstructor140* originalTemplateConstructor140(std::string_view name){
    for(const auto& constructor:constructors)if(sameName(name,constructor.name))return &constructor;
    return nullptr;
}
const ObjectTemplateConstructor140* originalTemplateConstructor140(uint32_t id){
    for(const auto& constructor:constructors)if(constructor.classId==id)return &constructor;
    return nullptr;
}
bool originalTemplateHasBundleBase(uint32_t classId){
    if(const auto* ctor=originalTemplateConstructor140(classId))return ctor->bundleBase;
    switch(classId){
        case 0x9471: case 0x947d: case 0x94a7: case 0x9472: case 0x948b: case 0x9474:return true;
        default:return false;
    }
}
void initializeOriginalTemplateDeclaration140(ObjectTemplateDeclaration& value,
                                             const ObjectTemplateConstructor140& constructor){
    if(value.assignedId||value.templateClass!=constructor.classId||
       originalTemplateConstructor140(constructor.classId)!=&constructor)
        throw std::logic_error("Original template constructor must precede manager publication");
    value.baseFlags=constructor.baseFlags;
    value.simplePhysicsFlags=constructor.simplePhysicsFlags;
    value.simplePhysicsKnownMask=0x7f; // Original base does not initialize bit7.
    value.collisionGroups=constructor.collisionGroups;
    value.permanentGrip=1;value.hasArmor=false;value.destroyed=0;
}
}

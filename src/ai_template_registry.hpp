// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_steering.hpp"
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>
namespace bf {
// AI's stream operators use case-sensitive names and different unknown values.
int originalAiInputMap(const std::string&);
int originalAiInformationType(const std::string&);
int originalAiCombatStrengthType(const std::string&);
struct AiDeclarationSource {std::string file;size_t line=0;};
struct AiControlProperty {
    // Original float fields +4..+0x4c; the names retain setter meaning instead
    // of conflating look sensitivities with pitch/roll movement sensitivities.
    std::map<std::string,float> scalars;
    std::array<unsigned,6> controls{{55,55,55,55,55,55}};
    AiDirection cameraMinimum{{-0x1.921fb6p+1f,-0x1.921fb6p+1f,-0x1.921fb6p+1f}};
    AiDirection cameraMaximum{{0x1.921fb6p+1f,0x1.921fb6p+1f,0x1.921fb6p+1f}};
    AiControlProperty();
    AiInfantryControl infantry() const;
};
struct AiMobileProperty {
    int vehicleNumber=-1;
    float maxSpeed=0,turnRadius=0,coverSearchRadius=0,lodHeight=.75f;
    std::array<float,2> soundSphereRadius{{10,100}},hearingProbability{{.01f,.1f}};
    float avoidCollisionLookAhead=5;bool isTurnable=false;
};
struct AiUnitProperty {
    // Original AISettings getters return exactly 6 battle and 2 strategic types.
    int ammunition=-1,equipmentType=777;
    std::array<int,6> battleStrength{};
    std::array<int,2> strategicStrength{};
    unsigned selectKey=14;
    bool initialized=false,useNoPathfindingToGetToObject=false;
    bool hasExposedSoldier=false,alwaysTargetSoldier=false;
};
struct AiArmamentProperty {bool initialized=false,isAntiAircraft=false;};
struct AiControl3dProperty {
    float maxClimbAngle=0,maxRollAngle=0;
    // The derived constructor leaves the four input IDs unwritten.
    std::optional<unsigned> driveRoll,drivePitch,aimThrottle,aimRoll;
};
struct AiCoverProperty {
    // AITemplateCover +8/+14. Bounds/portal initialization is a separate
    // shared-template runtime operation; these declarations do not mark it ready.
    // Original first-object initialization replaces sentinel -1 in this SAME
    // shared field. Mutable permits that lazy runtime write through the retained
    // const declaration; later authored setters still update the same value.
    mutable float coverValue=1;
    float transparency=0;
};
struct AiTemplatePlugin {
    std::string name,type;unsigned slot=0;AiDeclarationSource source;
    std::optional<AiControlProperty> control;
    std::optional<AiMobileProperty> mobile;
    std::optional<AiUnitProperty> unit;
    std::optional<AiArmamentProperty> armament;
    std::optional<AiCoverProperty> cover;
    int strengthType=0;
    // Metadata guard for the original deleting replacement call. Named aliases
    // are retained for diagnostics, never dereferenced as a deleted live object.
    bool retired=false;
    std::map<std::string,AiDeclarationSource> propertySources;
    std::optional<AiControl3dProperty> control3d;
};
struct AiTemplateDefinition {
    std::string name;AiDeclarationSource source;
    std::array<std::shared_ptr<const AiTemplatePlugin>,6> plugins{};
    uint32_t pluginMask=0,informationTypes=0;
    float degeneration=0,allowedTimeDiff=0,basicTemp=0;
    bool commonKnowledge=false,secondary=false; // AITemplate ctor +0x18/+0x19.
};
enum class AiObjectClass {PrimaryReal,PrimaryShared,SecondaryReal,SecondaryShared};
// AITemplate::createObject tests secondary first, then commonKnowledge.
// Classification does not construct or silently substitute unsupported classes.
AiObjectClass originalAiObjectClass(const AiTemplateDefinition&);
enum class AiCommandStatus {Applied,Unsupported,Rejected};
struct AiCommandResult {AiCommandStatus status=AiCommandStatus::Applied;std::string diagnostic;};
struct AiInfantryProperties {AiInfantryControl control;float mobileMaxSpeed=0;};
class AiTemplateRegistry {
    std::map<std::string,std::shared_ptr<AiTemplatePlugin>> plugins_;
    std::map<std::string,AiTemplateDefinition> templates_;
    std::shared_ptr<AiTemplatePlugin> activePlugin_;
    AiTemplateDefinition* activeTemplate_=nullptr;
    bool secondaryArgument_=false; // ConsoleClass505 argument byte, shared across invocations in this console world.
public:
    AiTemplateRegistry()=default;
    AiTemplateRegistry(const AiTemplateRegistry&)=delete;
    AiTemplateRegistry& operator=(const AiTemplateRegistry&)=delete;
    // Receives one already-admitted command and tokenized/substituted arguments
    // from the shared script dispatcher. Does not scan archives or execute run,
    // include, conditions, or game.isAiLevel. Unsupported commands are explicit.
    AiCommandResult command(const std::string&,const std::vector<std::string>&,
        AiDeclarationSource={});
    const AiTemplatePlugin* plugin(const std::string&) const;
    const AiTemplateDefinition* definition(const std::string&) const;
    const AiTemplatePlugin* activePlugin() const{return activePlugin_.get();}
    const AiTemplateDefinition* activeTemplate() const{return activeTemplate_;}
    std::optional<AiInfantryProperties> infantryProperties(const std::string&) const;
    size_t pluginCount() const{return plugins_.size();}
    size_t templateCount() const{return templates_.size();}
};
}

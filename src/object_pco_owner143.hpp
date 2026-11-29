// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_identity_registry.hpp"
#include "object_graph.hpp"
#include "ai_startup.hpp"
#include "console_arguments.hpp"
#include <array>
#include <list>
#include <memory>
#include <map>
#include <optional>
#include <set>
namespace bf {
struct ObjectTemplateDeclaration;
// Fields consumed by the recovered native PCO constructor and initialization.
// Unimplemented properties retain declaration diagnostics and cannot silently
// become these defaults when a concrete object is constructed.
struct ObjectStationCameraTemplate150 {
    int32_t pcoId=-1,cameraId=0;
    bool hasTarget=false,inside=true,chase=true,frontChase=true,flyBy=true;
    bool trace=false,externTrace=false,toggleMouseLook=false;
    simd::float3 outsideHudOffset={0,0,0};
};
struct VehicleCameraFrameHistory;
struct ObjectStationCamera150 {
    const ObjectStationCameraTemplate150* definition=nullptr;
    int32_t pcoId=-1;
    bool traceValid=false,outsideHud=false;
    float savedVehicleFov=1; // Camera +0x26c, constructor 0x163174.
    int viewMode=3,previousViewMode=3;
    std::shared_ptr<VehicleCameraFrameHistory> viewHistory{};
    uint32_t traceObjectId=0;
    std::optional<uint64_t> localTraceProjectile;
    float temporaryTime=-1;
    simd::float4x4 savedExternalTransform=matrix_identity_float4x4;
    simd::float4x4 externalTransform=matrix_identity_float4x4;
};
struct ObjectSeatTemplate150 {
    uint32_t flags=0;
    std::string upperAnimation,lowerAnimation;
    float leftAngleMultiplier=.6f,rightAngleMultiplier=.6f,headMaxAngleMultiplier=.6f;
    float upAngleMultiplier=.4f,downAngleMultiplier=.4f;
};
struct ObjectPcoTemplate143 {
    int32_t id=-1;uint32_t flags=0;
    simd::float3 exitPosition={0,0,0},exitRotation={0,0,0};
    simd::float3 alternateExitPosition={0,0,0};
    int guiIndex=0,primaryAmmoBar=0,crosshairType=0,vehicleCategory=0,vehicleType=20,toolTipType=47;
    std::string crosshairIcon="hk.tga",vehicleIcon;
    simd::float2 vehicleIconPosition={0,0};
    int weaponIcons=0,secondaryAmmoBar=0,minimapIconSize=16;
    std::string primaryAmmoIcon,secondaryAmmoIcon,minimapIcon="Minimap/minimap_icon_common_16x16.tga";
    bool hasTurretIcon=false,artilleryPosition=false,submarinePosition=false,sonarPosition=false;
    bool hasRestrictedExit=false,dontClearTeamOnExit=false,disableSpawnPointsOnEnter=false;
    simd::float3 nameTagOffset={0,0,0};
    float dirBarXScale=100,dirBarYScaleAbove=100,dirBarYScaleBelow=100;
    float dirBarRotate=0,dirBarYScaleMin=0,dirBarYScaleMax=0;
    float submarineHudDepthModifier=0,submarineHudDirModifier=0;
    bool destroyOnExit=false;
    float forwardMod=-1,cameraDelayTime=0,cameraDelayDistance=0;
    float exitSpeedMod=1,vehicleFov=0;
    int vehicleCameraShake=-1; // CameraShakeTriggers ordinal, independent of the soldier ASM's state IDs.
    std::vector<int32_t> allowedPositionIds;
    // Only maximumDepth is initialized in the constructor before submarineData.
    std::optional<std::array<float,7>> submarineData;
    float maximumDepth=-1;
};
AiStartupCommandResult applyOriginalSeatTemplate150(ObjectTemplateDeclaration*,const AiStartupCommand&,std::map<std::string,std::string>&);
AiStartupCommandResult applyOriginalPcoTemplate143(ObjectTemplateDeclaration&,const AiStartupCommand&,std::map<std::string,std::string>&,std::map<std::string,OriginalConsoleBoolArgument>&,int& cameraShakeArgument);
class ObjectPcoRegistry143 {
    std::map<uint32_t,ObjectNode*> objects_;
public:
    void add(const ObjectIdentityEntry& entry){objects_.emplace(entry.id,entry.object);}
    void remove(const ObjectIdentityEntry& entry){objects_.erase(entry.id);}
    const auto& objects()const{return objects_;}
};
struct ObjectPcoConstruction143 {
    int32_t id=-1;
    ObjectNode* activeCamera=nullptr;void* player=nullptr;
    int32_t cameraIndex=0;
    ObjectNode* selectedCamera()const;
    std::list<ObjectNode*> cameras,inputObjects;
    std::map<int32_t,ObjectNode*> pcos;
    std::vector<ObjectNode*> weapons; // Registered in original linked-child order at +0x174.
    std::set<uint32_t> inputObjectIds;
    std::vector<int32_t> positionIds;
    std::vector<ObjectNode*> spawnPoints;
    std::optional<float> field198;
    float field19c=-1,field1a0=-1,field1bc=0;
    int32_t field1a4=-1;
    bool field118=false,field1a8=false,field1b8=false;
    simd::float3 alternateExitPosition={0,0,0};
    int32_t team=0;uint32_t teamReferences=0; // PCO+190/+194.
    void setTeam(int t){team=t;++teamReferences;}
    void clearTeam(bool retain){if(--teamReferences==0&&!retain)team=0;}
};
struct ObjectPcoServices143 {
    ObjectPcoRegistry143* manager=nullptr;
    CollisionTraversalContext* traversal=nullptr;
    std::function<ObjectPcoConstruction143*(ObjectNode&)> pco;
    std::function<std::shared_ptr<const ObjectTemplateDeclaration>(ObjectNode&)> definition;
    std::function<ObjectStationCamera150*(ObjectNode&)> camera;
    std::function<uint32_t(ObjectNode&)> objectId;
};
ObjectPcoConstruction143 originalConstructPco143(ObjectNode&,const ObjectPcoTemplate143&);
// Admits the actual currently implemented Simple/Bundle/PCO child classes.
// Camera/weapon/other input classes require their concrete owners first.
void originalInitializePco143(ObjectNode&,const ObjectIdentityEntry&,ObjectPcoConstruction143&,const ObjectPcoServices143&);
}

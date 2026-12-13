// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_template_registry.hpp"
#include "object_world_registry.hpp"
#include "object_response_construction.hpp"
#include "object_game_context.hpp"
#include "ai_object_physical.hpp"
#include <list>
namespace bf {
class PlayerConstruction;
struct AiPlayerInput;
class FreeCameraNetworkMemory;
class FreeCameraNetworkable;
class NetworkableInfoManager;
struct ObjectNetworkableClassInfo {
    uint32_t classId=0,factoryAddress=0;
};
struct ObjectFreeCameraNetworkServices {
    // Read the actual current global association on each original read. Null
    // is an established absent manager; a missing reader is unknown state.
    std::function<NetworkableInfoManager*()> infoManager;
    std::function<std::optional<ObjectNetworkableClassInfo>(uint32_t)> classInfo;
    FreeCameraNetworkMemory* memory=nullptr;
    std::function<uint8_t()> enableFreeCamera;
    std::function<void(uint16_t)> removeRegisteredObject;
};
struct ObjectFreeCameraServices {
    ObjectIdentityRegistry* identities=nullptr;
    ObjectWorldRegistry* world=nullptr;
    ObjectResponseRegistry* responses=nullptr;
    ObjectGameContext* game=nullptr;
    std::function<bool()> aiMainPresent;
    ObjectSoundInitializationServices sound;
    const PortalMeshBindings* portals=nullptr;
    PortalManager* portalManager=nullptr;
    CollisionTraversalContext* traversal=nullptr;
    std::optional<ObjectFreeCameraNetworkServices> network;
};
// Concrete authored FreeCamera construction with actual shared object owners.
// Admits its default geometry/child/AI-free Bundle template. A declared network
// component uses its concrete factory, authored metadata and shared pools.
// Camera/PCO identities below normalize the original distinct interfaces to
// their actual IObject owner; they are not children or fabricated new objects.
class ObjectFreeCameraOwner {
    struct Impl;std::shared_ptr<Impl> impl;
public:
    using SetVehicle=std::function<void(PlayerConstruction&,ObjectNode*,int)>;
    ObjectFreeCameraOwner(std::shared_ptr<const ObjectTemplateDeclaration>,ObjectFreeCameraServices);
    ObjectFreeCameraOwner(const ObjectFreeCameraOwner&)=delete;
    ObjectFreeCameraOwner& operator=(const ObjectFreeCameraOwner&)=delete;
    void construct();
    void initialize();
    void destroyConstructed();
    bool constructed()const;
    bool initialized()const;
    ObjectNode* allocatedObject()const;
    ObjectNode& object()const;
    const ObjectIdentityEntry* identity()const;
    StaticObjectResponse* response(ObjectNode&)const;
    const AiObjectPhysicsNode* physicsNode(ObjectNode&)const;
    const ObjectTemplateDeclaration& definition()const;
    const std::string& name()const;
    void setName(const std::string&);
    int inputId()const;
    int32_t field170()const;
    void setNetworkField170(int32_t);
    void setUpdateFrequencyType(uint32_t);
    std::optional<uint32_t> establishedUpdateFrequencyType()const;
    const void* networkableObjectComponent()const;
    FreeCameraNetworkable* networkable()const;
    const char* networkableFailure()const;
    const std::list<ObjectNode*>& cameras()const;
    const std::map<int,ObjectNode*>& pcos()const;
    const std::vector<int>& pcoPositions()const;
    ObjectNode* activeCamera()const;
    int cameraId()const{return 0;}
    int pcoId()const{return 0;}
    bool cameraTransform(float,simd::float4x4&)const;
    int viewMode()const;
    bool setViewMode(int,ObjectNode* target=nullptr,bool transition=false);
    bool cameraActive()const;
    void setCameraActive(bool);
    bool isOccupied()const{return true;}
    PlayerConstruction* occupyingPlayer()const;
    void forgetPlayer(const PlayerConstruction&);
    void enter(PlayerConstruction*,bool,const SetVehicle&);
    void exit(bool,const SetVehicle&);
    // Exact inherited empty-Bundle path. Rejects children introduced outside
    // this factory instead of pretending to forward their messages.
    void handleMessage(int,PlayerConstruction*)const;
    void applyFlightInput(const AiPlayerInput&,float seconds);
    void updateTerrainHeight(const std::function<float(float,float)>& terrainHeight);
    void replayInput(const AiPlayerInput&,PlayerConstruction&,bool freeFlight,float seconds,
        const std::function<float(float,float)>& terrainHeight);
};
}

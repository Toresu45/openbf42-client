// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_free_camera_owner.hpp"
#include "object_initialization.hpp"
#include "ai_player_input.hpp"
#include "soldier_look.hpp"
#include <cmath>
#include "free_camera_networkable.hpp"
#include "networkable_info.hpp"
#include "portal_mesh.hpp"
namespace bf {
struct ObjectFreeCameraOwner::Impl {
    std::shared_ptr<const ObjectTemplateDeclaration> definition;
    ObjectFreeCameraServices services;
    ObjectNode object;ObjectIdentityEntry identity;ObjectTemplateFlags templateFlags;
    std::shared_ptr<StaticObjectResponse> response;
    std::optional<AiObjectPhysicsNode> physics;
    std::optional<ObjectConstructionTailState> tail;
    std::string name;
    bool allocated=false,constructed=false,initialized=false;
    // BPlayerObject ctor bytes +e8/+e9/+ea. Only input ID is consumed here.
    int8_t inputId=-1;
    // BObject+68's actual INetworkable owner, initially null.
    std::unique_ptr<FreeCameraNetworkable> networkableObject;
    const char* networkFailure=nullptr;
    int32_t field170=-1; // FreeCamera ctor168b10, consumed by network init.
    std::optional<uint32_t> receivedUpdateFrequencyType;
    PlayerConstruction* player=nullptr; // FreeCamera +128
    bool cameraActive=false; // +12c
    std::list<ObjectNode*> cameras; // +130, normalized actual ICamera owners
    std::map<int,ObjectNode*> pcos; // +13c, normalized actual PCO owners
    std::vector<int> pcoPositions; // +14c, remains empty in FreeCamera::init
    int viewMode=3; // +158, no Camera::setViewMode constructor call here
    explicit Impl(std::shared_ptr<const ObjectTemplateDeclaration> d,ObjectFreeCameraServices s)
        :definition(std::move(d)),services(std::move(s)){}
    void validate()const {
        demand(bool(definition),"FreeCamera requires actual shared template lookup");const auto& d=*definition;
        demand(d.templateClass==0x948b&&(d.baseFlags&~0x20u)==0&&d.simplePhysicsFlags==0x10&&
            (d.simplePhysicsKnownMask&0x7f)==0x7f&&d.permanentGrip==1&&d.collisionGroups==0&&
            !d.hasArmor&&!d.destroyed&&!d.portalPassing.enabled&&
            simd::all(d.portalPassing.coordinate==simd::float3{0,0,0})&&d.geometryName.empty()&&
            d.aiTemplateName.empty()&&d.lodSelectorName.empty()&&d.children.empty()&&
            d.sound&&d.sound->performances().empty()&&d.sound->filenames().empty()&&d.sound->attachToListener==0,
            "FreeCamera requires its recovered empty/default Bundle construction path");
    }
    void construct(const std::shared_ptr<Impl>& keepAlive){
        validate();demand(!allocated,"FreeCamera factory reentry/partial reconstruction is not admitted");
        allocated=true;object.templateClass=definition->templateClass;
        object.flags=0x02090400;object.cachedBoundingRadius=.01f;
        templateFlags=originalObjectTemplateFlagBinding(definition);object.objectTemplate=&templateFlags;
        identity.object=&object;services.identities->constructIdentity(identity);
        services.world->bind(identity,{[keepAlive]{return keepAlive->object.boundingRadius(*keepAlive->services.traversal);},
            [keepAlive]{return keepAlive->name;},0});
        tail.emplace(definition->destroyed);
        physics.emplace(originalAiStaticPhysicsNode());
        if(definition->simplePhysicsFlags&2)object.updateFlags(0x200);
        originalConstructStaticObjectResponse(object,response,
            {uint8_t(definition->simplePhysicsFlags),uint8_t(definition->simplePhysicsKnownMask),
             [this]{return definition->permanentGrip;},[this]{return definition->collisionGroups;}},
            [this](ObjectNode& value){services.responses->addObject(value);});
        if(definition->simplePhysicsFlags&0x20)object.updateFlags(0x80);
        originalConstructObjectDecal(object,*tail,
            {[this]{return uint8_t(definition->simplePhysicsFlags);},uint8_t(definition->simplePhysicsKnownMask),{}});
        originalConstructObjectUpdateArmor(object,
            {[this]{return definition->destroyed;},[this]{return definition->hasArmor;},{}});
        const bool createAi=services.game->admitsAiComponent(services.aiMainPresent,
            [this]{return !definition->aiTemplateName.empty();});
        demand(!createAi,"Admitted FreeCamera unexpectedly requires an AI component factory");
        auto sound=services.sound;sound.templateClass=[this]{return definition->templateClass;};
        originalInitializeObjectSound(object,*tail,*definition->sound,sound);
        originalConstructObjectPortalPassing(object,{[this]{return services.game->getIsAiLevel();},
            [this]{return definition->portalPassing.enabled;},[this]{return definition->portalPassing.coordinate;},services.portalManager});
        originalInitializeBundleChildren(object,definition->children.size(),{});
        // FreeCamera's own default state is now constructed. The two calls
        // remain separate: grid registration occurs before update registration.
        object.updateFlags(0x808);object.updateFlags(0x1000);
        constructed=true;
    }
    bool createNetworkable(){
        // setNetworkableComp18f6e8 rereads the live template declaration.
        if(definition->networkableInfo.empty())return true;
        demand(services.network.has_value(),"FreeCamera network construction requires actual manager/class/pool sources");
        const auto& s=*services.network;
        demand(bool(s.infoManager),"Missing actual NetworkableInfo manager association");
        if(!s.infoManager()){networkFailure="descriptor manager unavailable";return false;}
        demand(bool(s.classInfo),"Missing actual networkable ClassManager lookup");
        const auto registered=s.classInfo(FreeCameraNetworkable::classId);
        if(!registered){networkFailure="FreeCamera network class unavailable";return false;}
        demand(registered->classId==FreeCameraNetworkable::classId&&registered->factoryAddress==0x80c55c,
            "Registered networkable class requires its actual recovered factory");
        demand(s.memory,"FreeCamera factory requires actual shared network memory pools");
        auto created=originalCreateFreeCameraNetworkable(0x58165ffe,nullptr,*s.memory);
        if(!created){networkFailure="FreeCamera network factory returned no component";return false;}
        // The original helper ignores init's bool result, then resolves info.
        created->initialize(object,[this]{return field170;},s.enableFreeCamera);
        const auto name=definition->networkableInfo;
        auto* manager=s.infoManager();
        demand(manager,"Native guard: NetworkableInfo manager disappeared during component initialization");
        const auto* info=manager->getInfo(name);
        created->setInfo(info);
        if(!info){created->release();networkFailure="descriptor absent from level";return false;}
        created->setPriority(info->priority());
        // FreeCamera's BComposite/BObject setComponent both query
        // IObjectComponent; this actual class does not expose it. The
        // INetworkable slot then queries, releases old, stores and retains.
        demand(created->supportsInterface(0x58165ffe),"Concrete camera component lost INetworkable");
        if(networkableObject){networkableObject->release();networkableObject.reset();}
        networkFailure=nullptr;networkableObject=std::move(created);
        networkableObject->addRef();
        networkableObject->release(); // setNetworkableComp releases factory ref.
        return true;
    }
    void initialize(){
        demand(constructed,"FreeCamera init precedes actual construction");
        ObjectInitializationServices init;
        init.networkableInfo=[this](ObjectNode& value){demand(&value==&object,"FreeCamera template query lost owner");return definition->networkableInfo;};
        init.createNetworkable=[this](ObjectNode& value){
            demand(&value==&object,"FreeCamera network attachment lost actual object identity");
            (void)createNetworkable(); // initNetworkableComp169ca8 ignores false.
        };
        init.queryPlayerControl=[this](ObjectNode& value){demand(&value==&object,"FreeCamera control query lost owner");return true;};
        init.gamePortalGate=[this]{return services.game->getIsAiLevel();};
        init.portals=services.portals;init.portalManager=services.portalManager;init.traversal=services.traversal;
        init.queryWeaponInit=[this](ObjectNode& value){demand(&value==&object,"FreeCamera weapon query lost owner");return std::function<void()>();};
        originalInitializeSimpleObject(object,init);
        cameras.push_back(&object);pcos.emplace(0,&object);
        initialized=true;
    }
};
ObjectFreeCameraOwner::ObjectFreeCameraOwner(std::shared_ptr<const ObjectTemplateDeclaration> definition,ObjectFreeCameraServices services)
    :impl(std::make_shared<Impl>(std::move(definition),std::move(services))){
    const auto& s=impl->services;
    demand(s.identities&&s.world&&s.responses&&s.game&&s.traversal,"FreeCamera requires actual shared identity/world/response/Game owners");
}
void ObjectFreeCameraOwner::construct(){impl->construct(impl);}
void ObjectFreeCameraOwner::initialize(){impl->initialize();}
void ObjectFreeCameraOwner::destroyConstructed(){
    auto& s=*impl;if(!s.allocated)return;
    demand(!s.object.parent&&!s.object.firstChild&&!s.object.lod,"FreeCamera cleanup requires its admitted standalone graph");
    s.object.updateFlags(0,0x29c39);
    if(s.response){s.services.responses->removeObject(s.object);s.object.response=nullptr;s.object.collisionCache=nullptr;s.response.reset();}
    s.physics.reset();
    if(s.tail&&s.tail->sound){demand(bool(s.tail->sound->release),"FreeCamera cleanup needs actual sound release");s.tail->sound->release();s.tail->sound.reset();}
    s.object.updateFlags(0,0x29838);s.services.identities->unregisterObject(s.identity);
    s.services.world->unbindAfterObjectDeletion(s.object);
    s.networkableObject.reset();s.allocated=s.constructed=s.initialized=false;
}
bool ObjectFreeCameraOwner::constructed()const{return impl->constructed;}
bool ObjectFreeCameraOwner::initialized()const{return impl->initialized;}
ObjectNode* ObjectFreeCameraOwner::allocatedObject()const{return impl->allocated?&impl->object:nullptr;}
ObjectNode& ObjectFreeCameraOwner::object()const{demand(impl->constructed,"FreeCamera object requested before constructor completion");return impl->object;}
const ObjectIdentityEntry* ObjectFreeCameraOwner::identity()const{return impl->allocated?&impl->identity:nullptr;}
StaticObjectResponse* ObjectFreeCameraOwner::response(ObjectNode& value)const{return impl->allocated&&&value==&impl->object?impl->response.get():nullptr;}
const AiObjectPhysicsNode* ObjectFreeCameraOwner::physicsNode(ObjectNode& value)const{return impl->allocated&&&value==&impl->object&&impl->physics?&*impl->physics:nullptr;}
const ObjectTemplateDeclaration& ObjectFreeCameraOwner::definition()const{demand(bool(impl->definition),"Missing FreeCamera declaration");return *impl->definition;}
const std::string& ObjectFreeCameraOwner::name()const{return impl->name;}
void ObjectFreeCameraOwner::setName(const std::string& name){
    auto& value=object();
    if(!impl->name.empty())value.updateFlags(0,0x8000);
    impl->name=name;value.updateFlags(0x8000);
}
int ObjectFreeCameraOwner::inputId()const{object();return impl->inputId;}
int32_t ObjectFreeCameraOwner::field170()const{object();return impl->field170;}
void ObjectFreeCameraOwner::setNetworkField170(int32_t value){object();impl->field170=value;}
void ObjectFreeCameraOwner::setUpdateFrequencyType(uint32_t value){object().updateFrequencyType=value;impl->receivedUpdateFrequencyType=value;}
std::optional<uint32_t> ObjectFreeCameraOwner::establishedUpdateFrequencyType()const{object();return impl->receivedUpdateFrequencyType;}
const void* ObjectFreeCameraOwner::networkableObjectComponent()const{object();return impl->networkableObject.get();}
FreeCameraNetworkable* ObjectFreeCameraOwner::networkable()const{object();return impl->networkableObject.get();}
const char* ObjectFreeCameraOwner::networkableFailure()const{
    if(impl->definition->networkableInfo.empty())return "template has no networkableInfo";
    return impl->networkFailure?impl->networkFailure:"network initialization did not attach a component";
}
const std::list<ObjectNode*>& ObjectFreeCameraOwner::cameras()const{object();return impl->cameras;}
const std::map<int,ObjectNode*>& ObjectFreeCameraOwner::pcos()const{object();return impl->pcos;}
const std::vector<int>& ObjectFreeCameraOwner::pcoPositions()const{object();return impl->pcoPositions;}
ObjectNode* ObjectFreeCameraOwner::activeCamera()const{return &object();}
bool ObjectFreeCameraOwner::cameraTransform(float,simd::float4x4& out)const{out=object().worldTransform();return true;}
int ObjectFreeCameraOwner::viewMode()const{object();return impl->viewMode;}
bool ObjectFreeCameraOwner::setViewMode(int requested,ObjectNode*,bool){object();impl->viewMode=0;return requested==0;}
bool ObjectFreeCameraOwner::cameraActive()const{object();return impl->cameraActive;}
void ObjectFreeCameraOwner::setCameraActive(bool value){object();impl->cameraActive=value;}
PlayerConstruction* ObjectFreeCameraOwner::occupyingPlayer()const{object();return impl->player;}
void ObjectFreeCameraOwner::forgetPlayer(const PlayerConstruction& player){if(impl->player==&player)impl->player=nullptr;}
void ObjectFreeCameraOwner::enter(PlayerConstruction* player,bool,const SetVehicle& setVehicle){
    object();if(!player)return;
    impl->player=player;
    demand(bool(setVehicle),"FreeCamera enter requires actual BFPlayer setVehicle");
    setVehicle(*impl->player,&impl->object,0);
}
void ObjectFreeCameraOwner::exit(bool,const SetVehicle& setVehicle){
    object();if(!impl->player)return;
    demand(bool(setVehicle),"FreeCamera exit requires actual BFPlayer setVehicle");
    setVehicle(*impl->player,nullptr,-1);
    impl->player=nullptr;impl->viewMode=0;
}
void ObjectFreeCameraOwner::handleMessage(int,PlayerConstruction*)const{
    demand(!object().firstChild&&definition().children.empty(),"FreeCamera Bundle message forwarding requires actual constructed children");
    // BundleTemplate ctor1963dc sets +18c false. This admitted declaration
    // has no command changing it, so the only postchild branch is absent.
}
void ObjectFreeCameraOwner::applyFlightInput(const AiPlayerInput& input,float seconds){
    auto& node=object();
    const float pitch=input.get(5),yaw=input.get(4),strafe=input.get(0),forward=input.get(3);
    if(node.parent||(std::abs(pitch)<.01f&&std::abs(yaw)<.01f&&std::abs(strafe)<.01f&&std::abs(forward)<.01f))return;
    const auto& speeds=*impl->services.game->freeCameraSpeeds;
    float speed=speeds.base;
    if(input.test(12))speed*=speeds.slow;
    if(input.test(13))speed*=speeds.fast;
    auto pose=node.worldTransform();
    const simd::float3x3 old{pose.columns[0].xyz,pose.columns[1].xyz,pose.columns[2].xyz};
    // Displacement uses the axes before this input rotates the camera.
    pose.columns[3].xyz+=old.columns[0]*(seconds*(20.f*(strafe*speed)));
    pose.columns[3].xyz+=old.columns[2]*(seconds*(20.f*(forward*speed)));
    const auto looked=originalFreeCameraLook(old,100.f*(yaw*seconds),100.f*(pitch*seconds));
    for(unsigned axis=0;axis<3;++axis)pose.columns[axis].xyz=looked.columns[axis];
    node.setRootAbsoluteTransformation(pose);
}
void ObjectFreeCameraOwner::updateTerrainHeight(const std::function<float(float,float)>& terrainHeight){
    auto& node=object();
    if(node.flags&0x1000){
        auto position=node.worldPosition();
        const float minimum=terrainHeight(position.x,position.z)+1.f;
        demand(std::isfinite(minimum),"Invalid terrain height for player camera");
        if(position.y<minimum){position.y=minimum;node.setPhysicsPosition(position);}
    }
}
void ObjectFreeCameraOwner::replayInput(const AiPlayerInput& input,PlayerConstruction& player,bool freeFlight,float seconds,
        const std::function<float(float,float)>& terrainHeight){
    auto& node=object();
    demand(!node.parent&&!node.firstChild&&!(node.flags&0x200)&&impl->physics&&impl->player==&player,
        "Camera correction requires its occupied static camera root");
    if(input.test(23))handleMessage(7,&player);
    for(unsigned button=14;button<=22;++button)if(input.test(button))handleMessage(int(button)-4,&player);
    if(freeFlight)applyFlightInput(input,seconds);
    updateTerrainHeight(terrainHeight);
    // The static node skips mobile integration. No collision dispatch is
    // needed after reset for this childless root without flag 0x200.
    impl->services.world->drainGrid();
    impl->services.responses->resetCollisionCheck();
}
}

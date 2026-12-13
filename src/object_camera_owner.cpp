// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_camera_owner.hpp"
#include "portal_mesh.hpp"

namespace bf {
struct ObjectManagerCameraOwner::Impl {
    ObjectManagerCameraServices services;
    ObjectNode object;
    ObjectIdentityEntry identity;
    ObjectTemplateFlags templateFlags;
    std::shared_ptr<const ObjectTemplateDeclaration> definition;
    std::shared_ptr<StaticObjectResponse> response;
    std::optional<AiObjectPhysicsNode> physics;
    std::optional<ObjectConstructionTailState> tail;
    std::string name;
    bool allocated=false,cached=false,initialized=false;
    // Only the constructor's default-root view-mode path is admitted. Other
    // camera render/interpolation state has no consumers in this owner.
    uint32_t viewMode=3,previousViewMode=3;
    bool modeTransitionFlag=false;
    explicit Impl(ObjectManagerCameraServices s):services(std::move(s)){}
    void validateDefaultTemplate()const {
        const auto& d=*definition;
        demand(d.templateClass==0x9472&&d.name=="ObjectManagerCamera"&&d.baseFlags==0&&
            d.simplePhysicsFlags==0x10&&(d.simplePhysicsKnownMask&0x7f)==0x7f&&d.permanentGrip==1&&
            d.collisionGroups==0&&!d.hasArmor&&!d.destroyed&&!d.portalPassing.enabled&&
            simd::all(d.portalPassing.coordinate==simd::float3{0,0,0})&&d.geometryName.empty()&&
            d.aiTemplateName.empty()&&d.lodSelectorName.empty()&&d.networkableInfo.empty()&&d.children.empty()&&d.propertySources.empty()&&
            d.sound&&d.sound->performances().empty()&&d.sound->filenames().empty()&&d.sound->attachToListener==0,
            "ObjectManager Camera requires its freshly constructed default template");
    }
    void construct(const std::shared_ptr<Impl>& keepAlive) {
        allocated=true;
        object.templateClass=definition->templateClass;
        // Actual BObject defaults precede its shared identity registration.
        object.flags=0x02090400;object.cachedBoundingRadius=.01f;
        templateFlags=originalObjectTemplateFlagBinding(definition);object.objectTemplate=&templateFlags;
        identity.object=&object;services.identities->constructIdentity(identity);
        services.world->bind(identity,{
            [keepAlive]{return keepAlive->object.boundingRadius(*keepAlive->services.traversal);},
            [keepAlive]{return keepAlive->name;},0});
        // SimpleObject constructor, before Bundle/RotationalBundle/Camera.
        tail.emplace(definition->destroyed);
        physics.emplace(originalAiStaticPhysicsNode()); // proven default static node
        if(definition->simplePhysicsFlags&2)object.updateFlags(0x200);
        originalConstructStaticObjectResponse(object,response,
            {uint8_t(definition->simplePhysicsFlags),uint8_t(definition->simplePhysicsKnownMask),
             [this]{return definition->permanentGrip;},[this]{return definition->collisionGroups;}},
            [this](ObjectNode& value){services.responses->addObject(value);});
        if(definition->simplePhysicsFlags&0x20)object.updateFlags(0x80);
        originalConstructObjectDecal(object,*tail,
            {[this]{return uint8_t(definition->simplePhysicsFlags);},uint8_t(definition->simplePhysicsKnownMask),{}});
        // Fresh Camera geometry string is empty: the original lookup/attach
        // branch is absent, not supplied a fabricated empty geometry object.
        originalConstructObjectUpdateArmor(object,
            {[this]{return definition->destroyed;},[this]{return definition->hasArmor;},{}});
        const bool createAi=services.game->admitsAiComponent(services.aiMainPresent,
            [this]{return !definition->aiTemplateName.empty();});
        demand(!createAi,"Default manager Camera unexpectedly requires an AI component factory");
        auto sound=services.sound;sound.templateClass=[this]{return definition->templateClass;};
        originalInitializeObjectSound(object,*tail,*definition->sound,sound);
        originalConstructObjectPortalPassing(object,{[this]{return services.game->getIsAiLevel();},
            [this]{return definition->portalPassing.enabled;},[this]{return definition->portalPassing.coordinate;},services.portalManager});
        // Bundle calls its actual child loop, empty for this fresh template.
        originalInitializeBundleChildren(object,definition->children.size(),{});
        // RotationalBundle's two separate derived-constructor flag calls.
        object.updateFlags(0x1000);object.updateFlags(8);
        // Camera initializes mode3 then calls setViewMode(3,null,false). Its
        // fresh root has no IPlayerControlObject (8294f8/82902c), so the mode3
        // path sets +270 false and copies old mode3 to +260, with no renderer,
        // parent-camera, soldier-view or LOD-selector calls.
        demand(!object.parent&&!object.firstChild,"Manager Camera constructor lost fresh root state");
        viewMode=3;modeTransitionFlag=false;previousViewMode=viewMode;
    }
    void initialize() {
        ObjectInitializationServices init;
        init.networkableInfo=[this](ObjectNode& value){demand(&value==&object,"Camera network query lost owner");return std::string();};
        init.queryPlayerControl=[this](ObjectNode& value){demand(&value==&object,"Camera interface query lost owner");return false;};
        init.directAiInit=[this](ObjectNode& value){demand(&value==&object,"Camera AI query lost owner");return std::function<void()>();};
        init.gamePortalGate=[this]{return services.game->getIsAiLevel();};
        init.portals=services.portals;init.portalManager=services.portalManager;init.traversal=services.traversal;
        init.queryWeaponInit=[this](ObjectNode& value){demand(&value==&object,"Camera weapon query lost owner");return std::function<void()>();};
        originalInitializeSimpleObject(object,init);
        initialized=true;
    }
};
ObjectManagerCameraOwner::ObjectManagerCameraOwner(ObjectManagerCameraServices services)
:impl(std::make_shared<Impl>(std::move(services))) {
    const auto& s=impl->services;
    demand(s.createTemplate&&s.identities&&s.world&&s.responses&&s.game&&s.traversal,
        "Manager Camera requires actual shared template/world/response/Game owners");
}
ObjectNode& ObjectManagerCameraOwner::getCamera() {
    if(impl->cached)return impl->object;
    demand(!impl->allocated,"Manager Camera factory reentry/failed partial construction is not admitted");
    impl->definition=impl->services.createTemplate("Camera","ObjectManagerCamera");
    demand(bool(impl->definition),"Original manager Camera template creation returned null");
    impl->validateDefaultTemplate();
    impl->construct(impl);
    impl->cached=true; // 1a4de8: before flags, init and name, not after them
    impl->object.updateFlags(0,0x800);
    impl->initialize();
    if(!impl->name.empty())impl->object.updateFlags(0,0x8000);
    impl->name="Camera";impl->object.updateFlags(0x8000);
    return impl->object;
}
ObjectNode* ObjectManagerCameraOwner::allocatedObject()const{return impl->allocated?&impl->object:nullptr;}
ObjectNode* ObjectManagerCameraOwner::cachedObject()const{return impl->cached?&impl->object:nullptr;}
void ObjectManagerCameraOwner::clearCache(){impl->cached=false;}
void ObjectManagerCameraOwner::destroyConstructed(){
    auto& s=*impl;if(!s.allocated)return;
    demand(!s.object.parent&&!s.object.firstChild&&!s.object.lod,"Manager Camera cleanup requires its standalone root");
    s.object.updateFlags(0,0x29c39);
    if(s.response){
        s.services.responses->removeObject(s.object);
        s.object.response=nullptr;s.object.collisionCache=nullptr;s.response.reset();
    }
    s.physics.reset();
    if(s.tail&&s.tail->sound){
        demand(bool(s.tail->sound->release),"Manager Camera cleanup requires its sound release");
        s.tail->sound->release();s.tail->sound.reset();
    }
    s.object.updateFlags(0,0x29838);
    s.services.identities->unregisterObject(s.identity);
    s.services.world->unbindAfterObjectDeletion(s.object);
    s.allocated=s.initialized=false;
}
StaticObjectResponse* ObjectManagerCameraOwner::response(ObjectNode& object)const {
    return impl->allocated&&&object==&impl->object?impl->response.get():nullptr;
}
const AiObjectPhysicsNode* ObjectManagerCameraOwner::physicsNode(ObjectNode& object)const {
    return impl->allocated&&&object==&impl->object&&impl->physics?&*impl->physics:nullptr;
}
const ObjectIdentityEntry* ObjectManagerCameraOwner::identity()const{return impl->allocated?&impl->identity:nullptr;}
const std::string& ObjectManagerCameraOwner::name()const{return impl->name;}
bool ObjectManagerCameraOwner::initialized()const{return impl->initialized;}
}

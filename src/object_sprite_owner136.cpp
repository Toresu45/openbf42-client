// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_sprite_owner136.hpp"
#include <algorithm>
namespace bf {
ParticleSystemConstruction136* ParticleSystemRegistry136::create(Definition definition,const Build& build){
    demand(definition&&definition->templateClass==0x94a0,"ParticleSystem requires its SpriteParticle geometry template");
    if(!definition->spriteGeometryBuilt){demand(bool(build),"ParticleSystem construction needs its actual resource build");if(!build(*definition))return nullptr;}
    auto value=std::make_unique<ParticleSystemConstruction136>();
    value->definition=std::move(definition);value->projectedLightmap=value->definition->spriteProjectedLightmap;
    auto* result=value.get();result->geometry.radius=[result]{return result->radius;};
    // ParticleSystem ctor registers globally first; createGeometry appends to
    // the template's instance vector only after that constructor returns.
    storage_.push_back(std::move(value));systems_.push_back(result);
    if(result->projectedLightmap)projected_.push_back(result);
    instances_[result->definition].push_back(result);return result;
}
void ParticleSystemRegistry136::addRef(ParticleSystemConstruction136& value){
    demand(!value.released&&value.references!=UINT32_MAX,"Invalid ParticleSystem reference increment");++value.references;
}
void ParticleSystemRegistry136::release(ParticleSystemConstruction136& value){
    demand(!value.released&&value.references,"Invalid ParticleSystem release");if(--value.references)return;
    demand(!value.particleCount,"Populated ParticleSystem requires its actual particle clear owner");
    // 321188 erases the first matching vector entry, then D1 removes global and
    // projected entries. Native storage remains stable for diagnostics.
    auto& values=instances_.at(value.definition);auto at=std::find(values.begin(),values.end(),&value);
    if(at!=values.end())values.erase(at);
    systems_.erase(std::remove(systems_.begin(),systems_.end(),&value),systems_.end());
    projected_.erase(std::remove(projected_.begin(),projected_.end(),&value),projected_.end());
    value.released=true;
}
const std::vector<ParticleSystemConstruction136*>& ParticleSystemRegistry136::instances(const Definition& definition)const{
    static const std::vector<ParticleSystemConstruction136*> empty;
    const auto at=instances_.find(definition);return at==instances_.end()?empty:at->second;
}
struct ObjectSpriteOwner136::Impl {
    std::shared_ptr<const ObjectTemplateDeclaration> definition;
    ObjectSpriteServices136 services;
    ObjectNode object;ObjectIdentityEntry identity;ObjectTemplateFlags flags;
    ParticleSystemConstruction136* internalGeometry=nullptr;
    ParticleSystemConstruction136* componentGeometry=nullptr;
    float radius=1;
    bool allocated=false,bound=false,constructed=false,released=false,remove=false;
    Impl(std::shared_ptr<const ObjectTemplateDeclaration> d,ObjectSpriteServices136 s):definition(std::move(d)),services(std::move(s)){}
    void construct(){
        demand(!allocated,"SpriteParticleNew cannot repeat a partial constructor");
        demand(definition&&definition->templateClass==0x94a0,"SpriteParticleNew owner requires its exact original class");
        allocated=true;object.templateClass=definition->templateClass;object.flags=0x02090400;
        object.cachedBoundingRadius=.01f;object.compositeFlagDispatch=false;
        flags=originalObjectTemplateFlagBinding(definition);object.objectTemplate=&flags;
        identity.object=&object;services.identities->constructIdentity(identity);
        services.world->bind(identity,{[this]{return radius;},[]{return std::string();},0});bound=true;
        internalGeometry=services.particles->create(definition,services.buildGeometry);
        // BObject<IObject>::setComponent(IGeometry). ParticleSystem exposes
        // IGeometry/IRenderable, not IObjectComponent or collision interfaces.
        componentGeometry=internalGeometry;
        object.geometry=componentGeometry?&componentGeometry->geometry:nullptr;
        if(componentGeometry)object.updateFlags(0x800000);else object.updateFlags(0,0x800000);
        object.updateFlags(0x280020);
        if(componentGeometry)services.particles->addRef(*componentGeometry);
        object.updateFlags(8);constructed=true;
    }
    void destroy(){
        if(object.destroyed)return;
        object.updateFlags(1);services.destruction->enqueue(object);object.destroyed=true;
    }
    void teardown(){
        if(!allocated||released)return;
        object.updateFlags(0,0x29838);services.identities->unregisterObject(identity);
        if(bound){services.world->unbindAfterObjectDeletion(object);bound=false;}
        if(componentGeometry)services.particles->release(*componentGeometry);
        componentGeometry=nullptr;object.geometry=nullptr;released=true;
        // Original Sprite destructor only invokes BObject D2. Its internal
        // createGeometry reference is released by handleUpdate's empty/remove
        // branch, not implicitly by this destructor. Keep that distinct ref.
    }
};
ObjectSpriteOwner136::ObjectSpriteOwner136(std::shared_ptr<const ObjectTemplateDeclaration> d,ObjectSpriteServices136 s)
    :impl_(std::make_unique<Impl>(std::move(d),std::move(s))){
    const auto& services=impl_->services;demand(services.identities&&services.world&&services.destruction&&services.particles,
        "SpriteParticleNew needs actual shared identity, world, destruction and ParticleSystem owners");
}
ObjectSpriteOwner136::~ObjectSpriteOwner136(){if(impl_->allocated&&!impl_->released){try{impl_->teardown();}catch(...){std::terminate();}}}
void ObjectSpriteOwner136::construct(){impl_->construct();}
void ObjectSpriteOwner136::initialize(){object().initFromTemplate();}
void ObjectSpriteOwner136::removeParticleSystem(){object();impl_->remove=true;}
void ObjectSpriteOwner136::destroy(){object();impl_->destroy();}
void ObjectSpriteOwner136::immediateDestroy(){object().updateFlags(0,0x29c39);impl_->teardown();}
void ObjectSpriteOwner136::updateEmptySystem(){
    auto& o=object();auto* geometry=impl_->internalGeometry;if(!geometry)return;
    demand(!geometry->particleCount,"Populated SpriteParticleNew needs its actual ParticleSystem update");
    o.updateFlags(0,0x1802);
    if(impl_->remove){impl_->services.particles->release(*geometry);impl_->destroy();impl_->internalGeometry=nullptr;}
}
ObjectNode& ObjectSpriteOwner136::object()const{demand(impl_->constructed&&!impl_->released,"SpriteParticleNew is not live");return impl_->object;}
ObjectNode* ObjectSpriteOwner136::allocatedObject()const{return impl_->allocated?&impl_->object:nullptr;}
const ObjectIdentityEntry* ObjectSpriteOwner136::identity()const{return impl_->allocated?&impl_->identity:nullptr;}
ParticleSystemConstruction136* ObjectSpriteOwner136::particleSystem()const{return impl_->internalGeometry;}
bool ObjectSpriteOwner136::removalRequested()const{return impl_->remove;}
bool ObjectSpriteOwner136::released()const{return impl_->released;}
ObjectPrecacheInstance136 ObjectSpriteOwner136::precacheInstance(){return {&object(),[this]{initialize();},[this]{destroy();},[this]{return impl_->definition->templateClass;},[this]{removeParticleSystem();}};}
}

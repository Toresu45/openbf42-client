// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_particle_owner140.hpp"
namespace bf {
struct ObjectParticleOwner140::Impl {
    std::shared_ptr<const ObjectTemplateDeclaration> definition;ObjectParticleServices140 services;
    ObjectNode object;ObjectIdentityEntry identity;ObjectTemplateFlags flags;
    std::unique_ptr<PointPhysicsConstruction140> point;
    std::shared_ptr<StandardMeshInstance> geometry;
    std::array<float,4> samples{};uint32_t born=0;
    bool allocated=false,bound=false,counted=false,constructed=false,released=false;
    Impl(std::shared_ptr<const ObjectTemplateDeclaration>d,ObjectParticleServices140 s):definition(std::move(d)),services(std::move(s)){}
    void construct(){
        demand(!allocated&&definition&&definition->templateClass==0x947b&&definition->particle,"Particle constructor needs its actual fresh template");
        allocated=true;object.flags=0x02090400;object.cachedBoundingRadius=.01f;object.templateClass=definition->templateClass;
        flags=originalObjectTemplateFlagBinding(definition);object.objectTemplate=&flags;
        identity.object=&object;services.common.identities->constructIdentity(identity);
        services.common.world->bind(identity,{[this]{return object.boundingRadius(*services.common.traversal);},[]{return std::string();},0});bound=true;
        ++*services.liveParticleCount;counted=true;
        const auto& p=*definition->particle;
        // Stores at f8/fc/100/104 follow precisely these four shared-Rand calls.
        samples={services.random->sample(p.lifetime),services.random->sample(p.size),services.random->sample(p.gravity),services.random->sample(p.drag)};
        object.updateFlags(0x1008);
        point=std::make_unique<PointPhysicsConstruction140>(services.pointFramesBeforeSleep());
        point->owner=&object; // explicit setCompositeObject before setComponent.
        ++point->references; // Composite IPhysicsNode direct component slot.
        point->drag=samples[3];services.physics->add(point->registration);
        object.updateFlags(0,0x200);
        born=services.rendererFrame();
        if(!p.cachedGeometry&&!definition->geometryName.empty())p.cachedGeometry=services.findGeometry(definition->geometryName);
        if(p.cachedGeometry)if(auto created=services.createGeometry(p.cachedGeometry))
            originalSetSimpleObjectGeometry(object,geometry,std::move(created));
        constructed=true;
    }
    void teardown(){
        if(!allocated||released)return;
        if(counted){--*services.liveParticleCount;counted=false;}
        if(point){if(point->registration.position)services.physics->remove(point->registration);
            // ParticleD1 removes direct component (one release), then releases
            // its original factory reference. No PointResponse is constructed.
            demand(point->references==2,"Particle PointPhysics component/reference ownership changed");point->references-=2;point.reset();}
        object.updateFlags(0,0x29838);services.common.identities->unregisterObject(identity);
        if(bound){services.common.world->unbindAfterObjectDeletion(object);bound=false;}
        object.geometry=nullptr;geometry.reset();released=true;
    }
};
ObjectParticleOwner140::ObjectParticleOwner140(std::shared_ptr<const ObjectTemplateDeclaration>d,ObjectParticleServices140 s)
    :impl_(std::make_unique<Impl>(std::move(d),std::move(s))){
    const auto& v=impl_->services;demand(v.common.identities&&v.common.world&&v.common.traversal&&v.common.destruction&&v.random&&v.physics&&v.liveParticleCount&&v.rendererFrame&&v.pointFramesBeforeSleep&&v.findGeometry&&v.createGeometry,
        "Particle requires actual shared world, RNG, physics, renderer-frame and geometry owners");
}
ObjectParticleOwner140::~ObjectParticleOwner140(){if(impl_->allocated&&!impl_->released){try{impl_->teardown();}catch(...){std::terminate();}}}
void ObjectParticleOwner140::construct(){impl_->construct();}
void ObjectParticleOwner140::initialize(){object().initFromTemplate();}
void ObjectParticleOwner140::destroy(){originalDestroyRootComposite136(object(),*impl_->services.common.destruction);}
void ObjectParticleOwner140::immediateDestroy(){object().updateFlags(0,0x29c39);impl_->teardown();}
ObjectNode& ObjectParticleOwner140::object()const{demand(impl_->constructed&&!impl_->released,"Particle is not live");return impl_->object;}
ObjectNode* ObjectParticleOwner140::allocatedObject()const{return impl_->allocated?&impl_->object:nullptr;}
PointPhysicsConstruction140* ObjectParticleOwner140::physics()const{return impl_->point.get();}
const ObjectIdentityEntry* ObjectParticleOwner140::identity()const{return impl_->allocated?&impl_->identity:nullptr;}
std::array<float,4> ObjectParticleOwner140::sampledProperties()const{return impl_->samples;}
uint32_t ObjectParticleOwner140::birthRendererFrame()const{return impl_->born;}
bool ObjectParticleOwner140::released()const{return impl_->released;}
ObjectPrecacheInstance136 ObjectParticleOwner140::precacheInstance(){return {&object(),[this]{initialize();},[this]{destroy();},[this]{return impl_->definition->templateClass;},{}};}
}

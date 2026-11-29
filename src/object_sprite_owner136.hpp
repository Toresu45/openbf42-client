// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_precache136.hpp"
#include "object_identity_registry.hpp"
#include "object_world_registry.hpp"
#include "collision_geometry.hpp"
#include "geometry_bounds.hpp"

namespace bf {
// The real empty ParticleSystem construction branch used by SpriteParticleNew
// precache. Rendering/emission and populated-particle updates are separate.
struct ParticleSystemConstruction136 {
    std::shared_ptr<const ObjectTemplateDeclaration> definition;
    GeometryBinding geometry;
    GeometryBounds bounds;
    simd::float4x4 transform=matrix_identity_float4x4;
    uint32_t references=1;
    size_t particleCount=0;
    bool projectedLightmap=false,released=false;
    float radius=0;
};
class ParticleSystemRegistry136 {
    std::vector<std::unique_ptr<ParticleSystemConstruction136>> storage_;
    std::vector<ParticleSystemConstruction136*> systems_,projected_;
    using Definition=std::shared_ptr<const ObjectTemplateDeclaration>;
    std::map<Definition,std::vector<ParticleSystemConstruction136*>,std::owner_less<Definition>> instances_;
public:
    using Build=std::function<bool(const ObjectTemplateDeclaration&)>;
    ParticleSystemConstruction136* create(Definition,const Build&);
    void addRef(ParticleSystemConstruction136&);
    void release(ParticleSystemConstruction136&);
    const std::vector<ParticleSystemConstruction136*>& systems()const{return systems_;}
    const std::vector<ParticleSystemConstruction136*>& projected()const{return projected_;}
    const std::vector<ParticleSystemConstruction136*>& instances(const Definition&)const;
    // Storage destruction is native shutdown cleanup, not an implementation of
    // original ParticleSystemTemplate::clear/template destruction ordering.
};
struct ObjectSpriteServices136 {
    ObjectIdentityRegistry* identities=nullptr;
    ObjectWorldRegistry* world=nullptr;
    ObjectDestroyQueue136* destruction=nullptr;
    ParticleSystemRegistry136* particles=nullptr;
    ParticleSystemRegistry136::Build buildGeometry;
};
class ObjectSpriteOwner136 {
    struct Impl;std::unique_ptr<Impl> impl_;
public:
    ObjectSpriteOwner136(std::shared_ptr<const ObjectTemplateDeclaration>,ObjectSpriteServices136);
    ~ObjectSpriteOwner136();
    ObjectSpriteOwner136(const ObjectSpriteOwner136&)=delete;
    ObjectSpriteOwner136& operator=(const ObjectSpriteOwner136&)=delete;
    void construct();
    void initialize();
    void removeParticleSystem();
    void destroy();
    void immediateDestroy();
    // Recovered empty-system branch of handleUpdate. A populated system must
    // use its actual emission/update owner; this method rejects that branch.
    void updateEmptySystem();
    ObjectNode& object()const;
    ObjectNode* allocatedObject()const;
    const ObjectIdentityEntry* identity()const;
    ParticleSystemConstruction136* particleSystem()const;
    bool removalRequested()const;
    bool released()const;
    ObjectPrecacheInstance136 precacheInstance();
};
}

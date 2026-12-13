// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network_content_runtime132.hpp"
#include "network_geometry_resources133.hpp"
#include "object_simple_owner136.hpp"
#include "object_sprite_owner136.hpp"
#include "object_particle_owner140.hpp"
#include "skeletal_animation.hpp"
#include <unordered_map>
namespace bf::net {
struct NetworkContentObjectServices136 {
    ObjectSimpleServices136 common;
    ParticleSystemRegistry136* particles=nullptr;
    ParticleRandom* random=nullptr;
    ObjectPhysicsRegistry140* physics=nullptr;
    uint32_t* liveMeshParticleCount=nullptr;
    std::function<uint32_t()> rendererFrame;
    std::function<uint8_t()> pointFramesBeforeSleep;
    uint32_t* bundleVariantOrdinal=nullptr;
    std::function<std::pair<float,simd::float3>(float,float)> kitDropTerrain;
    float simulationFps=30;
};
// Owns concrete objects reached by the original template precache virtuals.
// It uses the caller's persistent managers and resource caches; it neither
// enumerates arbitrary geometry nor constructs a second isolated game world.
class NetworkContentObjectResources136 {
    NetworkContentRuntime132& runtime_;
    NetworkTextureLoading& textures_;
    NetworkGeometryResources133& geometry_;
    NetworkContentObjectServices136 services_;
    std::vector<std::unique_ptr<ObjectSimpleOwner136>> simple_;
    std::unordered_map<ObjectNode*,ObjectSimpleOwner136*> simpleByNode_;
    uint64_t geometryRevision_=0;
    std::vector<std::unique_ptr<ObjectSpriteOwner136>> sprites_;
    std::vector<std::unique_ptr<ObjectParticleOwner140>> meshParticles_;
    std::unique_ptr<ObjectTemplatePrecache136> precache_;
    std::shared_ptr<const ObjectTemplateDeclaration> failedConstruction_;
    size_t constructionDepth_=0;
    struct FlareGeometry {
        // Projected position is zero at creation. The Mac update virtual returns immediately.
        std::vector<simd::float3> vertices;
        std::shared_ptr<const Bytes> shader;
    };
    std::map<ObjectNode*,FlareGeometry> flareGeometry_;
    std::shared_ptr<const Bytes> flareShader_;
    void constructFlare(ObjectNode&,const ObjectTemplateDeclaration&);
    std::map<std::string,BoneAnimation> animationClips_;
    ObjectNode* setupAreaObject_=nullptr;
public:
    ObjectNode* setupAreaObject()const{return setupAreaObject_;}
    ObjectSimpleOwner136* simpleOwner(ObjectNode&)const;
    size_t flareVertexCount(ObjectNode& object)const;
    uint64_t geometryRevision()const{return geometryRevision_;}
    void geometryBecameReachable(){++geometryRevision_;}
    NetworkContentObjectResources136(NetworkContentRuntime132&,NetworkTextureLoading&,
        NetworkGeometryResources133&,NetworkContentObjectServices136);
    ~NetworkContentObjectResources136();
    ObjectPrecacheInstance136 create(std::shared_ptr<const ObjectTemplateDeclaration>);
    // Wire this into the SAME shared destroy queue's concrete dispatch. False
    // means this owner does not own the supplied object, not successful delete.
    bool immediateDestroy(ObjectNode&);
    void destroyAll();
    void discardReleasedOwners();
    ObjectResponseRegistration* response(ObjectNode&)const;
    bool phase(NetworkJoinLoadPhase);
    const ObjectTemplatePrecache136* precache()const{return precache_.get();}
    void precacheTemplate(std::shared_ptr<const ObjectTemplateDeclaration> definition){
        demand(bool(precache_),"Level object precache requires prior template precache");
        precache_->precacheTemplate(std::move(definition));
    }
    std::shared_ptr<const ObjectTemplateDeclaration> failedConstruction()const{return failedConstruction_;}
    size_t createdSimpleObjects()const{return simple_.size();}
    size_t createdSpriteObjects()const{return sprites_.size();}
    size_t createdMeshParticles()const{return meshParticles_.size();}
};
}

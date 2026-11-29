// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_simple_owner136.hpp"
#include "object_particle_template140.hpp"
#include "object_physics_owner140.hpp"
#include <list>
namespace bf {
struct ObjectParticleServices140 {
    ObjectSimpleServices136 common;
    ParticleRandom* random=nullptr;
    ObjectPhysicsRegistry140* physics=nullptr;
    uint32_t* liveParticleCount=nullptr;
    std::function<uint32_t()> rendererFrame;
    std::function<uint8_t()> pointFramesBeforeSleep;
    std::function<std::shared_ptr<const SceneryGeometryTemplate>(const std::string&)> findGeometry;
    std::function<std::shared_ptr<StandardMeshInstance>(std::shared_ptr<const SceneryGeometryTemplate>)> createGeometry;
};
// Actual Particle constructor, base initialization and deferred destruction.
// No populated effect simulation, renderer draw or independent physics loop.
class ObjectParticleOwner140 {
    struct Impl;std::unique_ptr<Impl> impl_;
public:
    ObjectParticleOwner140(std::shared_ptr<const ObjectTemplateDeclaration>,ObjectParticleServices140);
    ~ObjectParticleOwner140();
    void construct();void initialize();void destroy();void immediateDestroy();
    ObjectNode& object()const;ObjectNode* allocatedObject()const;
    PointPhysicsConstruction140* physics()const;
    const ObjectIdentityEntry* identity()const;
    std::array<float,4> sampledProperties()const;
    uint32_t birthRendererFrame()const;
    bool released()const;
    ObjectPrecacheInstance136 precacheInstance();
};
}

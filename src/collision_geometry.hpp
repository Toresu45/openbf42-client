// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <memory>
#include "object_graph.hpp"
#include "geometry_bounds.hpp"
namespace bf {
constexpr uint32_t lodObjectTemplateClass=0x94a7;
constexpr uint32_t distanceLodSelectorClass=0x94a9;
constexpr uint32_t compareLodSelectorClass=0x94ab;
constexpr uint32_t distanceCompareLodSelectorClass=0x94b1;
constexpr uint32_t distanceCompare2LodSelectorClass=0x94b2;
constexpr uint32_t playerControlTemplateClass=0xc4c2;
uint32_t originalLodSelectorClass(const std::string& canonicalType);

// ICollisionMesh and IVectorCollider are distinct interfaces. Operations stay
// live because multiple response caches may share a geometry template's LOD.
struct CollisionVertexInterface {
    std::function<uint32_t()> lodCount,vertexCount;
    std::function<void(uint32_t)> setLod;
    std::function<const std::vector<CollisionVertex>*()> selectedVertices={};
};
struct CollisionFaceInterface {
    std::function<std::optional<CollisionMeshHit>(const simd::float4x4&,
        simd::float3,simd::float3,uint32_t)> query;
};
struct SkeletalPose;
struct GeometryBinding {
    CollisionVertexInterface* vertices=nullptr;
    CollisionFaceInterface* faces=nullptr;
    // Direct IGeometry::getRadius and IScaleable query/getScale boundaries.
    // Radius is geometry instance state, NOT inferred from collision vertices.
    std::function<float()> radius={};
    std::function<std::optional<simd::float3>()> queryScale={};
    // IGeometry+24, used by the original loaded-object updateComponents pass.
    std::function<void(const simd::float4x4&)> setTransformation={};
    std::function<GeometryBounds()> localBounds={}; // IGeometry::getBoundingBox +0x1c.
    std::function<void(const std::shared_ptr<const SkeletalPose>&)> setSkeleton={};
    std::function<void(simd::float3)> setScale={};
    // Selected TreeMesh and SimpleGeom expose separate native color interfaces.
    std::function<simd::float3()> getObjectColor={};
    std::function<void(simd::float3)> setObjectColor={};
};
// A component-map entry may expose ICollisionMesh without exposing IGeometry.
// It is consulted only when the object's direct geometry pointer is absent.
struct GeometryComponentBinding {
    CollisionVertexInterface* vertices=nullptr;
    GeometryBinding* geometry=nullptr;
};
struct ObjectLod {
    std::vector<ObjectNode*> children; // Original LodObject's array, NOT sibling traversal.
    uint32_t selectorClass=0;
    // Static geometry can establish this for every authored detail level.
    bool childrenHaveNoLodObjects=false;
    // Normal distance/renderer-dependent selection is still an explicit input.
    // Forced-highest selection bypasses it and takes array entry zero.
    std::function<uint32_t(const ObjectNode&)> relativeLevel;
    bool useDestroyedLod=false;
    float comparisonValue=0; // Per CompareSelector or DistCompareSelector instance (+0x2c), independent of DistCompareSelector2.
    ObjectNode* child(const ObjectNode&,const CollisionTraversalContext&) const;
};
// Starts at owner's child. Child subtrees precede siblings. A PlayerControl
// template terminates that recursive branch, including its remaining siblings.
ObjectLod* findCollisionLod(ObjectNode* owner,const CollisionTraversalContext&);
// world::getGeometry (0x1bc1fc), used by ObjectManager line queries. Unlike
// ResponsePhysics this neither consults registered components nor sets a
// collision LOD. A direct geometry lacking IVectorCollider does not fall back.
GeometryBinding* objectQueryGeometry(ObjectNode&,CollisionTraversalContext&);

// Normal/StaticResponse getVertexCollision/getFaceCollision and dirty method.
// Caller owns object/interface lifetimes and invokes markDirty at established
// invalidation events. Construction, component registration and those events
// are not inferred by this resolver. PointResponse is excluded.
struct CollisionGeometryCache {
    ObjectNode* owner=nullptr;
    bool vertexDirty=true,faceDirty=true;
    CollisionVertexInterface* vertices=nullptr;
    CollisionFaceInterface* faces=nullptr;
    CollisionVertexInterface* getVertices(uint32_t request,CollisionTraversalContext&);
    CollisionFaceInterface* getFaces(uint32_t request,CollisionTraversalContext&);
    void markDirty(){vertexDirty=faceDirty=true;}
    CollisionEligibilityCalls eligibilityCalls(CollisionTraversalContext&);
};

// Binds the existing recovered StandardMesh/TreeMesh query and shared collision
// selection to native interfaces. Data/selection must outlive this binding.
// Tree queries require an explicitly established cached tree world matrix.
struct MeshCollisionBinding {
    enum class Kind {Standard,Tree};
    MeshCollisionBinding(const std::vector<CollisionMeshData>&,uint32_t& sharedSelection,Kind=Kind::Standard);
    MeshCollisionBinding(const MeshCollisionBinding&)=delete;
    MeshCollisionBinding& operator=(const MeshCollisionBinding&)=delete;
    CollisionVertexInterface vertices;
    CollisionFaceInterface faces;
    GeometryBinding geometry;
    std::optional<simd::float3> standardScale;
    std::optional<simd::float4x4> treeWorld;
};
}

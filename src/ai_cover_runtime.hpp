// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_template_registry.hpp"
#include "ai_cover_polygon.hpp"
#include "collision_geometry.hpp"
#include "portal_mesh.hpp"
#include "vfs.hpp"
namespace bf {
class ArmorState;
// Actual IGeometry virtual getters. Missing callback is unresolved, whereas
// standardMeshFile returning null is an established absent template/interface.
// The string is GeometryTemplate.file, not a guessed renderer mesh filename.
struct AiGeometryOperations {
    std::function<GeometryBounds()> localBounds;
    std::function<std::optional<std::string>()> standardMeshFile;
};
class AiGeometryBindings {
    std::map<const GeometryBinding*,AiGeometryOperations> bindings_;
public:
    void bind(const GeometryBinding&,AiGeometryOperations);
    void unbind(const GeometryBinding&);
    const AiGeometryOperations& operations(const GeometryBinding&) const;
};
// BFEnvironment::getFirstGeometry: direct geometry first, then depth-first
// selected children; geometry beats the PlayerControl subtree exclusion.
// Uses original highest-LOD clear-to-false semantics and raw sibling order.
GeometryBinding* originalAiFirstGeometry(ObjectNode&,CollisionTraversalContext&);
struct AiCoverPortal {
    simd::float3 center{},normal{};
    float extentR=0,extentL=0;
};
std::vector<AiCoverPortal> originalAiCoverPortalData(const PortalMeshData&);
struct AiCoverPlane {std::array<simd::float3,3> vertices;};
// Raw little-endian ushort count followed by three float3s per PFPlane.
// No guessed triangle normals or mesh conversion; original ignores trailing bytes.
std::vector<AiCoverPlane> readAiCoverPlanes(const Bytes&);
std::string originalAiCoverPlanePath(const std::string& authoredGeometryFile);
struct AiCoverServices {
    const AiGeometryBindings* geometry=nullptr;
    const PortalMeshBindings* portals=nullptr;
    CollisionTraversalContext* traversal=nullptr;
    Vfs* assets=nullptr;
    // Original IObject component CID_Armor query. Required only for sentinel -1;
    // an established absent Armor returns null, not a substitute health value.
    std::function<const ArmorState*(ObjectNode&)> armor;
};
// One owner per actual Cover plugin declaration, shared across instances.
// Original state is cached at the FIRST object's init; object movement and later
// instances do not rebuild it. Declaration retirement is always checked.
class AiCoverTemplateState {
    friend class AiCoverObject;
    std::shared_ptr<const AiTemplatePlugin> declaration_;
    bool initialized_=false;
    std::optional<std::array<simd::float2,4>> polygon_;
    float height_=0;
    std::vector<AiCoverPortal> portals_;
    std::vector<AiCoverPlane> planes_;
    void validate()const;
    void initialize(ObjectNode&,const AiCoverServices&);
public:
    explicit AiCoverTemplateState(std::shared_ptr<const AiTemplatePlugin>);
    bool initialized()const{return initialized_;}
    float coverValue()const;
    float transparency()const;
    float height()const{return height_;}
    const std::array<simd::float2,4>& boundingPolygon()const;
    const std::vector<AiCoverPlane>& pathfindingPlanes()const{return planes_;}
    const AiCoverPortal& portal(uint32_t)const;
    size_t cachedPortalCount()const{return portals_.size();}
};
// Actual AIObjectCover object/getter portion. Caller owns native object/AI
// identity/lifetime and shared services; this does not invent Information or
// register a scenery AI object merely because it has a rendering mesh.
class AiCoverObject {
    ObjectNode* object_;
    std::shared_ptr<AiCoverTemplateState> shared_;
    AiCoverServices services_;
    const PortalMeshData* portalMesh()const;
public:
    AiCoverObject(ObjectNode&,std::shared_ptr<AiCoverTemplateState>,AiCoverServices);
    ObjectNode& owner()const{return *object_;}
    void initialize();
    const AiCoverTemplateState& shared()const{return *shared_;}
    uint32_t portalCount()const;
    uint32_t portalVertexCount(uint32_t)const;
    simd::float3 portalVertex(uint32_t,uint32_t)const;
    simd::float3 portalCenter(uint32_t)const;
    simd::float3 portalNormal(uint32_t)const;
    float portalXZExtentR(uint32_t)const;
    float portalXZExtentL(uint32_t)const;
};
}

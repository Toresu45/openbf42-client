// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_grid.hpp"
#include "collision_geometry.hpp"
#include "scene.hpp"
namespace bf {
struct SoldierKitGeometryCatalog;
constexpr uint32_t kitTemplateClass=0x9496;
struct SoldierKitWorldGeometry {
    std::string mesh,source;
    V3 scale={1,1,1};
    Mesh geometry;
    bool collisionPhysics=false;
    std::shared_ptr<const SoldierKitGeometryCatalog> declarations;
    // Bounded authored geometry projection; original CON execution is separate.
    static std::shared_ptr<const SoldierKitWorldGeometry> load(Vfs&,const std::string& source,
        const std::map<std::string,std::string>& properties,
        std::shared_ptr<const SoldierKitGeometryCatalog> declarations={});
};
struct KitDropSurface {
    simd::float3 point={0,0,0},normal={0,1,0};
    ObjectNode* object=nullptr;
};
struct KitDropQueries {
    // Original Terrain::getHeightAndNormal(x,z), followed by ObjectManager's
    // downward root-only line query. The object query rejects PCO interfaces.
    std::function<std::pair<float,simd::float3>(float,float)> terrain;
    std::function<std::optional<KitDropSurface>(simd::float3,simd::float3)> objects;
};
// BFSoldier::dropKit0xdcad8..dcd38. This does not enable/reparent/register a Kit;
// those operations must use its persistent original object/inventory identity.
simd::float4x4 originalKitDropPlacement(const simd::float4x4&,const KitDropQueries&);
// Input is the original Quad-then-Bin sorted segment result. No descendant
// expansion occurs for ObjectDropKitPredicator's root flag. PCO is an interface
// query supplied by the object runtime, not a template-name/class heuristic.
std::optional<KitDropSurface> originalKitDropObjectIntersection(
    simd::float3 start,simd::float3 delta,const GridSegmentResults&,
    CollisionTraversalContext&,const std::function<bool(ObjectNode&)>& isPlayerControlObject);
// The same root-only segment traversal accepts other object predicates.
std::optional<KitDropSurface> originalRootObjectIntersection(
    simd::float3 start,simd::float3 delta,const GridSegmentResults&,CollisionTraversalContext&,
    const std::function<bool(ObjectNode&)>& accept);
// Original ObjectManager sphere query with flag0x400, including its separate
// child expansion, followed by findKitObject's strict nearest-origin test.
// Culler bounds/predicate semantics decide range; do not add a center-distance
// <=radius test or reorder ties. Caller supplies the actual shared world grids.
ObjectNode* originalFindKitObject(simd::float3,const BinSphereNode*,QuadSphereGrid&,
    CollisionTraversalContext&,float radius=1.100000023841858f);
// BFPlayer +0x94 uses a double containing float(WorldTime). It is player state,
// not soldier-life state; preserve it on respawn.
struct SoldierKitPickupClock {
    double lastPickup=-99999; // BFPlayer constructor0x54757c, double0x7e6dd0.
    bool ready(double worldTime) const;
    void pickedUp(double worldTime);
};
}

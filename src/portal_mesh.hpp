// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "portal_manager.hpp"
#include "collision_mesh.hpp"
#include "object_grid.hpp"
namespace bf {
struct PortalMeshData {
    uint32_t version=0;
    bool rebuilt=false;
    std::vector<std::vector<simd::float3>> portals;
    CollisionMeshData bsp; // Shared serialized Bsp, with portal-local indices resolved.
};
// Reads the original portal section after all StandardMesh render/shadow LODs.
// Nullopt is an authored absent portal section, never an unsupported-format miss.
// Version1..3 uses the original ordered fan/repeated split-plane rebuild.
std::optional<PortalMeshData> readStandardMeshPortals(const Bytes&);
void rebuildPortalMeshBsp(PortalMeshData&);
std::optional<PortalIntersection> queryPortalMesh(const PortalMeshData&,const simd::float4x4& objectWorld,
    simd::float3 from,simd::float3 to,bool forward);
// Concrete ObjectManager+0x44 portal predicate + real geometry admission.
std::vector<ObjectNode*> queryPortalSectorGrid(PortalManager&,const BinSphereNode*,QuadSphereGrid&,
    simd::float3 from,simd::float3 direction,GridSegmentSortState&,CollisionTraversalContext&);
// Real geometry-interface bindings, independent of render visibility. Highest
// LOD selection follows original getPortalMesh, including its reset-to-false
// global forced-LOD state. Caller owns actual object/grid construction.
class PortalMeshBindings {
    std::map<ObjectNode*,std::function<const PortalMeshData*()>> meshes;
public:
    void bind(ObjectNode&,std::shared_ptr<const PortalMeshData>);
    void bindLookup(ObjectNode&,std::function<const PortalMeshData*()>);
    void unbind(ObjectNode&);
    const PortalMeshData* resolve(ObjectNode&,CollisionTraversalContext&)const;
    bool initializeSector(PortalManager&,ObjectNode&,bool originalGameModeGate,CollisionTraversalContext&)const;
    PortalGeometryServices services(PortalManager&,std::function<const BinSphereNode*()> binary,
        QuadSphereGrid&,GridSegmentSortState&,CollisionTraversalContext&)const;
};
}

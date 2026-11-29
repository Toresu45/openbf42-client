// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "collision_geometry.hpp"
#include "object_grid.hpp"
#include "terrain.hpp"
#include <map>
namespace bf {
// Tokens denote actual IAIObject identity, not IObject/root identity. Their
// lifetime and primary/secondary relationships belong to the AI runtime.
using AiSightIdentity=const void*;
struct AiSightMetadata {
    // nullopt: unresolved association (rejected); engaged nullptr: established
    // absence of IObject+0x58; otherwise the exact actual AI-object token.
    std::function<std::optional<AiSightIdentity>(ObjectNode&)> objectAi;
    // Called lazily, in exclusion-vector order, only by the coarse predicate.
    std::function<AiSightIdentity(AiSightIdentity)> primary;
    // nullopt means the Cover plugin is established absent, NOT unresolved.
    // An unresolved template/plugin binding must throw. This is slot0 Cover,
    // not Physical, mesh material transparency, or renderer alpha.
    std::function<std::optional<float>(AiSightIdentity)> coverTransparency;
};
struct AiSightMeshOperations {
    std::function<uint32_t()> currentLod;
    // ICollisionMesh::queryInterface(IVectorCollider), after LOD selection.
    std::function<CollisionFaceInterface*()> vectorCollider;
};
// Extra live interface operations needed by ObjectManager::raycast, without
// changing the separate ResponsePhysics collision-cache interface/semantics.
class AiSightCollisionBindings {
    std::map<const CollisionVertexInterface*,AiSightMeshOperations> bindings_;
public:
    void bind(CollisionVertexInterface&,AiSightMeshOperations);
    void bind(MeshCollisionBinding&,uint32_t& sharedSelection);
    void erase(CollisionVertexInterface& vertices){erase(&vertices);}
    void erase(const CollisionVertexInterface*); // release by key after generation removal
    const AiSightMeshOperations& operations(const CollisionVertexInterface&) const;
};
// The two actual ObjectManager cullers are passed explicitly in their original
// order: Quad (+0x10), then Bin (+8). There is no sort, merging of unrelated
// native grids, or fallback to a scan. An empty established grid is valid.
bool originalAiDetailedSightObjects(simd::float3 start,simd::float3 direction,
    const std::vector<AiSightIdentity>& exclusions,bool checkCover,
    QuadSphereGrid&,const BinSphereGrid&,CollisionTraversalContext&,
    const AiSightMetadata&,const AiSightCollisionBindings&);
bool originalAiCoarseSightObjects(simd::float3 start,simd::float3 direction,
    const std::vector<AiSightIdentity>& exclusions,bool checkCover,float scale,
    QuadSphereGrid&,const BinSphereGrid&,CollisionTraversalContext&,
    const AiSightMetadata&,const std::function<float()>& sharedUniform);

// BFEnvironment::collideLineWithWorld (0x671514): terrain first using the
// environment's identity matrix, then the appropriate ObjectManager branch.
// Native objects/cullers and their insertion order must already be established
// before live composition; this adapter does not invent missing world setup.
struct AiSightQueryWorld {
    const Terrain& terrain;
    QuadSphereGrid& quad;
    const BinSphereGrid& binary;
    CollisionTraversalContext& context;
    const AiSightCollisionBindings& collision;
    AiSightMetadata metadata;
    std::function<float()> sharedUniform;
    bool collideLine(simd::float3 start,simd::float3 end,
        const std::vector<AiSightIdentity>& exclusions,bool coarse,float scale,bool checkCover) const;
    // Adapter for the existing soldier-vision boundary. All three IObject→AI
    // associations remain explicit. Terrain obstruction short-circuits these
    // native lookups just as it short-circuits the object query itself.
    bool collideSoldierLine(simd::float3 start,simd::float3 end,
        const std::array<ObjectNode*,3>& exclusions,bool coarse,float scale,bool checkCover) const;
};
}

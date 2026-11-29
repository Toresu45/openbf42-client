// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "collision_geometry.hpp"
#include <map>
namespace bf {
template<class T>struct AiObjectSightArray {const T* data=nullptr;size_t size=0;};
struct AiObjectSightMeshOperations {
    std::function<uint32_t()> currentLod,faceCount;
    // Capture the actual interface array pointer at each getter. In the face
    // path the face pointer survives the following vertex-pointer getter.
    std::function<AiObjectSightArray<CollisionFace>()> faces;
    std::function<AiObjectSightArray<CollisionVertex>()> vertices;
};
class AiObjectSightSampleBindings {
    std::map<const CollisionVertexInterface*,AiObjectSightMeshOperations> bindings_;
public:
    void bind(CollisionVertexInterface&,AiObjectSightMeshOperations);
    // Actual original collision arrays and their shared selection, not render
    // triangles. Lifetimes must exceed all uses of the returned operations.
    void bind(MeshCollisionBinding&,const std::vector<CollisionMeshData>&,uint32_t& sharedSelection);
    void erase(CollisionVertexInterface& v){bindings_.erase(&v);}
    const AiObjectSightMeshOperations& operations(const CollisionVertexInterface&) const;
};
struct AiObjectSightSampleTarget {
    // These are AIObject virtual+10/+48/+1c, independent of Information/Unit.
    std::function<ObjectNode*()> object;
    std::function<float()> boundingRadius;
    std::function<const simd::float3&()> position;
};
struct AiObjectSightSamplePoint {simd::float3 local{},world{};};
// Environment scratch list: contents clear each sample; allocation capacity
// survives. Share one workspace at the established environment lifetime.
struct AiObjectSightSampleWorkspace {std::vector<ObjectNode*> candidates;};
// BFEnvironment::pickRandomSensePosition0x6724cc. Eye is deliberately unused
// in the original. Samples eligible root/descendant collision geometry and
// preserves LOD getter/selection/restoration order. No bone index is written.
// Caller supplies the genuine shared Rand provider; no private RNG is created.
void originalAiObjectSightSample(const AiObjectSightSampleTarget&,simd::float3 eye,
    CollisionTraversalContext&,const AiObjectSightSampleBindings&,AiObjectSightSampleWorkspace&,
    const std::function<float()>& sharedUniform,AiObjectSightSamplePoint&);
}

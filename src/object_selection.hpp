// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <simd/simd.h>
#include <cstdint>
#include <functional>
#include <optional>
namespace bf {
constexpr uint32_t collisionCandidateFlags=0x02000200;
bool acceptsCollisionCandidateFlags(uint32_t flags);
struct CollisionCandidateRequest {
    enum class Kind { Sphere,Segment } kind;
    simd::float3 origin,direction; // sphere center or segment start; direction for segment only
    float radius; // sphere only
    uint32_t requiredFlags=collisionCandidateFlags;
};
// getCollisionObjects AFTER root resolution. No root node means no query.
// Sphere enumeration is in object_grid.hpp; candidate reuse is in
// object_schedule.hpp. Segment enumeration is also in object_grid.hpp.
std::optional<CollisionCandidateRequest> collisionCandidateRequest(simd::float3 position,
    float objectRadius,std::optional<simd::float3> rootVelocity,float dt,bool pointResponse);

struct CollisionRootState {
    uintptr_t identity=0;
    float radius=0;
    bool soldier=false,hasNode=false,mobile=false,sleeping=false;
    simd::float3 velocity={0,0,0};
};
struct CollisionObjectState {
    uintptr_t identity=0;
    CollisionRootState root;
    simd::float3 position={0,0,0}; // absolute matrix translation
    float radius=0;
    uint32_t flags=0,groups=0,checkedStamp=0;
    bool staticResponse=false;
};
enum class PairSide { Source,Target };
struct ObjectPairCalls {
    // Selection for BOTH objects precedes either count read. A nonempty callable
    // is a resolved ICollisionMesh, whose count may depend on shared LOD state.
    std::function<std::function<uint32_t()>(PairSide,uint8_t)> selectVertices;
    std::function<void(PairSide,float dt,float fraction)> check;
};
// One candidate, normal (non-PointResponse) manager branch, both responses and
// roots already resolved. The caller owns candidate/linked-list order and stamp
// lifecycle. Callbacks retain live geometry and contact state. Returns checks run.
unsigned dispatchObjectPair(const CollisionObjectState& source,const CollisionObjectState& target,
    float dt,uint32_t currentStamp,const ObjectPairCalls&);
// PointResponse branch, 0x3f3f8..0x3f628: caller walks the sorted root
// candidates and each response-linked object in original order. There are no
// sleeping, radius, checked-stamp, static/mobile or target-root equality gates.
// Source is a root projectile; target.root is already resolved.
bool acceptsPointObjectPair(const CollisionObjectState& source,const CollisionObjectState& target);
}

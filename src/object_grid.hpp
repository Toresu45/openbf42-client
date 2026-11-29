// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_graph.hpp"
#include "object_selection.hpp"
#include <memory>
#include <array>
#include <vector>
namespace bf {
// The caller owns both objects for the lifetime of their grid entries. Radius
// is a live virtual read, not a mesh-derived estimate or insertion snapshot.
struct GridObject {
    ObjectNode* owner=nullptr;
    std::function<float()> radius;
};
using GridResults=std::vector<GridObject*>;
using GridPredicate=std::function<bool(GridObject&)>;
using GridFrustumPlanes=std::array<simd::float4,6>;
// The original predicate-bearing frustum branch emits two queues. Quad uses
// planes of the original flattened camera frustum; Bin uses the full frustum.
// Neither queue is cleared here. These are not renderer-visible-bit queries.
struct GridQuadFrustum {GridFrustumPlanes planes{};float cameraY=0;};
bool originalGridFrustumContainsSphere(const GridFrustumPlanes&,simd::float3,float);
// Retail stores a culler-specific projection key, NOT contact distance. Quad
// uses a unit direction; Bin deliberately uses the unnormalised direction.
struct GridSegmentResult {float distance;GridObject* object;};
using GridSegmentResults=std::vector<GridSegmentResult>;
struct GridSegmentSortState {int32_t shuffle=-4;};
// Shared ObjectManager sort state survives queries. Sort BEFORE flags/geometry
// filtering; equal keys retain the retail selection/partition permutation.
void sortGridSegmentResults(GridSegmentResults&,GridSegmentSortState&);

// BinTreeCuller sphere queries use STORED bounds and child 0 before child 1.
// Explicit fixtures can supply topology; runtime construction uses BinSphereGrid.
struct BinSphereNode {
    simd::float3 center={0,0,0};
    float radius=0;
    GridObject* object=nullptr;
    const BinSphereNode* children[2]={nullptr,nullptr};
};
void queryBinSphere(const BinSphereNode*,simd::float3,float,GridResults&,const GridPredicate& = {});
void queryBinSegment(const BinSphereNode*,simd::float3 start,simd::float3 direction,GridSegmentResults&);
void queryBinFrustum(const BinSphereNode*,const GridFrustumPlanes&,
    GridResults& fullyInside,GridResults& partial,const GridPredicate&);

// Recovered BinTreeCuller lifecycle and optimizer. Supplied bounds are stored
// exactly; create/update never read GridObject's live pose or radius callback.
// Handles survive update/optimize. Query callbacks must not mutate the grid.
class BinSphereGrid {
public:
    struct Entry;
    using Handle=Entry*;
    BinSphereGrid();
    ~BinSphereGrid();
    BinSphereGrid(const BinSphereGrid&)=delete;
    BinSphereGrid& operator=(const BinSphereGrid&)=delete;
    Handle create(GridObject&,simd::float3,float);
    void destroy(Handle);
    Handle update(Handle,simd::float3,float);
    void optimize();
    void clear();
    const BinSphereNode* root() const;
    size_t nodeCount() const;
    // Retail byte +0xa34 starts false. Its external writer is not recovered.
    // True suppresses create/destroy/update, but not clear or optimize.
    bool mutationsDisabled=false;
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

// Recovered QuadTreeCuller sphere subset, including membership and update
// lifecycle, segment queries and the predicate-bearing frustum branch. The manager drain
// subset is in object_schedule.hpp. Queries/callbacks are synchronous and non-reentrant;
// callbacks may update object poses/radii but must not mutate this grid.
enum class VerticalSegmentCells {StartFootprint,All};
class QuadSphereGrid {
public:
    struct Entry;
    using Handle=Entry*;
    struct UpdateResult {
        Handle handle;
        bool unchanged; // Retail -1 sentinel; caller retains the previous handle.
    };
    // initQuadTree ignores its first scalar argument. The two used arguments
    // are supplied explicitly here; root radius = extent + 2, center Y = 0.
    QuadSphereGrid(simd::float3 center,float minimumRadius,float extent);
    ~QuadSphereGrid();
    QuadSphereGrid(const QuadSphereGrid&)=delete;
    QuadSphereGrid& operator=(const QuadSphereGrid&)=delete;
    Handle create(GridObject&,simd::float3 position,float radius);
    void destroy(Handle);
    UpdateResult update(Handle,simd::float3 newPosition,float radius);
    // query increments the uint32 stamp and APPENDS, without clearing results.
    // clearQuery advances the stamp only. appendQuery shares the current stamp,
    // including objects previously rejected by predicate or exact distance.
    void query(simd::float3,float,GridResults&,const GridPredicate& = {});
    void clearQuery();
    void appendQuery(simd::float3,float,GridResults&,const GridPredicate& = {});
    // Both append without filtering or sorting. querySegment advances the stamp
    // only after the original minimum-length gate. appendSegment shares it.
    void querySegment(simd::float3 start,simd::float3 direction,GridSegmentResults&,VerticalSegmentCells=VerticalSegmentCells::StartFootprint);
    void appendSegment(simd::float3 start,simd::float3 direction,GridSegmentResults&);
    // Advances the same stamp before traversal; duplicates rejected by the
    // predicate are still stamped. Full-cell descendants skip plane tests.
    void queryFrustum(const GridQuadFrustum&,GridResults& fullyInside,
        GridResults& partial,const GridPredicate&);
    size_t membershipCount(Handle) const;
    uint32_t totalMemberships() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

// ObjectManager sphere lookup for ObjectFlagPredicator(0x400), including the
// separate child expansion. Used by Kit pickup and BFfindEntryPoint.
std::vector<ObjectNode*> originalFlag400SphereObjects(simd::float3 position,float radius,
    const BinSphereNode*,QuadSphereGrid&,CollisionTraversalContext&);
// ObjectManager sphere branch for a predicate requiring root objects. It clears
// output, queries BinTree then QuadTree, and performs no extra sorting/dedup.
// No descendant expansion, PointResponse segment query or candidate cache.
void queryCollisionSphereGrid(const BinSphereNode*,QuadSphereGrid&,
    const CollisionCandidateRequest&,GridResults&);
// ObjectManager segment branch used by PointResponse (rayHitOnly=false).
// Quad first, then Bin, one sort, then flags and required getGeometry callback.
// The callback must perform the original live geometry lookup, not substitute
// a collision-shape cache or a flags predicate. No descendant expansion.
void queryCollisionSegmentGrid(const BinSphereNode*,QuadSphereGrid&,
    const CollisionCandidateRequest&,GridResults&,GridSegmentSortState&,const GridPredicate& hasGeometry);
}

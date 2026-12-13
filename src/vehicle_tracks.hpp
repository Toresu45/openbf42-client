// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_model.hpp"
#include <functional>
namespace bf {
// The recovered AnimatedBundle track subset: root bones with translation-only
// poses, driven by direct child suspension translations. This does not claim
// support for the separate soldier/state-machine/IK animation path.
void advanceAnimatedTextureOffset(V2& offset,V2 speed,float differentialRpm,float gearRatio);
struct TrackBone {std::string name;V3 translation={0,0,0};};
struct TrackInfluence {uint16_t bone=0;float weight=1;V3 local={0,0,0};};
struct TrackSkinVertex {V3 position={0,0,0};std::vector<TrackInfluence> influences;};
struct TrackSkin {
    std::vector<TrackSkinVertex> vertices;
    std::vector<std::string> boneNames;
};
std::vector<TrackBone> decodeTrackSkeleton(const Bytes&);
TrackSkin decodeTrackSkin(const Bytes&);
// Matches standard-mesh vertices to skin vertices using the original 4096
// buckets, same/previous/next bucket order, and strict squared-distance gate.
std::vector<std::vector<int>> matchTrackSkin(const Mesh&,const TrackSkin&);
class VehicleTrackMesh {
public:
    size_t node=0;
    Mesh mesh; // Per-instance rendering copy; shared collision geometry is untouched.
    V2 textureOffset={0,0};
    size_t matchedVertices=0,unmatchedVertices=0;
    uint64_t visualUpdates=0;
    VehicleTrackMesh(Vfs&,const VehicleModel&,size_t,const Mesh&);
    // Once per visual update, after suspension has produced child local poses.
    // differentialRpm and ratio are outputs of the parent PhysicsEngine; the
    // original call intentionally does not scale UV motion by dt or wrap it.
    void update(const VehicleModel&,float differentialRpm=0,float ratio=0);
    using LocalTransform=std::function<M4(size_t)>;
    void update(const LocalTransform&,float differentialRpm=0,float ratio=0);
    // Pose-only refresh (e.g. a snapshot) must not advance texture phase.
    void updatePose(const VehicleModel&);
    void updatePose(const LocalTransform&);
    const std::vector<size_t>& boneNodes() const{return children;}
private:
    TrackSkin skin;
    std::vector<TrackBone> bones;
    std::vector<size_t> children;
    std::vector<std::vector<int>> matches;
    std::vector<std::vector<V2>> baseUv;
    V2 textureSpeed={0,0};
};
}

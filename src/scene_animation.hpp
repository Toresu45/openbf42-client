// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_turret.hpp"
namespace bf {
// Normal-frequency scenery components. The Scene must outlive this object and
// its collision/render consumers; construct before those consumers so only
// moving descendants leave the immutable rendering batches.
class SceneAnimation {
    struct Rotation {size_t object;VehicleTurret state;};
    Scene& scene;
    std::vector<Rotation> rotations,initialRotations;
    struct Pose {M4 relative,world;};
    std::vector<Pose> initialObjectPoses;
    std::vector<M4> initialInstancePoses;
    std::vector<Collider> initialColliders;
    std::vector<size_t> movingObjects,movingInstances,movingColliders;
    std::vector<bool> changed;
public:
    explicit SceneAnimation(Scene&);
    void updateNormal(float seconds);
    // Native restartMap adapter: restore the initial authored scenery without
    // reparsing/replacing shared geometry. Call after disposing the old world.
    void reset();
    size_t componentCount() const{return rotations.size();}
    std::optional<V3> rotationAngles(uint64_t objectId) const;
    std::optional<float> rotationSoundModifier(uint64_t objectId) const;
    // Unsupported components remain explicit; their meshes are retained at
    // the authored pose. No name-specific animation or fallback speed.
    std::map<uint64_t,std::string> unsupported;
};
}

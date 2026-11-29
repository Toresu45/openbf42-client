// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "soldier_model.hpp"
namespace bf {
// Resolve the authored child class and animated geometry for a soldier part.
// Retains the parent's authored transform/visibility; never infers a model from
// the animation-state name or a vehicle/map identity.
SoldierVisualPart resolveSoldierChildVisual(Vfs&,SoldierVisualPart);
// AnimatedBundle::updateAnimations useSkeletonPartAsMain branch. The supplied
// name only enables this branch; retail uses local bones0 and1 after animation.
M4 animatedBundleBoneBasis();
M4 animatedBundleMainRoot(const M4& bone0,const M4& bone1);
void bindAnimatedBundleSoldierBones(SkeletalPose& child,const SkeletalPose& parent,size_t first,unsigned count);
class AnimatedBundleModel {
    Vfs* assets;
    SkeletalPose bindPose,pose;
    std::map<std::string,BoneAnimation> clips;
    const BoneAnimation& animation(const AnimationClip&);
public:
    SoldierVisualPart definition;
    SkinnedMesh geometry;
    AnimatedBundleModel(Vfs&,SoldierVisualPart);
    void reset();
    // AnimatedBundle::setGeometry replaces the mesh while retaining its
    // existing animation/skeleton instance (0xc536c).
    void replaceGeometry(const Mesh&,TrackSkin);
    // AnimatedBundle reset-state branch restores local matrices only; bound
    // absolute modifiers and disabled-subtree state survive.
    void restoreLocalBindPose();
    void setRelativeBoneTransform(size_t,const M4&);
    void setPostAbsoluteBoneTransform(size_t,const M4&);
    // BFSoldier count>0 binding: root receives the parent's absolute matrix;
    // subsequent bones receive parent locals and any existing modifiers.
    void bindSoldierBones(const SkeletalPose&,size_t first,unsigned count);
    // Animation clock is owned by AnimatedBundle's display update. This only
    // samples its current/previous state and builds local skinned geometry.
    void update(const AnimationInstance&);
    void update(const AnimationInstance*);
    const SkeletalPose& skeleton() const{return pose;}
};
}

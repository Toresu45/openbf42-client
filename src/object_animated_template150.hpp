// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_model.hpp"
namespace bf {
struct SkeletalPose;
struct ObjectAnimatedTemplate150 {
    std::string skeletonFile;
    std::string initialAnimation; // AnimatedBundleTemplate +0x1a0.
    bool useSkeletonPartAsMain=false;
    struct BoneBinding {int child,bone;};
    struct ChildBone { int child;int bone=-1;V3 offset;V3 originOffset={0,0,0}; };
    std::vector<ChildBone> childBones;
    V2 textureSpeed={0,0};
    std::vector<BoneBinding> bindings; // ChildToSkeleton declarations, in script order.
    std::shared_ptr<const SkeletalPose> skeleton;
    // Keep the authored order and child ordinals used by mounted-soldier IK.
    // The constructor only queries whether the resulting binding list is empty.
    std::vector<SkeletonIKDeclaration> skeletonIK;
};
}

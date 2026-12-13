// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "animated_bundle_model.hpp"
#include <memory>
namespace bf {
struct SoldierKitGeometryCatalog;
struct HandheldVisualNode {
    std::string name,type,skeleton,boundBone,mesh;
    int parent=-1;
    bool mainBone=false;
    M4 relative=matrix_identity_float4x4;
    V3 scale={1,1,1};
    std::vector<float> lodSquaredDistances;
};
struct HandheldVisualDefinition {
    std::string name;
    std::vector<HandheldVisualNode> nodes;
    struct Variant {size_t node;std::string key;std::vector<HandheldVisualNode> alternatives;};
    std::vector<Variant> variants;
    std::vector<std::string> unresolved;
    // Bounded ordered model projection; runtime effects remain owned by their
    // components. Retains all children of the recovered distance selector.
    static HandheldVisualDefinition load(Vfs&,const std::string& name,const std::string& source,
        std::shared_ptr<const SoldierKitGeometryCatalog> geometry={});
};
M4 animatedBundleBoundChild(const M4& boneLocal);
class HandheldModel {
    Vfs* assets;
    const AnimationStates* states;
    struct Skeleton {
        SkeletalPose bind,pose;
        std::unique_ptr<AnimationInstance> animation;
    };
    std::map<size_t,Skeleton> skeletons;
    std::map<std::string,BoneAnimation> clips;
    std::map<std::string,Mesh> variantMeshes;
    size_t commandNode=0;
    const BoneAnimation& clip(const AnimationClip&);
    void sample(size_t);
    void updateSkeleton(size_t,float,const AnimationRandom&);
public:
    HandheldVisualDefinition definition;
    std::vector<M4> transforms; // Relative to the soldier, after hand binding.
    std::map<size_t,Mesh> geometry;
    HandheldModel(Vfs&,HandheldVisualDefinition,const AnimationStates&);
    // Preload never consumes Bundle's construction ordinal. Bind the exact
    // choice retained by the actual HandFireArms, including dropped Kit reuse.
    void selectChildVariants(const std::map<std::string,std::string>&);
    const auto& childVariantMeshes()const{return variantMeshes;}
    void reset();
    // c54c8: the main root forwards to its first child's first child. A changed
    // state performs the original immediate zero-time visual update.
    void setAnimationState(int,const AnimationRandom&);
    void advance(float,const AnimationRandom&);
    // d31d8 supplies the soldier's absolute hand bone in soldier-local space.
    // c56e4 advances the complex child before deriving the main root matrix.
    void update(const M4& hand);
    const AnimationInstance* animation() const;
    const SkeletalPose* skeleton(size_t node) const;
    M4 root() const{return transforms.at(0);}
    // Original DistCompareSelector2 is controlled by the draw pass, not by a
    // first-person flag. Every ancestor LOD branch must admit this node.
    bool nodeVisible(size_t,const M4& soldierWorld,V3 cameraWorldPosition,
        float renderFieldOfView,float distanceLodFactor=1,bool comparisonPass=true,
        bool forceHighest=false) const;
};
}

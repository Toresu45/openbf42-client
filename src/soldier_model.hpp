// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "animation_state.hpp"
#include "skeletal_animation.hpp"
#include "portal_manager.hpp"
#include <optional>
namespace bf {
struct SoldierVisualPart {
    std::string name,type,source,mesh,skin,skeleton,boundBone;
    size_t childIndex=0;
    int firstPerson=0,boundBoneCount=0;
    unsigned randomVariants=0;
    float lodValue=1; // SoldierPartInfo constructor0xde2a0.
    bool dynamicShadow=false; // Retained declaration; shadow renderer is separate.
    M4 relative=matrix_identity_float4x4;
    V3 scale={1,1,1};
};
struct SoldierCameraDefinition {
    std::string name,source;
    M4 relative=matrix_identity_float4x4;
    int cameraId=0,pcoId=-1; // Raw template defaults, before owner fallback.
    size_t childIndex=0;
};
// Authored child-instance metadata, separate from the renderer's parts and
// the actual runtime ObjectNode hierarchy. Index0 is the soldier root;
// parentIndex==SIZE_MAX there. Unknown external templates are unresolved,
// never evidence that an AI component is absent. Repeated children remain
// distinct entries in authored preorder. A random child expands all numbered
// alternatives; these are mutually exclusive, not simultaneous runtime nodes.
struct SoldierAiHierarchyNode {
    std::string templateName,type,aiTemplate,source;
    size_t parentIndex=SIZE_MAX,childIndex=SIZE_MAX;
    unsigned variant=0,variantCount=0; // Zero for an ordinary child/root.
    bool resolved=false;
};
struct SoldierVisualDefinition {
    std::string name,source,skeleton;
    std::string networkableInfo;
    int material=-1; // SimpleObjectTemplate default, overridden by ObjectTemplate.material.
    std::string aiTemplate; // Exact root ObjectTemplate.aiTemplate spelling.
    std::vector<SoldierAiHierarchyNode> aiHierarchy;
    V3 center1pHands={0,0,0};
    V3 nameTagOffset={0,0,0}; // BFSoldierTemplate ctor0xdce4c / setter0x81b5d8.
    float characterHeight=0,firstPersonFov=1;
    std::array<float,2> lyingLookBounds{}; // setLiePointUpDownAngle, raw signed bounds.
    std::vector<SoldierVisualPart> parts;
    std::vector<std::string> scripts,unresolved;
    std::string radioLanguage; // Authored BFSoldier RadioLanguage; empty if absent.
    PortalPassingDefinition portalPassing;
    // Original findCameras ordering for admitted direct soldier cameras. The
    // source hierarchy must not conceal cameras behind unsupported PCO/LOD or
    // skeleton parenting. Sorted by cameraId; equal IDs retain authored order.
    std::vector<SoldierCameraDefinition> cameras;
    // A bounded ordered projection of this BFSoldier's authored file and
    // includes. It does not replace the pending full CON runtime.
    static SoldierVisualDefinition load(Vfs&,const std::string& soldierTemplate);
};
// updateVisibleSets 0xd3c14..0xd3c98. lodMetric is the original caller's
// normalized size metric, not a distance in metres.
bool soldierVisualPartVisible(const SoldierVisualPart&,bool firstPerson,bool parented,float lodMetric);
// handleFrameUpdate 0xd4a28..0xd4aa0: selected-item HideWeapon also clears
// first-person soldier render flag2. No selected item / non-firstperson leaves
// that root flag unchanged. The separate zoom/scope branch is not modeled here.
std::optional<bool> soldierFirstPersonRenderEnabled(bool firstPerson,bool hasSelectedItem,uint32_t lowerFlags);
// handleVisualUpdate 0xd43dc..0xd4448; per-display interpolation, no dt factor.
V3 soldierHandOffsetStep(V3 current,V3 target);
float soldierFovModifierStep(float current,float target);
// Recovered skeleton-axis conversion and first-person root, independent of
// model/kit names. Camera is the selected object's LOCAL matrix, before shake.
M4 soldierSkeletonBasis();
M4 soldierFirstPersonRoot(const M4& cameraRelative,const M4& shake,V3 center,V3 handOffset);
struct SoldierSkinnedPart {
    SoldierVisualPart definition;
    SkinnedMesh geometry;
};
class SoldierFirstPersonModel {
    Vfs* assets;
    SkeletalPose bindPose,pose;
    V3 handOffset={0,0,0}; // BFSoldier constructor +264..26c.
    float fovModifier=1; // BFSoldier constructor +274.
    bool sampledPose=false;
    std::map<std::string,BoneAnimation> clips;
    const BoneAnimation& animation(const AnimationClip&);
    void apply(const AnimationInstance&);
public:
    SoldierVisualDefinition definition;
    std::vector<SoldierSkinnedPart> parts;
    explicit SoldierFirstPersonModel(Vfs&,SoldierVisualDefinition);
    // Reuses choices already made by the owning soldier's Bundle construction.
    void setSpawnParts(const SoldierVisualDefinition&);
    // Samples existing upper/overlay instances after their display update.
    // No second clock advance, fabricated clip or lower-body application.
    void update(const AnimationInstance& upper,const M4& cameraRelative,const M4& shake,
        V3 handOffset,const AnimationInstance* overlay=nullptr);
    void advanceHandOffset(V3 itemTarget){handOffset=soldierHandOffsetStep(handOffset,itemTarget);}
    void advanceFovModifier(float target){fovModifier=soldierFovModifierStep(fovModifier,target);}
    V3 currentHandOffset() const{return handOffset;}
    float currentFieldOfView() const{return definition.firstPersonFov*fovModifier;}
    bool hasSampledPose() const{return sampledPose;}
    bool applyIk(const std::string& bone,const SkeletalPose::IkTarget&);
    void clearAllIk(){pose.clearAllIk();}
    void reset(); // Original first-person transition restores authored pose.
    void resetForSpawn(){clearAllIk();reset();handOffset={0,0,0};fovModifier=1;}
    const SkeletalPose& skeleton() const{return pose;}
};
}

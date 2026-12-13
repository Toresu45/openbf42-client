// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "soldier_model.hpp"
#include "soldier_stance.hpp"
#include "collision_geometry.hpp"
namespace bf {
struct SoldierCollisionBone {
    std::string name;
    float threshold=0,shift=0;
    uint32_t material=0;
};
// Per-bone values and visit order are independent. Setting one bone twice
// replaces its values but appends the same index to the collision sequence.
struct SoldierCollisionBoneTable {
    std::vector<SoldierCollisionBone> bones;
    std::vector<unsigned> sequence;
    void set(const SkeletalPose&,SoldierCollisionBone);
    std::optional<CollisionMeshHit> query(const SkeletalPose&,const M4& world,V3 start,V3 delta)const;
};
struct ObjectSoldierSkeleton150 {
    std::shared_ptr<const SkeletalPose> skeleton;
    SoldierCollisionBoneTable collision;
    // BFSoldierTemplate 0xdce4c. The angle range fields are left unwritten
    // by the constructor and become available when their setters execute.
    V3 center1pHands{},nameTagOffset{};
    float lodDistance=500;
    float slowDownMod=.4f; // BFSoldierTemplate +0x338
    SoldierPoseCameras cameras{};
    float characterHeight=-.9f,firstPersonFov=.45f,parachuteDrag=1,parachuteSpeed=1;
    float healFactor=.1f,selfHealFactor=.1f,repairFactor=.1f;
    float repairDistance=3,disarmMinesDistance=2,healDistance=5;
    std::optional<V2> turnAngles,pointAngles,liePointAngles;
    std::array<std::string,7> icons;
    std::array<int,2> initialStates{};
    std::shared_ptr<const AnimationStates> animations;
    int inventorySize=12,inventoryType=-1;
    struct Part {int firstPerson=0;float lod=1;};
    std::vector<Part> parts;
    struct BoneBinding {int child,bone,depth;};
    std::vector<BoneBinding> bindings;
};
// Ordered bounded projection; includes execute inline. The shared full CON
// runtime remains a separate dependency.
std::vector<SoldierCollisionBone> loadSoldierCollisionBones(
    const std::function<std::string(const std::string&)>& read,
    const std::string& source,const std::string& soldierName);
float soldierSegmentDistanceSquared(V3 a,V3 b,V3 c,V3 d);
class SoldierSkeletonCollision:private SoldierCollisionBoneTable {
    Vfs* assets;
    SkeletalPose pose;
    std::map<std::string,BoneAnimation> clips;
    float height=0,timer=0;
    int lastBoneIndex=-1;
    V3 lastWorldDelta={0,0,0};
public:
    SoldierSkeletonCollision(Vfs&,const SoldierVisualDefinition&);
    // Explicit fixture/component constructor, with the same original setter.
    SoldierSkeletonCollision(Vfs&,SkeletalPose,float characterHeight,
        const std::vector<SoldierCollisionBone>&);
    void setBone(SoldierCollisionBone);
    struct Update {
        float seconds=0,simulationFps=30;
        bool disabled=false,hasPhysics=true,firstPerson=false,authoritative=false;
        // Original server branch: caller saves +248/+24c, sets both0, invokes
        // handleVisualUpdate(seconds), restores them. It may change ASM/pose.
        std::function<void()> refreshVisualAtFullDetail;
    };
    bool update(const Update&,const AnimationStates&,const AnimationInstance& lower,
        const AnimationInstance& upper,const SkeletalPose& visual,const AnimationRandom&);
    static bool updatePose(float& timer,SkeletalPose& collision,float height,const Update&,
        const AnimationStates&,const AnimationInstance& lower,const AnimationInstance& upper,
        const SkeletalPose& visual,const AnimationRandom&,const std::function<const BoneAnimation&(const std::string&)>&);
    std::optional<CollisionMeshHit> query(const M4& objectWorld,V3 start,V3 delta);
    const SkeletalPose& skeleton() const{return pose;}
    const std::vector<unsigned>& collisionOrder()const{return sequence;}
    const SoldierCollisionBone& collisionBone(unsigned index)const{return bones.at(index);}
    float secondsToRefresh()const{return timer;}
    int lastBone()const{return lastBoneIndex;}
    V3 lastDelta()const{return lastWorldDelta;}
};
}

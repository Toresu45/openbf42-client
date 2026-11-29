// SPDX-License-Identifier: GPL-3.0-or-later
#include "scene_animation.hpp"
#include "collision_transform.hpp"
namespace bf {
SceneAnimation::SceneAnimation(Scene& s):scene(s),changed(s.objects.size()) {
    std::vector<bool> moving(scene.objects.size());
    for(size_t i=0;i<scene.objects.size();++i) {
        const auto& object=scene.objects[i];
        demand(object.parent<0||size_t(object.parent)<i,"Scenery hierarchy must precede its children");
        if(object.type=="rotationalbundle"&&object.parent>=0) {
            VehicleNode definition;definition.name=object.name;definition.type=object.type;
            definition.source=object.source;definition.parent=object.parent;
            definition.relative=object.relative;definition.properties=object.properties;
            try {rotations.push_back({i,VehicleTurret::load(definition)});moving[i]=true;}
            catch(const std::exception& error){unsupported.emplace(object.objectId,object.source+": "+error.what());}
        }
        // RotationalBundle::handleUpdate 0x18ffa0 skips motion without a
        // parent. A root still participates in metadata/sound placement.
        moving[i]=moving[i]||(object.parent>=0&&moving[size_t(object.parent)]);
        if(moving[i])movingObjects.push_back(i);
    }
    for(size_t i=0;i<scene.instances.size();++i) {
        auto& instance=scene.instances[i];
        if(instance.sceneObject==SIZE_MAX)continue;
        demand(instance.sceneObject<scene.objects.size(),"Invalid scenery instance owner");
        instance.moving=moving[instance.sceneObject];
        if(instance.moving)movingInstances.push_back(i);
    }
    for(size_t i=0;i<scene.colliders.size();++i) {
        const auto instance=scene.colliders[i].sceneInstance;
        if(instance!=SIZE_MAX&&scene.instances.at(instance).moving)movingColliders.push_back(i);
    }
    initialRotations=rotations;
    for(auto i:movingObjects)initialObjectPoses.push_back({scene.objects[i].relative,scene.objects[i].world});
    for(auto i:movingInstances)initialInstancePoses.push_back(scene.instances[i].matrix);
    for(auto i:movingColliders)initialColliders.push_back(scene.colliders[i]);
}
void SceneAnimation::reset() {
    rotations=initialRotations;std::fill(changed.begin(),changed.end(),false);
    for(size_t n=0;n<movingObjects.size();++n){auto& object=scene.objects.at(movingObjects[n]);object.relative=initialObjectPoses[n].relative;object.world=initialObjectPoses[n].world;}
    ++scene.poseSerial; // Renderer invalidation serial, not a simulation clock.
    for(size_t n=0;n<movingInstances.size();++n){auto& instance=scene.instances.at(movingInstances[n]);instance.matrix=initialInstancePoses[n];instance.poseRevision=scene.poseSerial;}
    for(size_t n=0;n<movingColliders.size();++n)scene.colliders.at(movingColliders[n])=initialColliders[n];
    for(auto& supply:scene.supplies)supply.world=scene.objectWorld(supply.objectId);
}
void SceneAnimation::updateNormal(float seconds) {
    demand(std::isfinite(seconds)&&seconds>=0,"Invalid scenery update interval");
    if(rotations.empty())return;
    for(auto index:movingObjects)changed[index]=false;
    bool any=false;
    // ObjectManager's normal update map is keyed by object ID (0x1a22d8,
    // 0x1a2374). Scene's admitted objects retain parent-first creation order.
    for(auto& rotation:rotations) {
        auto relative=rotation.state.update(seconds);
        if(rotation.state.changed){scene.objects[rotation.object].relative=relative;changed[rotation.object]=true;any=true;}
    }
    if(!any)return;
    for(auto index:movingObjects) {
        auto& object=scene.objects[index];
        changed[index]=changed[index]||(object.parent>=0&&changed[size_t(object.parent)]);
        if(changed[index])object.world=object.parent<0?object.relative:
            originalMatrixMultiply(object.relative,scene.objects[size_t(object.parent)].world);
    }
    ++scene.poseSerial;
    for(auto index:movingInstances) {
        auto& instance=scene.instances[index];if(!changed[instance.sceneObject])continue;
        instance.matrix=scene.objects[instance.sceneObject].world;
        for(unsigned axis=0;axis<3;++axis)instance.matrix.columns[axis]*=instance.meshScale[axis];
        instance.poseRevision=scene.poseSerial;
    }
    for(auto index:movingColliders) {
        auto& collider=scene.colliders[index];const auto& instance=scene.instances[collider.sceneInstance];
        if(instance.poseRevision!=scene.poseSerial)continue;
        collider.triangles.clear();collider.low={INFINITY,INFINITY,INFINITY};collider.high={-INFINITY,-INFINITY,-INFINITY};
        for(const auto& local:scene.meshes.at(instance.mesh).collision) {
            Triangle triangle{originalTransformPoint(instance.matrix,local.a),originalTransformPoint(instance.matrix,local.b),originalTransformPoint(instance.matrix,local.c),local.material};
            collider.triangles.push_back(triangle);
            for(auto point:{triangle.a,triangle.b,triangle.c}){collider.low=simd::min(collider.low,point);collider.high=simd::max(collider.high,point);}
        }
    }
    for(auto& supply:scene.supplies)if(changed.at(supply.objectId-1))supply.world=scene.objectWorld(supply.objectId);
}
std::optional<V3> SceneAnimation::rotationAngles(uint64_t objectId) const {
    for(const auto& rotation:rotations)if(scene.objects[rotation.object].objectId==objectId)return rotation.state.angles();
    return {};
}
std::optional<float> SceneAnimation::rotationSoundModifier(uint64_t objectId) const {
    for(const auto& rotation:rotations)if(scene.objects[rotation.object].objectId==objectId)return rotation.state.soundModifier();
    return {};
}
}

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_graph.hpp"
#include "positional_physics.hpp"
#include <list>
#include <memory>
#include <optional>
namespace bf {
class ObjectPhysicsRegistry140;
struct ObjectPhysicsRegistration140 {
    const ObjectPhysicsRegistry140* registry=nullptr;
    std::function<bool()> mobile;
    // Native iterator represents the original node +4 list-node pointer.
    std::optional<std::list<ObjectPhysicsRegistration140*>::iterator> position;
};
class ObjectPhysicsRegistry140 {
    std::list<ObjectPhysicsRegistration140*> nodes_;
public:
    void add(ObjectPhysicsRegistration140&);
    void remove(ObjectPhysicsRegistration140&);
    const std::list<ObjectPhysicsRegistration140*>& nodes()const{return nodes_;}
};
struct PointPhysicsConstruction140 {
    ObjectNode* owner=nullptr;
    PositionalPhysics linear;
    float drag=0,mass=1,gravityModifier=1,underwater=0;
    bool separateUpdate=false;
    uint32_t references=1;
    int sleepiness=0;
    ObjectPhysicsRegistration140 registration;
    explicit PointPhysicsConstruction140(uint8_t framesBeforeSleep);
};

// Ordinary PhysicsNode constructor state. Uses the shared positional accumulator;
// this component does not install an invented update loop or collision solver.
struct DynamicPhysicsConstruction140 {
    ObjectNode* owner=nullptr;DynamicPhysicsConstruction140* parent=nullptr;
    PositionalPhysics linear;
    simd::float3 rotationalSpeed={0,0,0},rotationalAcceleration={0,0,0};
    simd::float3 dragOffset={0,0,0},centerOfMassOffset={0,0,0},inertiaModifier={1,1,1};
    float drag=.1f,mass=1,gravityModifier=1,underwater=0;
    bool separateUpdate=false,rotationalUpdate=true;
    uint32_t references=1;int sleepiness=0;
    ObjectPhysicsRegistration140 registration;
    explicit DynamicPhysicsConstruction140(uint8_t framesBeforeSleep);
};
struct SimplePhysicsProperties140 {
    float drag=0,mass=1;
    simd::float3 dragOffset={0,0,0},centerOfMassOffset={0,0,0},inertiaModifier={1,1,1};
};
// Called at SimpleObjectTemplate virtual+74/+7c once a mobile branch is
// selected. Getter callbacks preserve the original late template reads.
struct DynamicPhysicsServices140 {
    ObjectPhysicsRegistry140* registry=nullptr;
    std::function<uint8_t()> framesBeforeSleep;
    std::function<float()> drag,mass;
    std::function<simd::float3()> dragOffset,centerOfMassOffset,inertiaModifier;
};
void originalConstructDynamicPhysics140(ObjectNode&,std::unique_ptr<DynamicPhysicsConstruction140>&,
    const DynamicPhysicsServices140&);
void originalRemoveDynamicPhysics140(std::unique_ptr<DynamicPhysicsConstruction140>&,ObjectPhysicsRegistry140&);
void originalConstructPointPhysics143(ObjectNode&,std::unique_ptr<PointPhysicsConstruction140>&,
    const DynamicPhysicsServices140&);
void originalRemovePointPhysics143(std::unique_ptr<PointPhysicsConstruction140>&,ObjectPhysicsRegistry140&);
}

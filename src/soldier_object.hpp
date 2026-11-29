// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "soldier_collision.hpp"
#include "collision_mesh.hpp"
#include <functional>
#include <optional>
namespace bf {
struct SoldierPairBody {simd::float3 position,velocity;bool mounted;};
struct SoldierPairSeparation {std::optional<simd::float3> first,second;};
SoldierPairSeparation soldierPairSeparation(const SoldierPairBody&,const SoldierPairBody&);
struct ObjectResponseShares {float first,second;};
// Branch where both resolved root nodes and the second object's own node exist.
ObjectResponseShares objectMassResponseShares(float firstMass,float secondMass,float pairFraction);
struct ObjectGeometryHit {
    simd::float3 worldPoint,normal;
    float normalDistance,segmentDistance;
    uint32_t material;
};
struct SoldierObjectSweep {
    simd::float3 objectPosition,rootPosition,firstLinearVelocity,secondLinearVelocity;
    simd::float3x3 rotation;
    float dt;
    ObjectResponseShares shares;
    bool firstHasOwnNode,secondHasOwnNode;
};
struct ObjectContact {
    unsigned vertex;
    simd::float3 worldPoint,relativePoint,velocity,normal;
    uint32_t firstMaterial,secondMaterial;
    float penetration;
};
struct SoldierObjectCalls {
    // Original bool argument is false; material in/out starts at one for the
    // whole loop and is retained between queries. Geometry selection and world
    // transforms must be established by the caller.
    std::function<std::optional<ObjectGeometryHit>(simd::float3,simd::float3,uint32_t)> query;
    std::function<simd::float3(simd::float3)> firstTangentSpeed,secondTangentSpeed;
    std::function<simd::float3()> firstPosition,secondPosition;
    // False vetoes this vertex. Second notification reverses velocity and
    // material order, but keeps the geometry normal unchanged.
    std::function<bool(const ObjectContact&)> firstCollision,secondCollision;
    std::function<void(const ObjectContact&)> firstImpulse,secondImpulse;
};
// Soldier vs non-soldier/non-projectile vertex loop, AFTER pair eligibility,
// geometry/root-node resolution and response-share selection. Not the object
// manager or a complete soldier controller. Each contact runs before next query.
unsigned visitSoldierObjectContacts(const SoldierCollisionPoints&,const SoldierObjectSweep&,
    const SoldierObjectCalls&);
unsigned visitSoldierObjectContacts(const std::vector<CollisionVertex>&,const SoldierObjectSweep&,
    const SoldierObjectCalls&);
// Non-soldier source after the same pair/root/geometry gates. Keeps the face
// normal; the optional projectile branch rejects a returned material90.
unsigned visitVehicleObjectContacts(const std::vector<CollisionVertex>&,
    const SoldierObjectSweep&,const SoldierObjectCalls&,bool sourceProjectile=false);

}

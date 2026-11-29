// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <simd/simd.h>
#include <functional>
namespace bf {
// getTangentSpeed after getRootNode resolution: root position and speeds only.
// The lever arm uses the root origin, without subtracting center-of-mass offset.
simd::float3 rootTangentSpeed(simd::float3 worldPoint,simd::float3 rootPosition,
    simd::float3 linearVelocity,simd::float3 angularVelocity);
// Original PhysicsNode arithmetic subset. No collision dispatch, sleep,
// gravity injection, parent nodes or rotational integration is implied.
struct PositionalPhysics {
    simd::float3 position={0,0,0},velocity={0,0,0};
    simd::float3 acceleration={0,0,0},friction={0,0,0},rotationalFriction={0,0,0};
    float frictionCount=0;
    // Ordinary root-node branch of addFrictionAtAbsolutePosition.
    void addFriction(simd::float3 absolutePoint,simd::float3 contribution);
    // updatePositionalPhysics only. This deliberately does NOT reset count:
    // original updateRotationalPhysics performs that later in the tick.
    void updatePosition(float seconds);
    // Original virtual position setter runs BEFORE acceleration/friction clear.
    // Required by connected object-graph callers; the arithmetic-only overload
    // above remains useful for isolated fixtures.
    void updatePosition(float seconds,const std::function<void(simd::float3)>& setPosition);
    void finishRotationalFriction();
    void queueGravity(float gravity,float modifier);
    // updatePositionalDragSimple AFTER branch selection and wind resolution.
    // Queued before position integration; advanced/water drag is separate.
    void applySimpleDrag(simd::float3 wind,float radius,float velocityMultiplier,float drag,float mass);
    // Geometry branch at 0x36514..0x36620 and 0x34b88..0x34f40. Bounds are
    // the resolved geometry's LOCAL bounds; immersion is the previous tick's
    // terrain-water depth, not body-center depth or a swimming boolean.
    void applyAdvancedDrag(simd::float3 wind,simd::float3x3 rotation,
        simd::float3 minimum,simd::float3 maximum,float immersion,float drag,float mass);
};
// PointPhysicsNode::updatePhysics zero-drag branch, shared by point projectiles
// and geometry Particle objects. No ordinary-node clamps/friction/sleep apply.
void originalPointPhysicsStep(PositionalPhysics&,float seconds,float gravity,float gravityModifier);
// PointPhysicsNode positive-drag branch. Radius is the owning composite's
// current geometry radius; mass and underwater are retained node properties.
// Wind and drag are sampled before integration; gravity is queued afterward.
void originalPointPhysicsStep(PositionalPhysics&,float seconds,float gravity,float gravityModifier,
    simd::float3 wind,float drag,float mass,float radius,float underwater);
}

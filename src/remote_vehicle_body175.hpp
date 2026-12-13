// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_physics_owner140.hpp"
#include "vehicle_physics.hpp"
namespace bf {
struct Terrain;
VehicleRootPhysics readRemoteVehicleBody175(ObjectNode&,const DynamicPhysicsConstruction140&);
void storeRemoteVehicleBody175(DynamicPhysicsConstruction140&,const VehicleRootPhysics&);
std::optional<GeometryBounds> remoteVehiclePhysicsBounds175(ObjectNode&,CollisionTraversalContext&);
std::optional<float> remoteVehicleTerrainVertexFloor(ObjectNode&,CollisionTraversalContext&);
bool remoteVehicleAboveTerrain175(const Terrain&,V3 footprintLow,V3 footprintHigh,float lowestY);
void integrateRemoteVehicleBody175(ObjectNode&,DynamicPhysicsConstruction140&,VehicleRootPhysics&,
    CollisionTraversalContext&,float seconds,uint8_t framesBeforeSleep,V3 wind);
}

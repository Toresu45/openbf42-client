// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_graph.hpp"
namespace bf {
class SoldierPreview;
struct VehiclePosition {
    int id=0;
    size_t owner=0,camera=0,seat=0;
    bool seatless=false; // Original direct PCO attachment when no SeatObject exists.
    std::vector<size_t> cameras; // Ascending CameraId, stable breadth-first ties.
    std::vector<int> allowedPositionIds; // Empty permits every numbered target.
    bool permits(int target) const {
        return allowedPositionIds.empty()||std::find(allowedPositionIds.begin(),allowedPositionIds.end(),target)!=allowedPositionIds.end();
    }
};
// Original PCO IDs are allocated breadth-first. Seat lookup prunes nested PCOs;
// camera lookup walks the owner's subtree and filters explicit/inherited PCO IDs.
// Root-only callers retain the complete graph's numbering.
// Assigned PCO IDs in breadth-first visit order, without requiring cameras.
std::vector<std::pair<int,size_t>> vehicleControlObjectIds(VehicleCollisionGraph&);
void applySoldierSeatAnimation(SoldierPreview&,const VehicleCollisionGraph&,const VehiclePosition&);
// Camera-less PCOs without an EntryPoint remain world objects, not positions.
std::vector<VehiclePosition> vehiclePositions(VehicleCollisionGraph&,bool rootOnly=false);
// BFfindEntryPoint 0x15af74..0x15b038 resolves the candidate's ROOT control
// object. Its runtime ownership is distinct from the ObjectSpawner's team.
// Apply after distance validation, before replacing the nearest candidate.
bool vehicleEntryTeamPermits(int playerTeam,int rootControlTeam);
// Narrow projections of getEntryPoint / validateBFEntryPoint. These do NOT
// perform the world's BFfindEntryPoint query or enter/exit a player. Runtime
// occupancy and Armor destruction state must be supplied by their owners.
std::optional<size_t> vehicleEntryPoint(VehicleCollisionGraph&,size_t playerOwner);
struct VehicleEntryCalls {
    bool editorActive=false;
    std::function<bool(size_t)> occupied;
    // nullopt means this node has no Armor component (not an intact Armor).
    std::function<std::optional<bool>(size_t)> armorDestroyed;
};
std::optional<size_t> validateVehicleEntry(VehicleCollisionGraph&,size_t candidate,V3 playerPosition,
    float searchRadius,bool useEntryRadius,const VehicleEntryCalls&);
}

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_dynamics.hpp"
namespace bf {
enum class ObjectSpawnerHoldAction {None,Hold,Release};
// ObjectSpawner::handleFrameUpdate's held-object branch. The full spawner
// scheduler (distance/delay/count, creation and destruction) is not implied.
struct ObjectSpawnerHold {
    bool holding=false;
    struct Inputs {
        bool frameEnabled=true,server=true,active=true,childExists=true;
        int remaining=-1;
        bool childDestroyed=false;
        std::optional<float> firstEngineRPM;
    };
    ObjectSpawnerHoldAction frame(const Inputs&);
};
// PhysicsNode::reset, not a reset of the vehicle/engine/response subsystem.
void resetSpawnerHeldRoot(VehicleRootPhysics&);
// Adapter for the existing initial-spawn projection. Bind after all bodies
// exist, and update once AFTER rendering (never inside the physics tick).
class VehicleSpawnerHolds {
public:
    void bind(const std::vector<VehicleDynamics*>&);
    void frame(const std::vector<VehicleDynamics*>&,const std::function<bool(size_t)>& enabled={});
    void add(const std::vector<VehicleDynamics*>&,size_t child,std::optional<size_t> parent);
    // The caller already passed the original frame-entry gates. This tail
    // still runs when creation reduced the remaining count to zero.
    bool frameSpawnedObject(const std::vector<VehicleDynamics*>&,size_t child);
    void dropSpawnedObject(size_t child);
    bool holding(size_t model) const;
    size_t size() const{return records.size();}
    size_t outsideProjection() const{return omittedParents;}
private:
    struct Record {
        size_t child;
        std::optional<size_t> parent,engine;
        ObjectSpawnerHold state;
    };
    void frameRecord(const std::vector<VehicleDynamics*>&,Record&,bool frameAdmitted);
    std::vector<Record> records;
    size_t omittedParents=0;
};
}

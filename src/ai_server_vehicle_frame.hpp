// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <vector>
#include <functional>
#include <cstddef>
#include <map>
namespace bf {
class AiServerPlacedSpawnWorld;
class AiInfantryEncounterSight;
class AiLiveInformationWorld;
class JeepLiveWorld;
class PlayerManager;
class VehicleDynamics;
class VehicleStaticContacts;

// Ordinary vehicle phases, excluding the subtree simulated by a living driver.
// The caller supplies bodies in actual creation order and runs the player and
// post-display spawner phases separately. All borrowed owners outlive the frame.
class AiServerVehicleFrame {
    AiServerPlacedSpawnWorld& placed_;
    JeepLiveWorld& world_;
    PlayerManager& players_;
    std::vector<VehicleDynamics*> bodies_;
    std::map<VehicleDynamics*,size_t> controlled_;
    struct ContactBinding {
        VehicleStaticContacts* scenery;
        std::function<void(size_t,float)> contacts;
    };
    std::vector<ContactBinding> previousContacts_;
public:
    AiServerVehicleFrame(AiServerPlacedSpawnWorld&,JeepLiveWorld&,PlayerManager&);
    ~AiServerVehicleFrame();
    AiServerVehicleFrame(const AiServerVehicleFrame&)=delete;
    void addVehicle(VehicleDynamics&);
    void removeVehicle(VehicleDynamics&);
    std::vector<VehicleDynamics*> removedBodies() const;
    void normal();
    void integrate();
    void prepareGrids(AiInfantryEncounterSight&);
    void notifyGridAi(AiLiveInformationWorld&);
    void collide();
    void finish();
};
}

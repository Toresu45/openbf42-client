// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "scenery_geometry.hpp"
#include "vehicle_graph.hpp"
namespace bf {
class AiServerPlacedSpawnWorld;
using AiVehiclePortalCache=std::map<std::string,std::shared_ptr<const PortalMeshData>>;
// Cover queries the live vehicle hierarchy. The geometry file identifier for
// AIM lookup and the mounted mesh path for portal data are distinct.
class AiVehicleCoverGeometry {
    AiGeometryBindings geometry_;
    PortalMeshBindings portals_;
    std::vector<std::unique_ptr<StandardMeshInstance>> meshes_;
public:
    AiVehicleCoverGeometry(Vfs&,VehicleCollisionGraph&,AiVehiclePortalCache&);
    AiCoverServices services(Vfs&,VehicleCollisionGraph&,AiServerPlacedSpawnWorld&)const;
};
}

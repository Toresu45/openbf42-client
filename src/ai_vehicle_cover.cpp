// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_vehicle_cover.hpp"
#include "ai_server_spawn_selection.hpp"
namespace bf {
AiVehicleCoverGeometry::AiVehicleCoverGeometry(Vfs& assets,VehicleCollisionGraph& graph,AiVehiclePortalCache& cache){
    for(size_t i=0;i<graph.nodes.size();++i){
        auto& node=*graph.nodes[i];
        if(!node.object.geometry)continue;
        const auto& authored=graph.model.nodes[i];
        demand(node.mesh,"Vehicle Cover geometry has no loaded mesh");
        // Cover asks for the first geometry of its owner. Unrelated animated
        // children need no StandardMesh interface. A lookup on one still fails.
        if(authored.standardGeometryFile){
            auto source=std::make_shared<SceneryGeometryTemplate>();
            source->file=*authored.standardGeometryFile;source->scale=authored.meshScale;
            auto& mesh=meshes_.emplace_back(std::make_unique<StandardMeshInstance>(source,node.mesh->bounds));
            geometry_.bind(*node.object.geometry,mesh->aiOperations());
        }
        portals_.bindLookup(node.object,[&authored,&assets,&cache]()->const PortalMeshData*{
            demand(authored.standardGeometryFile.has_value(),("Missing vehicle portal interface for "+authored.name).c_str());
            auto portal=cache.find(authored.mesh);
            if(portal==cache.end()){
                auto data=readStandardMeshPortals(assets.read(authored.mesh));
                portal=cache.emplace(authored.mesh,data?std::make_shared<PortalMeshData>(std::move(*data)):nullptr).first;
            }
            return portal->second.get();
        });
    }
}
AiCoverServices AiVehicleCoverGeometry::services(Vfs& assets,VehicleCollisionGraph& graph,AiServerPlacedSpawnWorld& placed)const{
    return {&geometry_,&portals_,&graph.context,&assets,[&placed](ObjectNode& o){return placed.directArmor(o);}};
}
}

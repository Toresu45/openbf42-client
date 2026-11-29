// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_infantry_ground.hpp"
#include "ai_bot_construction.hpp"
#include "ai_server_spawned_bot.hpp"
#include "object_collision_mesh.hpp"
#include "terrain.hpp"

namespace bf {
const std::vector<uint32_t>& originalAiInfantryObjectsBelow(AiBotMainOwner& bot,AiServerSoldierWorld& world,
        const AiLiveInformation& equipment){
    demand((equipment.types&0x00400000u)&&world.information().lookup(bot.currentEquipment)==&equipment,
        "Pathfinding ground requires the registered infantry generation");
    return originalAiObjectsBelow(bot,world,equipment,[&]{return world.primary().physical(*equipment.object).radius(equipment.handle);});
}
const std::vector<uint32_t>& originalAiObjectsBelow(AiBotMainOwner& bot,AiServerSoldierWorld& world,
        const AiLiveInformation& equipment,const std::function<float()>& equipmentRadius){
    demand(world.information().lookup(bot.currentEquipment)==&equipment,"Objects below requires current equipment");
    (void)world.time();
    const float radius=equipmentRadius();
    auto* grids=world.sources().grids();demand(grids,"Missing pathfinding Information grids");
    auto& live=world.information();auto& known=world.knowledge().world();
    auto stationary=[&](void* raw){
        if(auto* info=live.identify(raw))return !(info->flags&4u);
        auto* k=known.identify(raw);demand(k,"Unknown ground-candidate Information");
        return !(k->flags()&4u);
    };
    std::vector<uint32_t> below;
    for(int side:{bot.side,0})for(bool unit:{true,false}){
        const auto p=equipment.position();
        grids->grid(side,unit).withinCircle({p[0],p[2]},radius,below,stationary);
    }
    bot.objectsBelow=std::move(below);
    bot.belowObjectsUpdatedAt=float(world.time()); // BotMain+20c
    return bot.objectsBelow;
}
AiMediumSoldierGround originalAiInfantryPathGround(AiBotMainOwner& bot,AiServerSoldierWorld& world,
        const Terrain& terrain,const AiLiveInformation& equipment,float x,float z){
    auto& physical=world.primary().physical(*equipment.object);
    return originalAiEquipmentPathGround(bot,world,terrain,equipment,physical.smallestRadius(equipment.handle),
        [&]{return physical.radius(equipment.handle);},x,z);
}
AiMediumSoldierGround originalAiEquipmentPathGround(AiBotMainOwner& bot,AiServerSoldierWorld& world,
        const Terrain& terrain,const AiLiveInformation& equipment,float fall,const std::function<float()>& radius,float x,float z){
    const V3 rayOrigin{x,equipment.position()[1]+fall,z},direction{0,-2.f*fall,0};
    const auto& below=originalAiObjectsBelow(bot,world,equipment,radius);
    auto& live=world.information();auto& known=world.knowledge().world();
    std::optional<CollisionMeshHit> hit;
    CollisionTraversalContext context;
    for(uint32_t handle:below){
        ObjectNode* object=nullptr;
        if(auto* info=live.lookup(handle))object=info->object;
        else if(auto* k=known.lookup(handle))object=&k->object();
        if(!object)continue;
        auto* faces=originalObjectCollisionMesh(*object,context).vectorCollider();
        if(!faces)continue;
        demand(bool(faces->query),"Missing ground vector collision operation");
        // The selected ICollisionMesh supplies the collider, but +38 is
        // called on the candidate IObject, even for geometry from its LOD.
        hit=faces->query(object->worldTransform(),rayOrigin,direction,UINT32_MAX);
        if(hit){
            if((equipment.types&0x00400000u)||hit->material!=110)break;
            hit.reset(); // BFEnvironment 0x6742f4 skips this face for vehicles.
        }
    }
    const auto ground=terrain.facetedCollisionSurfaceAt(x,z);
    if(hit&&ground.height<=hit->point.y)return {hit->point.y,hit->normal,fall};
    return {ground.height,ground.normal,fall};
}
}

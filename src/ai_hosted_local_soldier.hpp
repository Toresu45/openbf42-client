// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_infantry_encounter_sight.hpp"
#include "ai_server_soldiers.hpp"

namespace bf {
// The listen-server player already owns the soldier, equipment and physics.
// Attach the same per-generation AI components used by the roster at spawn,
// before pickupKit publishes the actual Kit and its ordered weapon list.
class AiHostedLocalSoldier {
    JeepLiveWorld& world;
    AiServerSoldiers& server;
    AiInfantryEncounterSight& sight;
    PortalManager& portals;
    AiServerPlacedSpawnWorld& placed;
    const std::map<int,SoldierVisualDefinition>& templates;
    std::set<ObjectNode*> lives;
    decltype(world.soldierSpawned) spawned,removed;
    void forget(ObjectNode& root){
        if(!lives.erase(&root))return;
        server.soldiers.remove(root);
        if(portals.hasPassing(root))portals.unregisterPassing(root);
        server.actors.releaseLocal(root);
    }
    void enter(SoldierPreview& actor){
        auto& owner=world.localPlayerOwner();
        // Destroyed, non-retained generations have no corpse-removal callback.
        for(auto it=lives.begin();it!=lives.end();){
            auto* old=*it++;
            if(server.actors.actor(*old)->removed())forget(*old);
        }
        const auto& visual=templates.at(owner.player.team);
        if(visual.aiTemplate.empty())return;
        auto& pinned=server.actors.pinLocal(owner,actor,visual);
        auto& root=pinned.state().object;
        lives.insert(&root);
        try{
            if(visual.portalPassing.enabled)portals.registerPassing(root,visual.portalPassing.coordinate);
            server.soldiers.initialize(owner,pinned,visual);
            server.soldiers.entered(owner);
        }catch(...){forget(root);throw;}
    }
public:
    AiHostedLocalSoldier(JeepLiveWorld& w,AiServerSoldiers& server,AiInfantryEncounterSight& sight,
        PortalManager& portals,AiServerPlacedSpawnWorld& placements,const std::map<int,SoldierVisualDefinition>& defs)
        :world(w),server(server),sight(sight),portals(portals),placed(placements),templates(defs){
        demand(!w.playerState().alive&&!w.soldierItemCreated&&!w.soldierItemRemoving&&!w.soldierKitChanged&&!w.localSoldierExpired,
            "Local AI registration must precede first deployment and kit construction");
        auto& kits=server.inventoryWorld();
        w.soldierItemCreated=kits.soldierItemCreated;
        w.soldierItemRemoving=kits.soldierItemRemoving;
        w.soldierKitChanged=kits.soldierKitChanged;
        spawned=std::move(w.soldierSpawned);removed=std::move(w.soldierRemoved);
        w.soldierSpawned=[this](SoldierPreview& actor){enter(actor);if(spawned)spawned(actor);};
        w.soldierRemoved=[this](SoldierPreview& actor){forget(actor.state().object);if(removed)removed(actor);};
        w.localSoldierExpired=[this](SoldierPreview& actor){forget(actor.state().object);};
        sight.bindLocalPlayer(&w.localPlayerOwner());
        placed.bindLocalSoldierInformation(&server.soldiers.information());
        kits.bindHostedKitWorld(w);
    }
    ~AiHostedLocalSoldier(){
        server.unbindHostedKits();
        sight.bindLocalPlayer(nullptr);placed.bindLocalSoldierInformation(nullptr);
        world.soldierSpawned=std::move(spawned);world.soldierRemoved=std::move(removed);
        world.localSoldierExpired={};
        world.soldierItemCreated={};world.soldierItemRemoving={};world.soldierKitChanged={};
        while(!lives.empty())forget(**lives.begin());
    }
};
}

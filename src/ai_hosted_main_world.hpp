// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_main_construction.hpp"
#include "ai_environment_runtime.hpp"
#include "ai_live_information.hpp"
#include "renderer_vertex_buffer.hpp"
#include "object_world_registry.hpp"
namespace bf {
// Shared level owners for the original Main path. The caller supplies its own
// authored settings, player state and random streams; no duplicate bot pool.
struct AiHostedMainWorld {
    AiWorldMapSettings navigation;AiEnvironmentGridSettings gridSettings;
    WorldMapSizeState world;ObjectIdentityRegistry identities;std::unique_ptr<ObjectWorldRegistry> objects;
    AiMainGlobals main;AiBotManagerGlobals bots;AiMainChildGlobals children;
    AiMainPreparationState preparation;AiDebugRendererPublication debug;AiEnvironmentGlobals environment;
    AiLiveInformationWorld informationWorld;std::map<uint32_t,AiSpawnWorldPosition> positions;
    AiInformationGridProviders information;
    RendererVertexBlockRuntime renderer{std::shared_ptr<void>{}}; //Explicit pre-device checkpoint.
    AiRenderResources resources{[this]{return &renderer;}};AiRenderUtil renderUtil{resources};
    AiHostedMainWorld():information{informationWorld.handles(),
        [this](void* p)->const AiSpawnWorldPosition&{const auto* i=informationWorld.identify(p);
            demand(i,"Grid received unknown real Information");return positions[i->handle]=i->position();},
        [this](void* p){const auto* i=informationWorld.identify(p);demand(i&&!(i->flags&1u),"Checkpoint lacks reached Physical Information radius");return 0.f;},
        [this](void* p){const auto* i=informationWorld.identify(p);demand(i,"Grid sort received unknown Information");(void)i->sort();}}{}
    AiStartupCommandResult worldCommand(const AiStartupCommand& c){
        auto r=navigation.dispatch(c);if(r.status!=AiStartupCommandStatus::Unsupported)return r;
        r=gridSettings.dispatch(c);if(r.status!=AiStartupCommandStatus::Unsupported)return r;
        return world.dispatch(c,[&](const WorldMapGridInitialization& g){objects=std::make_unique<ObjectWorldRegistry>(identities,
            originalObjectWorldGridParameters(simd::float2{g.minimum[0],g.minimum[1]},simd::float2{g.maximum[0],g.maximum[1]}));});
    }
    AiMainConstructionSources bind(Vfs& assets,std::string prefix,AiMainSettingsView& settings,AiPlayerSharedState& players,AiAStarRandom random){
        AiMainConstructionSources s;s.settings=[&settings]{return &settings;};
        s.publishedBehaviorByte=[&settings]{return settings.behaviors.botBehaviorCount();};
        s.publishedRadio=[&settings]{return settings.capacity.radio();};s.preparation=&preparation;s.performance=nativeAiPerformanceCounter();
        s.children=&children;s.bots=&bots;s.players=&players;s.debug=&debug;s.renderResources=&resources;
        s.assets=&assets;s.levelPrefix=std::move(prefix);s.pathRandom=std::move(random);
        s.environment=&environment;s.world=&world;s.information=&information;s.renderUtil=&renderUtil;return s;
    }
};
}

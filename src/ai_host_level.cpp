// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_host_level.hpp"
#include "ai_environment_runtime.hpp"
#include "ai_strategic_side.hpp"
#include <algorithm>
namespace bf {
AiMainSettingsView& AiHostLevel::settings() const {
    demand(bool(sources_.settings), "Host script requires AISettings");
    auto* value = sources_.settings();
    demand(value, "Host script reached missing published AISettings");
    return *value;
}
AiHostLevel::AiHostLevel(AiConsoleMainOwner& console, const AiMainConstructionSources& sources)
    : sources_(sources), commands_(console, sources, [this] { return &strategies_; }),
      areas_({
          [this]() -> const AiPathfindingSetup* {
              auto* setup = sources_.children ? sources_.children->pathfindingSetup : nullptr;
              return setup ? &setup->setup() : nullptr;
          },
          [this] { return &settings().interpreters; },
          [this](AiSpawnPosition corner, AiSpawnPosition center) {
              return originalAiFindStrategicControlPoint(conquest_.catalog(), corner, center);
          }
      }) {}
AiStartupCommandResult AiHostLevel::dispatch(const AiStartupCommand& command) {
    const auto name = canonical(command.name);
    // Area declarations can query control points inside this same invocation.
    // Observe explicit placements as their Object commands execute.
    if (name.rfind("game.",0)==0 || name.rfind("object.",0)==0 || name.rfind("objecttemplate.",0)==0) {
        conquest_.observe(command.source.file, command.source.line, name, command.args, currentPlacement_);
    }
    auto result = commands_.dispatch(command);
    if (result.status != AiStartupCommandStatus::Unsupported) return result;
    result = areas_.dispatch(command);
    if (result.status != AiStartupCommandStatus::Unsupported) return result;
    result = strategies_.dispatch(command);
    if (result.status != AiStartupCommandStatus::Unsupported) return result;
    if (name == "aisettings.setbotskill" || name == "aisettings.setsaiupdatefrequency" ||
        name == "aisettings.setrespawnallowed") return settings().turn.dispatch(command);
    auto* path = sources_.children ? sources_.children->pathfindingSetup : nullptr;
    return path ? path->setup().dispatch(command) : AiStartupCommandResult{};
}

namespace {
bool sideInMask(uint32_t mask, int side) {
    const unsigned shift = unsigned(side) & 63u;
    return shift < 32u && (mask & (1u << shift));
}
}
AiStrategicTurnWorld AiHostLevel::turnWorld(const AiMainGlobals& globals, const ConquestState& game,
        const AiHostInformationServices& info) const {
    AiStrategicTurnWorld world;
    world.areaManager = [this] { return &areas_; };
    world.maximumBots = [this] { return settings().capacity.maximumBots(); };
    world.strategicStrengthCount = [] { return 2; }; // AISettings::getNStrategicStrengths, 0x725ab4
    world.orders.vehicleGroup = [this](int type) { return settings().interpreters.vehicleGroup(type); };
    world.settings = [this] { return &settings().turn; };
    world.strategies = [this] { return &strategies_; };
    world.sharedUniform = sources_.pathRandom.uniform;
    world.map.performance = sources_.performance;
    world.map.environment = [this] { return sources_.environment ? sources_.environment->active : nullptr; };
    world.map.handles = sources_.information ? &sources_.information->handles : nullptr;
    world.map.informationTypes = info.types;
    world.map.security = info.security;
    world.map.information = info.areaInformation;
    world.map.position = info.position;
    world.map.basicTemperature = info.basicTemperature;
    world.map.setTemperature = info.setTemperature;
    world.map.mobileMaxSpeed = info.mobileMaxSpeed;
    world.map.battleStrengthCount = []{return 6;};
    world.map.strategicStrengthCount = world.strategicStrengthCount;
    world.unit = info.unit;
    world.state.publishedTimer = [&globals]() -> const AiMainClock* {
        return globals.timer ? &globals.timer->owner->clock() : nullptr;
    };
    world.state.tickets = [&game](int side) { return game.tickets().at(size_t(side)); };
    world.state.numberOfControlPoints = [&game](int side) {
        return int(std::count_if(game.points().begin(), game.points().end(),
            [side](const ConquestControlPointState& point) { return point.team == side; }));
    };
    world.state.strategicAreas = [this] { return &areas_.areas(); };
    world.areaUpdate = [this, &game, &globals, &info](AiStrategicSide& side) {
        AiStrategicAreaUpdateSources sources;
        sources.strategicAreas = [this] { return &areas_.areas(); };
        sources.vehicleGroupCount = [this] { return int(areas_.vehicleGroups().size()); };
        sources.publishedSide = [&globals](int team) {
            demand(globals.main && globals.main->owner, "Area update lost the published AI Main");
            return globals.main->owner->strategicSide(unsigned(team));
        };
        sources.observation = [this, &game, &info, &side] {
            demand(sources_.information, "Area observation requires the Information manager");
            return AiStrategicAreaServices{sources_.information->handles, info.areaInformation,
                [this](int team, bool primary) -> AiInformationGrid& {
                    demand(sources_.environment && sources_.environment->active, "Area lost the published environment");
                    return sources_.environment->active->grids().grid(team, primary);
                }, info.currentEquipment,
                [&side](int team) { return sideInMask(side.friendlyMask(), team); },
                [&side](int team) { return sideInMask(side.enemyMask(), team); },
                [&game](AiSpawnPosition corner, AiSpawnPosition center) {
                    return originalAiFindStrategicControlPoint(game.catalog(), corner, center);
                },
                [&game](int id) { return game.points().at(size_t(id)).team; }};
        };
        return sources;
    };
    return world;
}
}

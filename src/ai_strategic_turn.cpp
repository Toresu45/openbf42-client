// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_strategic_turn.hpp"
#include "ai_environment_runtime.hpp"
#include "ai_strategic_strategy.hpp"
namespace bf {
namespace {
const AiStrategicTurnSettings& currentSettings(const AiStrategicTurnWorld& world) {
    demand(bool(world.settings), "Strategic turn requires the current AISettings");
    const auto* settings = world.settings();
    demand(settings, "Strategic turn reached an absent AISettings");
    return *settings;
}
}
AiStrategicScheduleProviders originalAiStrategicTurn(AiStrategicSide& side, const AiStrategicTurnWorld& world) {
    AiStrategicScheduleProviders phases;
    phases.updateStrengths = [&] {
        demand(bool(world.map.environment), "Strategic strength update requires the current environment");
        auto* environment = world.map.environment();
        demand(environment, "Strategic strength update reached an absent environment");
        originalAiUpdateGridStrengths(side.strengths(), side.side(), environment->grids().grid(side.side(), true),
            world.map.informationTypes, world.map.handles, world.unit);
    };
    phases.updateMap = [&](float budget) {
        auto sources = world.map;
        auto sideInMask=[](uint32_t mask,int team){const auto n=unsigned(team)&63u;return n<32u && (mask&(1u<<n));};
        sources.friendly=[&](int team){return sideInMask(side.friendlyMask(),team);};
        sources.enemy=[&](int team){return sideInMask(side.enemyMask(),team);};
        sources.updateStates = [&](AiStrategyValues& friendly, AiStrategyValues& enemy) {
            side.updateStates(friendly, enemy, world.state);
        };
        return side.updateMap(budget, sources);
    };
    phases.updateFrequency = [&] { return currentSettings(world).updateFrequency; };
    phases.prepareUpdate = [&] {
        demand(world.kits && world.sharedSpawnScratch && world.spawnEnvironment,
            "Strategic preparation requires the shared kit, spawn environment and scratch owners");
        const auto spawn = world.spawnEnvironment(side);
        side.roster().prepare(side.strengths(), side.reservations(), world.roster,
            [&] { return currentSettings(world).respawnAllowed != 0; }, spawn, *world.kits,
            originalAiArmourClassValues(), *world.sharedSpawnScratch);
    };
    phases.updateOneStrategicObject = [&] {
        demand(bool(world.areaUpdate), "Strategic scan requires the current area services");
        return side.updateOneStrategicObject(world.areaUpdate(side));
    };
    phases.chooseStrategy = [&] {
        demand(bool(world.areaUpdate), "Strategy selection requires the current area world");
        const auto area = world.areaUpdate(side);
        side.chooseStrategy({world.strategies, world.state.publishedTimer, world.sharedUniform, &area});
    };
    phases.modifyTemperatures = [&] {
        demand(bool(world.areaUpdate), "Strategy modifiers require the current area world");
        side.modifyTemperatures(world.areaUpdate(side));
    };
    phases.updateBotPositions = [&] { originalAiUpdateBotPositions(side, world); };
    phases.updateDistribution = [&] { originalAiUpdateResourceDistribution(side, world); };
    phases.distributeResources = [&] { originalAiDistributeStrategicResources(side, world); };
    phases.currentStrategyDefenceWeight = [&] { return side.map().friendlyStates()[23]; };
    phases.distributeDefence = [&] { originalAiDistributeDefence(side, world); };
    phases.distributeAttack = [&] { originalAiDistributeAttack(side, world); };
    phases.distributeArtillery = [] {}; // SAI::distributeArtillery at 0x626254 is a single blr.
    phases.distributeWithoutAttack = [&] { originalAiDistributeWithNoAreas(side, world); };
    return phases;
}
}

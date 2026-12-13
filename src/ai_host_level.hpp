// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_main_level_commands.hpp"
#include "ai_strategy.hpp"
#include "ai_strategic_turn.hpp"
#include "ai_strategic_area_registry.hpp"
#include "conquest.hpp"
namespace bf {
// Ordered command consumers shared by Coop startup and server AI. The script
// interpreter supplies file/line and arguments. Other modules can still
// handle commands outside this projection.
struct AiHostInformationServices {
    std::function<uint32_t(void*)> types;
    std::function<double(void*)> security;
    std::function<const AiStrategicInformation*(void*)> unit;
    std::function<AiAreaInformation(void*)> areaInformation;
    std::function<std::optional<uint32_t>(int)> currentEquipment;
    std::function<AiSpawnWorldPosition(void*)> position;
    std::function<float(void*)> basicTemperature,mobileMaxSpeed;
    std::function<void(void*,float)> setTemperature;
};
class AiHostLevel {
    const AiMainConstructionSources& sources_;
    ConquestCatalogBuilder conquest_;
    std::optional<size_t> currentPlacement_;
    AiStrategyRegistry strategies_;
    AiMainLevelCommands commands_;
    AiStrategicAreaRegistry areas_;
    AiMainSettingsView& settings() const;
public:
    AiHostLevel(AiConsoleMainOwner&, const AiMainConstructionSources&);
    AiHostLevel(const AiHostLevel&) = delete;
    AiStartupCommandResult dispatch(const AiStartupCommand&);
    AiStrategicTurnWorld turnWorld(const AiMainGlobals&, const ConquestState&,
        const AiHostInformationServices&) const;
    const ConquestCatalog& conquestCatalog() const { return conquest_.catalog(); }
    AiStrategicAreaRegistry& strategicAreas() { return areas_; }
    const AiMainLevelCommands& mainCommands() const { return commands_; }
};
}

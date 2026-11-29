// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_main_level_commands.hpp"
#include "ai_strategic_side.hpp"
#include "ai_strategic_map.hpp"
#include <locale>
#include <sstream>
namespace bf {
namespace {
// Native admission of script literals. The original wrappers operate on
// already-typed int/bool arguments, separate from the engine's parser.
int32_t integerLiteral(const std::string& text) {
    std::istringstream input(text);
    input.imbue(std::locale::classic());
    int32_t value;
    demand(bool(input >> value) && input.eof(), "Expected a signed integer literal for AI Main");
    return value;
}
}
AiStartupCommandResult AiStrategicTurnSettings::dispatch(const AiStartupCommand& command) {
    const auto name = canonical(command.name);
    if (name != "aisettings.setbotskill" && name != "aisettings.setsaiupdatefrequency" &&
        name != "aisettings.setrespawnallowed") return {};
    try {
        demand(command.args.size() == 1, "AI setting requires one setter argument");
        const auto& text = command.args.front();
        if (name == "aisettings.setrespawnallowed") {
            demand(text == "0" || text == "1", "Unsupported respawn setting literal");
            respawnAllowed = uint8_t(text == "1");
        } else {
            std::istringstream input(text);
            input.imbue(std::locale::classic());
            float value;
            demand(bool(input >> value) && input.eof(), "Unsupported AI settings float literal");
            (name == "aisettings.setbotskill" ? botSkill : updateFrequency) = value;
        }
        return {AiStartupCommandStatus::Applied, {}};
    } catch (const std::exception& error) {
        return {AiStartupCommandStatus::Rejected, error.what()};
    }
}
AiMainConstruction& AiMainLevelCommands::currentMain() const {
    auto* main = console_.activeMain();
    demand(main, "AI console command reached an absent published Main");
    return *main;
}
AiStartupCommandResult AiMainLevelCommands::dispatch(const AiStartupCommand& command) {
    const auto name = canonical(command.name);
    const auto count = command.args.size();
    try {
        if (name == "ai.init") {
            if (count == 1) {
                originalAiConsoleInitCommand({integerLiteral(command.args[0])}, init_.hasValue,
                    [this] { return &console_; }, sources_);
            }
        } else if (name == "ai.createsai") {
            if (count == 0) {
                create_.hasValue = 0;
                currentMain().createStrategicSides();
            }
        } else if (name == "ai.saimapxdimension" || name == "ai.saimapydimension") {
            const bool xAxis = name == "ai.saimapxdimension";
            auto& result = xAxis ? x_ : y_;
            if (count == 0) {
                result.hasValue = 1;
                const auto& main = currentMain();
                result.integer = xAxis ? main.strategicMapWidth() : main.strategicMapHeight();
            } else if (count == 1) {
                const auto value = integerLiteral(command.args[0]);
                result.hasValue = 0;
                currentMain().setStrategicMapDimension(xAxis, value);
            }
        } else if (name == "ai.addsaistrategy") {
            if (count == 2) {
                const auto team = integerLiteral(command.args[0]);
                const std::string strategyName = command.args[1];
                addStrategy_.hasValue = 0;
                if (console_.activeMain()) {
                    auto* side = currentMain().strategicSide(unsigned(team));
                    if (side) {
                        demand(bool(strategies_), "Strategic command requires the published strategy manager");
                        const auto* manager = strategies_();
                        demand(manager, "Strategic command reached an absent strategy manager");
                        if (auto strategy = manager->strategy(strategyName))
                            side->strategies().add(std::move(strategy));
                    }
                }
            }
        } else if (name == "aistrategy.thresholdspeed") {
            if (count == 0) {
                threshold_.hasValue = 1;
                auto* main = console_.activeMain();
                auto* first = main ? main->strategicSide(1) : nullptr;
                threshold_.floating = first ? first->map().fastThreshold() : std::optional<float>{-1.f};
                demand(threshold_.floating.has_value(), "Strategic map fast threshold has not been initialized");
            } else if (count == 1) {
                std::istringstream input(command.args.front());
                input.imbue(std::locale::classic());
                float value;
                demand(bool(input >> value) && input.eof(), "Expected a fast-threshold float literal");
                threshold_.hasValue = 0;
                if (console_.activeMain()) {
                    auto* first = currentMain().strategicSide(1);
                    auto* second = currentMain().strategicSide(2);
                    if (first && second) {
                        first->map().setFastThreshold(value);
                        second->map().setFastThreshold(value);
                    }
                }
            }
        } else if (name == "ai.saienable") {
            if (count == 0) {
                enabled_.hasValue = 1;
                enabled_.boolean = currentMain().actionState().strategicEnabled;
            } else if (count == 1) {
                const auto& text = command.args.front();
                demand(text == "0" || text == "1", "Unverified AI console Boolean literal");
                enabled_.hasValue = 0;
                currentMain().actionState().strategicEnabled = uint8_t(text == "1");
            }
        } else {
            return originalAiBotScheduleCommand(command, sources_.bots);
        }
        return {AiStartupCommandStatus::Applied, {}};
    } catch (const std::exception& error) {
        return {AiStartupCommandStatus::Rejected, error.what()};
    }
}
}

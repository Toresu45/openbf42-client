// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_main_level_commands.hpp"
#include <locale>
#include <sstream>
namespace bf {
namespace {
enum class Field { Ticks, Priority, Planned, Unplanned, Interleave, Sensing, System };
struct Setter { const char* name; Field field; size_t count; };
constexpr Setter setters[] = {
    {"aibotmanager.setlodlevelticks", Field::Ticks, 3},
    {"aibotmanager.setlodlevelpriority", Field::Priority, 3},
    {"aibotmanager.setplanneddecisionmakingthreshold", Field::Planned, 3},
    {"aibotmanager.setunplanneddecisionmakingthreshold", Field::Unplanned, 3},
    {"aibotmanager.setdecisionmakinginterleave", Field::Interleave, 2},
    {"aibotmanager.setsensingquotient", Field::Sensing, 2},
    {"aibotmanager.setsystemquotient", Field::System, 3}
};
template<class T> T literal(const std::string& text) {
    std::istringstream input(text);
    input.imbue(std::locale::classic());
    T value{};
    demand(bool(input >> value) && input.eof(), "Unsupported BotManager numeric literal");
    return value;
}
}
AiStartupCommandResult originalAiBotScheduleSettings(const AiStartupCommand& command, const std::function<AiBotScheduleConfig&()>& settings) {
    const auto name = canonical(command.name);
    for (const auto& setter : setters) {
        if (name != setter.name) continue;
        if (command.args.size() != setter.count) return {AiStartupCommandStatus::Applied, {}};
        try {
            std::array<double,3> thresholds{};
            std::array<uint32_t,3> words{};
            const bool threshold = setter.field == Field::Planned || setter.field == Field::Unplanned;
            for (size_t i = 0; i < setter.count; ++i) {
                if (threshold) {
                    const double value = literal<double>(command.args[i]);
                    thresholds[i] = value < 0. ? -value : value;
                } else words[i] = literal<uint32_t>(command.args[i]);
            }
            auto& cfg = settings();
            switch (setter.field) {
            case Field::Ticks: cfg.lodTicks = words; break;
            case Field::Priority: cfg.lodPriority = words; break;
            case Field::Planned: cfg.plannedThreshold = thresholds; break;
            case Field::Unplanned: cfg.unplannedThreshold = thresholds; break;
            case Field::Interleave: cfg.plannedInterleave = words[0]; cfg.unplannedInterleave = words[1]; break;
            case Field::Sensing: cfg.setSensingQuotient(words[0], words[1]); break;
            case Field::System: cfg.setSystemQuotient(words[0], words[1], words[2]); break;
            }
            return {AiStartupCommandStatus::Applied, {}};
        } catch (const std::exception& error) {
            return {AiStartupCommandStatus::Rejected, error.what()};
        }
    }
    return {};
}
AiStartupCommandResult originalAiBotScheduleCommand(const AiStartupCommand& command,const AiBotManagerGlobals* globals){
    return originalAiBotScheduleSettings(command,[globals]() -> AiBotScheduleConfig& {
        demand(globals && globals->modifier && globals->modifier->owner,"BotManager command reached an absent modifier interface");
        return globals->modifier->owner->runtime().config;
    });
}

}

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "original_console_float.hpp"
#include <cmath>
#include <sstream>
#include <stdexcept>

namespace bf {
// Template constructor 168568 initializes +178. ConsoleClass setEntryRadius
// parses one float, then 18b13c assigns it without clamping.
inline constexpr float originalEntryRadiusDefault=3.f;
inline float originalEntryRadiusArgument(const std::string& argument){
    std::istringstream input(argument);float radius;
    if(!readOriginalConsoleFloat(input,radius)||!std::isfinite(radius))
        throw std::runtime_error("EntryPoint radius requires a defined finite float");
    return radius;
}
}

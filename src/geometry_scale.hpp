// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "console_reused_float.hpp"
#include <simd/simd.h>
namespace bf {
// GeometryTemplate.scale's ConsoleClass201 converter0x3192d4 reuses ONE
// float local across float/char/float/char/float extraction, storing after
// each float read. Original istream0x802060 preserves it when its sentry
// fails at EOF. This differs from the Object position/rotation converter.
inline simd::float3 originalGeometryScale(const std::string& argument,const char* property) {
    const auto result=originalConsoleReusedFloatComponents<3>(argument,property);
    return {result[0],result[1],result[2]};
}
inline simd::float3 originalGeometryTemplateScale(const std::string& argument) {
    return originalGeometryScale(argument,"GeometryTemplate.scale");
}
}

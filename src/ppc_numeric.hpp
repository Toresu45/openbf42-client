// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <limits>
namespace bf {
// Low signed word of PowerPC fctiwz, including invalid-operation results.
// Power ISA Book I, Floating Convert To Integer Word with round toward Zero.
inline int32_t originalPpcFctiwz(double value){
    constexpr auto minimum=std::numeric_limits<int32_t>::min();
    constexpr auto maximum=std::numeric_limits<int32_t>::max();
    if(!(value>double(minimum)))return minimum; // Also the defined NaN result.
    if(value>=2147483648.)return maximum;
    return int32_t(value);
}
}

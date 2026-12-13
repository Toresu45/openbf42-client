// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <optional>

namespace bf {
// PPC adds modulo 2^32. An unwritten word plus any constant can still
// represent every word; only a later absolute store can establish its value.
inline void addSpottedCounter(std::optional<int32_t>& value,int32_t increment){
    if(!value)return;
    const uint32_t sum=uint32_t(*value)+uint32_t(increment);
    *value=int32_t(int64_t(sum)-(sum>INT32_MAX?int64_t(1)<<32:0));
}
}

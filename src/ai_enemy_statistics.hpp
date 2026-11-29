// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstdint>
namespace bf {
// Original EnemyStatistics object. count is a signed word converted to float
// by sample; sampling does not increment it. No finite/zero-denominator policy
// is added. Callers must provide all six actual inputs to this full component.
struct AiEnemyStatistics {
    float weight=1;
    std::array<float,6> values{},counts{};
    int32_t count=0;
    void sample(const std::array<float,6>&,const std::array<int32_t,6>&);
    void add(const AiEnemyStatistics&);
    void clear(); // preserves weight
};
}

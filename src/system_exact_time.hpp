// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_main_clock.hpp"
namespace bf {
// Original System clock globals are separate from IAITimer/game time. Native
// startup owns one shared instance and invokes reset at the recovered phases.
class SystemExactTime {
    uint64_t origin_=0,frequency_=0; // Original zero-fill globals.
    AiPerformanceCounter performance_;
public:
    explicit SystemExactTime(AiPerformanceCounter);
    // Counter store precedes frequency query/store; no implicit ctor reset.
    void resetExactTime();
    // Signed 64-bit conversions after wrapping subtraction. Original division
    // by zero is preserved; no invented zero/frequency/clamping policy.
    double getExactTime()const;
    uint64_t origin()const{return origin_;}
    uint64_t frequency()const{return frequency_;}
};
}

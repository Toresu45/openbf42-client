// SPDX-License-Identifier: GPL-3.0-or-later
#include "system_exact_time.hpp"
#include "binary.hpp"
#include <cstring>
namespace bf {namespace {
double signedCounterValue(uint64_t bits){
    // 0x7a484c constructs IEEE bits itself, including ties-to-even rounding.
    // A hardware int64 conversion could instead follow a changed FP mode.
    const uint64_t sign=bits>>63,magnitude=sign?uint64_t(0)-bits:bits;
    if(!magnitude)return 0;
    unsigned exponent=63-unsigned(__builtin_clzll(magnitude));
    uint64_t significand;
    if(exponent<=52)significand=magnitude<<(52-exponent);
    else{
        const unsigned shift=exponent-52;
        significand=magnitude>>shift;
        const uint64_t remainder=magnitude&((uint64_t(1)<<shift)-1),half=uint64_t(1)<<(shift-1);
        if(remainder>half||(remainder==half&&(significand&1)))++significand;
        if(significand==(uint64_t(1)<<53)){significand>>=1;++exponent;}
    }
    const uint64_t encoded=(sign<<63)|(uint64_t(exponent+1023)<<52)|(significand&((uint64_t(1)<<52)-1));
    double value;static_assert(sizeof(value)==sizeof(encoded));
    std::memcpy(&value,&encoded,sizeof(value));return value;
}
}
SystemExactTime::SystemExactTime(AiPerformanceCounter performance):performance_(std::move(performance)){}
void SystemExactTime::resetExactTime(){
    demand(bool(performance_.counter),"System exact-time reset requires actual hardware counter provider");
    origin_=performance_.counter();
    demand(bool(performance_.frequency),"System exact-time reset requires actual hardware frequency provider after origin store");
    frequency_=performance_.frequency();
}
double SystemExactTime::getExactTime()const{
    demand(bool(performance_.counter),"System exact time requires actual hardware counter provider");
    const auto now=performance_.counter();
    const double frequency=signedCounterValue(frequency_);
    const double elapsed=signedCounterValue(now-origin_);
    return elapsed/frequency;
}
}

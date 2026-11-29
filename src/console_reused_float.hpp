// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "original_console_float.hpp"
#include <array>
#include <cmath>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
namespace bf {
// Vec2 operator0x822ba0 and GeometryTemplate.scale converter0x3192d4
// and the BundleTemplate child-rotation converter at 0x183d28 reuse one
// float across the component reads. Object placement uses separate locals.
template<size_t N>std::array<float,N> originalConsoleReusedFloatComponents(
    const std::string& argument,const std::string& property) {
    static_assert(N>0);
    std::istringstream input(argument);input.imbue(std::locale::classic());
    float component;
    if(!readOriginalConsoleFloat(input,component)||!std::isfinite(component))
        throw std::runtime_error("Unestablished "+property+" first component: "+argument);
    std::array<float,N> result;result[0]=component;
    for(size_t axis=1;axis<N;++axis){
        char separator;
        // num_get<float> at 0x80270c skips the destination store on
        // failbit. Subsequent formatted reads on the failed stream make no
        // writes either. The preceding successfully read axis remains here.
        if(input>>separator){
            float next;
            if(readOriginalConsoleFloat(input,next)){
                if(!std::isfinite(next))throw std::runtime_error("Non-finite "+property+" component: "+argument);
                component=next;
            }
        }
        result[axis]=component;
    }
    return result; // These original converters do not validate trailing text.
}
}

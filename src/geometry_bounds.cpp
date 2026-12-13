// SPDX-License-Identifier: GPL-3.0-or-later
#include "geometry_bounds.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
float GeometryBounds::originRadius() const {
    float largest=0;
    // Original corner order at 0x855208; this is distance from the local
    // ORIGIN, not a half-diagonal or distance from the box center.
    for(unsigned i=0;i<8;++i) {
        float x=(i&4)?maximum.x:minimum.x,y=(i&2)?maximum.y:minimum.y,z=(i&1)?maximum.z:minimum.z;
        float yy=y*y,d2=std::fma(z,z,std::fma(x,x,yy));
        // calcRadius 0x834ed0..0x834ed8 skips unordered corners.
        if(d2>largest)largest=d2;
    }
    return static_cast<float>(std::sqrt(static_cast<double>(largest)));
}
}

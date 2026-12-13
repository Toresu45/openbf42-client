// SPDX-License-Identifier: GPL-3.0-or-later
#include "soldier_contact.hpp"
#include <cmath>
#include <stdexcept>
namespace bf {
namespace {
void finite(float x) {if(!std::isfinite(x))throw std::invalid_argument("Non-finite contact input");}
void finite(simd::float3 v) {finite(v.x);finite(v.y);finite(v.z);}
void rate(float fps) {finite(fps);if(fps<=0)throw std::invalid_argument("Contact simulation rate must be positive");}
// Preserve the PPC single-precision multiply/add order, including fused operations.
float originalDot(simd::float3 a,simd::float3 b) {
    float y=a.y*b.y;float xy=std::fma(a.x,b.x,y);return std::fma(a.z,b.z,xy);
}
bool limit(simd::float3& v,float maximum) {
    const float squared=originalDot(v,v);
    // Original constant at 0x008eff4c, compared to squared magnitude.
    if(squared>maximum*maximum&&squared>1.0000001111620804e-6f) {
        v*=std::abs(maximum)/std::sqrt(squared);return true;
    }
    return false;
}
}
float contactMaterialAverage(float a,float b) {
    finite(a);finite(b);return (a+b)*0.5f; // impulseOn, 0x3ae80..0x3ae94
}
ContactLimits soldierContactLimits(float y,float friction,float fps) {
    finite(y);finite(friction);rate(fps);
    // Do not normalize or clamp y: the original uses the stored contact normal.
    // 0x3d958..0x3d9ac; constants 0x8eff94, 0x8effa0, 0x8effa4.
    const float yy=y*y;
    float a=(9.819999694824219f*(7.199999809265137f*friction))/fps;
    float b=(9.819999694824219f*(4.800000190734863f*friction))/fps;
    a*=y;b*=y;a*=yy;b*=yy;a*=yy;b*=yy;
    return {a,b};
}
simd::float3 soldierContactSlip(simd::float3 velocity,simd::float3 surface,
    simd::float3 normal,float gravity,float fps) {
    finite(velocity);finite(surface);finite(normal);finite(gravity);rate(fps);
    // 0x3da00..0x3db34: relative velocity, one gravity increment,
    // then remove projection onto the (not necessarily unit) contact normal.
    simd::float3 relative=velocity-surface;
    relative.y+=gravity/fps;
    const float nn=originalDot(normal,normal);
    const simd::float3 projection=nn==0?simd::float3{0,0,0}:normal*(originalDot(relative,normal)/nn);
    return relative-projection;
}
ContactCorrection limitSoldierContact(simd::float3 correction,ContactLimits limits,bool sticking) {
    finite(correction);finite(limits.sticking);finite(limits.sliding);
    // 0x3e258..0x3e458: bit 0x80 remembers sticking across contacts.
    if(sticking) {
        if(limit(correction,limits.sticking)) {
            sticking=false;limit(correction,limits.sliding);
        }
    } else if(!limit(correction,limits.sliding))sticking=true;
    return {correction,sticking};
}
}

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <simd/simd.h>
#include <cmath>
namespace bf {
// Preserve the game's left-handed x-right, y-up, z-forward coordinates.
inline simd::float3 cameraRight(simd::float3 forward) {
    return simd::normalize(simd::cross(simd::float3{0,1,0},forward));
}
inline simd::float4x4 viewMatrix(simd::float3 eye,simd::float3 target) {
    using namespace simd;
    float3 z=normalize(target-eye),x=cameraRight(z),y=cross(z,x);
    return float4x4{float4{x.x,y.x,z.x,0},float4{x.y,y.y,z.y,0},float4{x.z,y.z,z.z,0},
        float4{-dot(x,eye),-dot(y,eye),-dot(z,eye),1}};
}
inline simd::float4x4 projectionMatrix(float aspect,float fieldOfView=0.65f,float n=0.05f,float f=30000) {
    using namespace simd;
    float y=1/std::tan(fieldOfView/2);
    return float4x4{float4{y/aspect,0,0,0},float4{0,y,0,0},float4{0,0,f/(f-n),1},float4{0,0,-n*f/(f-n),0}};
}
// Native Metal depth storage only: preserve the same finite view volume and
// x/y projection, but map near->1 and far->0 for Depth32Float. Construct the
// small coefficients directly; subtracting an already-rounded forward depth
// from 1 would retain the distant-depth precision loss this avoids.
inline simd::float4x4 metalReversedProjectionMatrix(float aspect,float fieldOfView=0.65f,float n=0.05f,float f=30000) {
    auto result=projectionMatrix(aspect,fieldOfView,n,f);
    result.columns[2].z=n/(n-f);
    result.columns[3].z=n*f/(f-n);
    return result;
}
inline constexpr float metalDepthClearValue=0;
// Retail RenderView::setAspect0x24ac18 asks Setup::getAllowedAspect
// 0x5e3ec8 for every value other than 0.75. That Mac implementation returns
// the same 0.75 constant, so the stored ratio is always height/width=3/4.
inline constexpr float originalAllowedRenderAspect(float) {return .75f;}
// Original 4:3 projection for reference/centered-viewport checks. Do not apply
// this to just the cockpit on a wider viewport: it would stretch the shroud
// relative to its gun and the world, corrupting their shared depth test.
inline simd::float4x4 originalCockpitProjectionMatrix(float fieldOfView=.65f,float n=.05f,float f=30000) {
    auto result=projectionMatrix(1,fieldOfView,n,f);
    result.columns[0].x*=originalAllowedRenderAspect(1);
    return result;
}
// Native widescreen policy requested for enclosed tank/APC cockpits. Keep
// world and cockpit on ONE proportional projection, and cover only the extra
// horizontal area outside the original centered 4:3 canvas. Not retail code.
inline float cockpitSideShroudWidth(float width,float height) {
    if(!std::isfinite(width)||!std::isfinite(height)||width<=0||height<=0)return 0;
    const float extra=width-height/originalAllowedRenderAspect(1);
    return extra>0?extra*.5f:0;
}
inline constexpr float mapOverviewYaw=3.14159265358979323846f;
}

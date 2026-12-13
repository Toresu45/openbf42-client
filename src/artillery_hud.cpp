// SPDX-License-Identifier: GPL-3.0-or-later
#include "artillery_hud.hpp"
#pragma STDC FP_CONTRACT OFF
namespace bf {
using V3=simd::float3;
namespace {
constexpr float pi=3.1415927410125732421875f,halfPi=1.57079637050628662109375f;
float dot(V3 a,V3 b){return std::fma(a.z,b.z,std::fma(a.x,b.x,a.y*b.y));}
float angle(float cosine,float side){
    float a=float(std::acos(double(std::clamp(cosine,-1.f,1.f))))-halfPi;
    if(side<0)a=std::fma(pi,a>0?1.f:a<0?-1.f:0.f,-a);
    return a;
}
V3 horizontal(V3 v){v.y=0;const float square=dot(v,v),epsilon=1.1920928955078125e-7f;
    if(std::abs(square-1)<epsilon)return v;if(std::abs(square)<epsilon)return {0,0,0};
    const float inverse=1.f/float(std::sqrt(double(square)));return v*inverse;}
float& value(std::map<std::string,float>& v,const char* name){const auto key=std::string("DirectionBar/")+name;auto i=v.find(key);demand(i!=v.end(),("Missing authored artillery binding "+key).c_str());return i->second;}
}
float originalArtilleryMapAngle(V3 a,V3 b){
    const float z=std::abs(a.z-b.z),x=std::abs(a.x-b.x);float angle=0;
    if(z!=0){const bool odd=(b.x<a.x&&a.z<b.z)||(a.x<b.x&&b.z<a.z);angle=float(std::atan(double(odd?z/x:x/z)));}
    if(b.x<a.x&&b.z>a.z)return angle;
    if(b.x>a.x&&b.z>a.z)return angle+halfPi;
    if(b.x>a.x&&b.z<a.z)return angle+pi;
    return angle+4.7123889923095703125f;
}
void updateArtilleryDirectionHud(std::map<std::string,float>& values,const std::optional<ArtilleryHudInput>& input){
    values["DirectionBar/ShowDirectionBar"]=input.has_value();if(!input)return;
    const auto& in=*input;const auto cameraBasis=originalMatrixMultiply(originalRigidInverse(in.controlled),in.camera);
    const auto basis=originalMatrixMultiply(in.weapon,cameraBasis);
    const V3 forward=in.weapon.columns[2].xyz,up=in.weapon.columns[1].xyz;
    float pitch=angle(dot(in.root.columns[1].xyz,up),dot(in.root.columns[1].xyz,forward));
    float yaw=angle(dot(basis.columns[0].xyz,forward),dot(basis.columns[2].xyz,forward));
    pitch*=57.2957763671875f;yaw*=57.2957763671875f;
    if(in.rotate>0)yaw=yaw>0?yaw-in.rotate:yaw+in.rotate;
    pitch+=256;yaw+=256;
    const float lowY=in.yMin+256,highY=in.yMax+256,scaleY=256/(highY-lowY);
    const float lowX=-in.xScale+256,highX=in.xScale+256,scaleX=256/(highX-lowX);
    value(values,"DirectionBarX")=scaleX*(yaw-lowX);
    value(values,"DirectionBarY")=scaleY*(pitch-lowY);
    value(values,"DirectionBarYNormal")=scaleY*in.yScaleBelow;
    if(!in.marker)return; // Original leaves the last angles untouched.
    const auto& marker=*in.marker;
    const V3 delta=horizontal(marker.target-in.weapon.columns[3].xyz);
    const V3 flatForward=horizontal(forward),flatRight=horizontal(in.weapon.columns[0].xyz);
    float a=-float(std::acos(double(std::clamp(dot(flatForward,delta),-1.f,1.f))));
    if(dot(flatRight,delta)>0)a=-a;
    value(values,"ArtPosAngle")=a;
    value(values,"ArtDofAngle")=-originalArtilleryMapAngle(marker.world.columns[3].xyz,in.controlled.columns[3].xyz);
}
void rememberArtilleryDirectionHud(std::map<std::string,float>& values){
    value(values,"OldDirectionBarX")=value(values,"DirectionBarX");value(values,"OldDirectionBarY")=value(values,"DirectionBarY");
}
void bindArtilleryCameraHud(SpawnMenuView& view,int timer,const std::string& scout,const std::string& name){
    view.numbers["Camera/CameraTimer"]=float(timer);view.strings["Camera/CameraTimerText"]=scout+" "+name+": ";
}
std::vector<ArtilleryMapMarker> artilleryMapMarkers(const std::vector<ScoutCamera>& cameras,int team,uint64_t selected){
    std::vector<ArtilleryMapMarker> out;for(const auto& camera:cameras)if(camera.team==team&&camera.remainingSeconds>0)
        out.push_back({camera.identity,camera.placement.world.columns[3].xyz,camera.placement.world.columns[2].xyz,camera.identity==selected});
    return out;
}
}

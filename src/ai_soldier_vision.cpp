// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_soldier_vision.hpp"
#include "ai_goto_waypoint.hpp"
#include "soldier_preview.hpp"
#include "soldier_skeleton_collision.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
float dot(V3 a,V3 b){return std::fma(a.z,b.z,std::fma(a.x,b.x,a.y*b.y));}
simd::float4 transformedPlane(simd::float4 p,const M4& m){
    // BasePlane3::transform0x845bcc: transform a point -normal*d, then
    // recompute d. No inverse-transpose or normalization substitution.
    const V3 normal=originalTransformDirection(m,p.xyz);
    const V3 point=originalTransformPoint(m,(-p.xyz)*p.w);
    return {normal.x,normal.y,normal.z,-dot(normal,point)};
}
const SkeletalPose* skeleton(SoldierPreview& actor,uint32_t types){
    if(!(types&0x00400000u)||actor.state().object.templateClass!=0x9493)return nullptr;
    const auto* geometry=actor.projectileGeometry();return geometry?&geometry->skeleton():nullptr;
}
void sample(SoldierPreview& actor,const SkeletalPose& pose,uint32_t index,AiSoldierSensePoint& result){
    demand(index<pose.world.size(),"Native guard: absent retained collision bone transform");
    result.local=pose.world[index].columns[3].xyz;
    result.world=originalTransformPoint(actor.state().object.worldTransform(),result.local);result.index=index;
}
}
bool AiVisionFrustum::containsSphere(V3 p,float radius)const{
    for(const auto& plane:planes){const float distance=plane.w+dot(plane.xyz,p);if(distance>radius)return false;}return true;
}
namespace {
AiVisionFrustum senseFrustum(float angle,float near,float far,const M4& camera){
    demand(std::isfinite(near)&&std::isfinite(far),"Native vision guard: nonfinite actual view distance");
    // All six original sense angles are inside setupFrustum's clamp limits.
    const float half=.5f*angle;
    const float sine=float(std::sin(double(half))),cosine=float(std::cos(double(half)));
    const float zero=0;
    std::array<simd::float4,6> local{{{-cosine,zero,-sine,-0.f},{cosine,zero,-sine,-0.f},
        {zero,cosine,-sine,-0.f},{zero,-cosine,-sine,-0.f},{zero,zero,-1,near},{zero,zero,1,-far}}};
    AiVisionFrustum out;out.localPlanes=local;out.transformation=camera;for(unsigned i=0;i<6;++i)out.planes[i]=transformedPlane(local[i],camera);return out;
}
constexpr float senseAngles[2][3]={{0x1.becde6p+0f,0x1.0c1524p+0f,0x1.0c1524p-1f},
    {0x1.4f1a6cp+0f,0x1.921fb6p-1f,0x1.0c1524p-2f}};
V3 normalizedFrustumAxis(V3 v){
    // BaseVector3::normalize0x7fd444, including its unordered branches.
    const float square=dot(v,v);
    if(!(std::fabs(square-1.f)>=0x1p-23f))return v;
    if(!(std::fabs(square)>=0x1p-23f))return {0,0,0};
    const float reciprocal=1.f/float(std::sqrt(double(square)));
    return v*reciprocal;
}
V3 frustumCross(V3 a,V3 b){
    return {std::fma(a.y,b.z,-(a.z*b.y)),std::fma(a.z,b.x,-(a.x*b.z)),std::fma(a.x,b.y,-(a.y*b.x))};
}
}
AiGridFrustum originalAiRunwayFrustum(M4 aircraft,V3 extents){
    V3 forward=aircraft.columns[2].xyz,right=aircraft.columns[0].xyz,up=aircraft.columns[1].xyz;
    forward.y=0;
    // The original skips remaining crosses on a failed normalize, retaining
    // all columns it has already written.
    auto normalize=[](V3& axis){
        axis=normalizedFrustumAxis(axis);
        return axis.x!=0||axis.y!=0||axis.z!=0;
    };
    if(normalize(forward)&&normalize(right)){
        up=frustumCross(forward,right);
        if(normalize(up)){
            right=frustumCross(up,forward);normalize(right);
            forward=frustumCross(right,up);normalize(forward);
        }
    }
    aircraft.columns[0].xyz=right;aircraft.columns[1].xyz=up;aircraft.columns[2].xyz=forward;
    const float halfWidth=(1.5f*extents.z)*.5f,halfHeight=(1.3f*extents.y)*.5f;
    const float near=-.6f*extents.x,far=12.f*extents.x;
    AiGridFrustum out;
    auto& f=out.frustum;f.transformation=aircraft;
    f.localPlanes={{{-1,0,0,-halfWidth},{1,0,0,-halfWidth},{0,1,0,-halfHeight},
        {0,-1,0,-halfHeight},{0,0,-1,-near},{0,0,1,-far}}};
    for(size_t i=0;i<f.planes.size();++i)f.planes[i]=transformedPlane(f.localPlanes[i],aircraft);
    // calculatePoints takes the signed near coordinate, even though the
    // near plane contains its NEGATIVE in d.
    const auto first=originalTransformPoint(aircraft,V3{halfWidth,halfHeight,near});
    out.low=out.high={first.x,first.z};
    for(float z:{near,far})for(float x:{halfWidth,-halfWidth})for(float y:{halfHeight,-halfHeight}){
        const auto p=originalTransformPoint(aircraft,V3{x,y,z});
        out.low={std::min(out.low[0],float(p.x)),std::min(out.low[1],float(p.z))};
        out.high={std::max(out.high[0],float(p.x)),std::max(out.high[1],float(p.z))};
    }
    return out;
}
float originalAiSenseVisionAngle(uint32_t types,unsigned range){
    demand(range<3,"Native sense guard: invalid sense angle index");return senseAngles[bool(types&0x00800000u)][range];
}
AiVisionFrustum originalAiVisionFrustum(uint32_t types,float far,const M4& camera){
    return senseFrustum(senseAngles[bool(types&0x00800000u)][0],.01f,far,camera);
}
AiVisionFrustum originalAiRangedVisionFrustum(uint32_t types,unsigned range,float view,const M4& camera){
    demand(range<3,"Native sense guard: invalid ranged frustum index");
    constexpr float low[3]={0,.5f,.75f},high[3]={.5f,.75f,1};
    const float near=range?view*low[range]:.01f;
    return senseFrustum(senseAngles[bool(types&0x00800000u)][range],near,view*high[range],camera);
}
AiVisionFrustum originalAiFlattenedVisionFrustum(const AiVisionFrustum& input){
    demand(input.transformation.has_value(),"Quad frustum query lacks original transformation/local planes");
    AiVisionFrustum out=input;auto& m=*out.transformation;
    // QuadTreeCuller0x1a98a8 normalizes its supplied up/forward, then
    // rebuilds right and forward with two crosses, without normalizing again.
    const V3 up=normalizedFrustumAxis(V3{0,1,0});
    const V3 right=frustumCross(up,normalizedFrustumAxis(m.columns[2].xyz));
    const V3 forward=frustumCross(right,up);
    m.columns[0].xyz=right;m.columns[1].xyz=up;m.columns[2].xyz=forward;
    for(unsigned i=0;i<6;++i)out.planes[i]=transformedPlane(out.localPlanes[i],m);
    return out;
}
bool originalAiSoldierSensePoint(SoldierPreview& actor,uint32_t types,uint32_t index,AiSoldierSensePoint& out){
    const auto* pose=skeleton(actor,types);if(!pose||index>=pose->bones.size())return false;sample(actor,*pose,index,out);return true;
}
bool originalAiRandomSoldierSensePoint(SoldierPreview& actor,uint32_t types,const std::function<float()>& random,AiSoldierSensePoint& out){
    const auto* pose=skeleton(actor,types);if(!pose)return false;
    demand(bool(random),"Soldier sight sampling requires original shared Rand");
    demand(!pose->bones.empty()&&pose->bones.size()<=INT32_MAX,"Native guard: invalid original collision skeleton size");
    const float countMinusOne=float(int32_t(pose->bones.size())-1);
    const float draw=random();demand(std::isfinite(draw)&&draw>=0&&draw<=1,"Native guard: invalid original uniform draw");
    // PPC fctiwz0x7a4420 truncates nonnegative fma. Lower bound is the
    // zero at8efebc, not the neighboring one constant at8efea8.
    const float choice=std::fma(countMinusOne,draw,0.f);
    const auto index=uint32_t(choice);demand(index<pose->bones.size(),"Native guard: invalid original bone selection");
    sample(actor,*pose,index,out);return true;
}
AiSoldierVisionResult originalAiRecheckSoldierVision(SoldierPreview& actor,uint32_t types,AiSpottedObject& old,
    const AiVisionFrustum& frustum,V3 eye,ObjectNode& observer,const std::function<std::optional<int>()>& targetLod,
    const std::function<ObjectNode*()>& exposedTransport,const AiSoldierVisionServices& services){
    demand((types&0x00400000u)&&actor.state().object.templateClass==0x9493,"Soldier vision requires actual infantry Information");
    demand(bool(targetLod),"Soldier vision lacks original BotManager target-LOD lookup");
    auto& target=actor.state().object;AiSoldierVisionResult result;
    // The radius query precedes the eligibility branch. Soldier bit22 admits
    // a corpse even with IObject bit25 clear; no health/dead-state shortcut.
    const float radius=target.boundingRadius({});
    result.insideFrustum=frustum.containsSphere(target.worldPosition(),radius);
    const auto lod=targetLod(); // queried even when outside frustum
    const bool coarse=lod&&*lod>=1;
    if(!result.insideFrustum)return result;
    demand(bool(exposedTransport)&&bool(services.collideLine),"Soldier vision lacks actual Unit hierarchy/ray providers");
    const std::array<ObjectNode*,3> ignore{{&observer,&target,exposedTransport()}};
    auto visible=[&]{return !services.collideLine(eye,result.point.world,ignore,coarse,.75f,true);};
    if(coarse){
        const int pose=originalAiObjectSoldierPose(true,int(actor.pose()));
        demand(pose>=1&&pose<=3,"Unrecovered original soldier sight pose");
        result.point.local={0,pose==3?-.7f:0.f,0};
        // Coarse pose point adds directly, without object rotation.
        result.point.world=target.worldPosition()+result.point.local;
        result.visible=visible();return result;
    }
    result.point.index=old.pointIndex;
    const bool hadPoint=originalAiSoldierSensePoint(actor,types,old.pointIndex,result.point);
    if(hadPoint&&visible()){result.visible=true;return result;}
    // Return value intentionally ignored by the original. If unavailable,
    // prior local/world outputs survive and still feed the final ray.
    const bool sampled=originalAiRandomSoldierSensePoint(actor,types,services.sharedUniform,result.point);
    demand(hadPoint||sampled,"Unwritten original soldier sight point: neither retained nor random sample available");
    // 0x6fe480..0x6fe488 stores the index before the final ray, including
    // occluded results. Deferring this until the caller receives the result
    // loses the original ordering when that query observes retained memory.
    old.pointIndex=result.point.index;result.writePointIndex=true;
    result.visible=visible();return result;
}
}

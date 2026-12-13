// SPDX-License-Identifier: GPL-3.0-or-later
#include "skeletal_animation.hpp"
#include "collision_transform.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
// Embedded maya::AwVector/AwQuaternion math uses doubles, unlike the
// skeleton's float matrices. Preserve PPC fused operation sites explicitly.
struct D3 {double x,y,z;double& operator[](size_t i){return i==0?x:i==1?y:z;}};
struct Q {double x=0,y=0,z=0,w=1;};
D3 vector(V3 v){return {v.x,v.y,v.z};}
D3 minus(D3 a,D3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
D3 plus(D3 a,D3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
D3 scale(D3 a,double s){return {a.x*s,a.y*s,a.z*s};}
double dot(D3 a,D3 b){return std::fma(a.z,b.z,std::fma(a.x,b.x,a.y*b.y));}
D3 cross(D3 a,D3 b){return {std::fma(a.y,b.z,-(a.z*b.y)),std::fma(a.z,b.x,-(a.x*b.z)),std::fma(a.x,b.y,-(a.y*b.x))};}
D3 normal(D3 a){
    const double n=dot(a,a); // AwVector::normalize0x3bd0ac.
    if(n>1e-20&&std::abs(n-1)>2e-10)a=scale(a,1/std::sqrt(n));return a;
}
bool parallel(D3 a,D3 b){return std::abs(std::abs(dot(normal(a),normal(b)))-1)<=1e-10;}
Q axisAngle(D3 axis,double angle){
    const double n=dot(axis,axis);if(n<=1e-10)return {};
    const double half=angle*.5;Q q;q.w=std::cos(half);double s=std::sin(half);
    if(std::abs(n-1)>1e-10)s/=std::sqrt(n);
    q.x=s*axis.x;q.y=s*axis.y;q.z=s*axis.z;return q;
}
Q between(D3 a,D3 b){
    const double product=std::sqrt(dot(b,b))*std::sqrt(dot(a,a));
    if(std::abs(product)<=9.999999747378752e-6)return {};
    const double cosine=dot(a,b)/product;
    const double angle=std::acos(std::clamp(cosine,-1.,1.));D3 axis=cross(a,b);
    if(cosine<0&&std::sqrt(dot(axis,axis))<9.999999747378752e-6){
        // dominantAxis0x3bd348 chooses the later axis on equal magnitudes.
        unsigned i=std::abs(a.x)>std::abs(a.y)?0:1;
        if(std::abs(a[i])<=std::abs(a.z))i=2;
        const unsigned j=(i+1)%3,k=(i+2)%3;axis[i]=-a[j];axis[j]=a[i];axis[k]=0;
    }
    return axisAngle(axis,angle);
}
D3 rotate(D3 a,Q q){
    // AwVector::rotateBy0x3bd19c: quaternion sandwich, without normalization.
    const double x=std::fma(-q.z,a.y,std::fma(q.w,a.x,q.y*a.z));
    const double y=std::fma(-q.x,a.z,std::fma(q.w,a.y,q.z*a.x));
    const double z=std::fma(-q.y,a.x,std::fma(q.w,a.z,q.x*a.y));
    const double w=-std::fma(-q.z,a.z,std::fma(-q.x,a.x,-(q.y*a.y)));
    return {std::fma(z,q.y,std::fma(-y,q.z,std::fma(w,q.x,x*q.w))),
        std::fma(x,q.z,std::fma(-z,q.x,std::fma(w,q.y,y*q.w))),
        std::fma(y,q.x,std::fma(-x,q.y,std::fma(w,q.z,z*q.w)))};
}
Q multiply(Q a,Q b){
    return {std::fma(-b.z,a.y,std::fma(b.y,a.z,std::fma(b.w,a.x,b.x*a.w))),
        std::fma(-b.x,a.z,std::fma(b.z,a.x,std::fma(b.w,a.y,b.y*a.w))),
        std::fma(-b.y,a.x,std::fma(b.x,a.y,std::fma(b.w,a.z,b.z*a.w))),
        std::fma(b.w,a.w,-std::fma(b.z,a.z,std::fma(b.x,a.x,b.y*a.y)))};
}
M4 matrix(Q q){
    // AwQuaternion::convertToMatrix0x3bcd8c. This has the opposite signs
    // from the BAF quaternion format; do not call skeletonQuaternionMatrix.
    const double xx=q.x*q.x,yy=q.y*q.y,zz=q.z*q.z,s=2/(zz+(yy+(q.w*q.w+xx)));
    const double xy=q.x*q.y,wz=q.w*q.z,xz=q.x*q.z,wy=q.w*q.y,yz=q.y*q.z,wx=q.w*q.x;
    M4 m=matrix_identity_float4x4;
    m.columns[0].xyz={float(std::fma(-s,yy+zz,1.)),float(s*(xy+wz)),float(s*(xz-wy))};
    m.columns[1].xyz={float(s*(xy-wz)),float(std::fma(-s,xx+zz,1.)),float(s*(yz+wx))};
    m.columns[2].xyz={float(s*(xz+wy)),float(s*(yz-wx)),float(std::fma(-s,xx+yy,1.))};return m;
}
M4 shoulderRotation(V3 shoulder,V3 elbow,V3 hand,V3 target){
    // Skeleton always supplies zero pole and twist to maya::solveIK.
    // 0x3bd5ec promotes these positions to doubles before 0x3bd8e4.
    D3 first=minus(vector(elbow),vector(shoulder)),second=minus(vector(hand),vector(elbow));
    const D3 desired=minus(vector(target),vector(shoulder));D3 end=minus(vector(hand),vector(shoulder));
    const double l1=std::sqrt(dot(first,first)),l2=std::sqrt(dot(second,second));
    const double distance=std::sqrt(dot(desired,desired)),distanceSquared=distance*distance;
    const D3 fallback=minus(first,scale(end,dot(first,end)/dot(end,end)));
    const double oldAngle=std::acos(std::clamp(dot(normal(first),normal(second)),-1.,1.));
    double cosine=std::fma(-l1,l1,distanceSquared);cosine=std::fma(-l2,l2,cosine);
    cosine/=(2*l1)*l2;
    const Q bend=axisAngle(cross(first,second),std::acos(std::clamp(cosine,-1.,1.))-oldAngle);
    second=rotate(second,bend);end=plus(first,second);const Q aim=between(end,desired);
    first=rotate(first,aim);if(parallel(first,desired))first=rotate(fallback,aim);
    Q pole;const D3 zero={0,0,0};
    if(!parallel(zero,desired)&&distanceSquared!=0){
        const D3 a=minus(first,scale(desired,dot(first,desired)/distanceSquared));
        const D3 b=minus(zero,scale(desired,dot(zero,desired)/distanceSquared));
        const double aligned=std::abs(1+dot(a,b)/(std::sqrt(dot(a,a))*std::sqrt(dot(b,b))));
        // PPC bge chooses between(a,b) for unordered; with the authored
        // zero pole that helper returns identity. Preserve the branch.
        pole=aligned<1e-5?axisAngle(desired,3.141592653589793):between(a,b);
    }
    return matrix(multiply(multiply(aim,pole),axisAngle(desired,0)));
}
bool normalize(V3& v){
    const float n=std::fma(v.z,v.z,std::fma(v.x,v.x,v.y*v.y));
    if(std::abs(n-1.f)<1.1920928955078125e-7f)return true;
    if(std::abs(n)<1.1920928955078125e-7f){v={0,0,0};return false;}
    const float s=1.f/float(std::sqrt(double(n)));v*=s;return true;
}
V3 cross(V3 a,V3 b){return {std::fma(a.y,b.z,-(a.z*b.y)),std::fma(a.z,b.x,-(a.x*b.z)),std::fma(a.x,b.y,-(a.y*b.x))};}
}
void SkeletalPose::applyIk(size_t bone,V3 position,const M4& orientation){
    demand(bone<bones.size(),"IK end bone outside skeleton");
    demand(simd::all(simd::isfinite(position)),"Nonfinite skeleton IK target");
    for(unsigned i=0;i<4;++i)demand(simd::all(simd::isfinite(orientation.columns[i])),"Nonfinite skeleton IK orientation");
    ikTargets[bone]={position,orientation}; // applyIk0x3bb7c8, updates existing handle.
}
void SkeletalPose::clearAllIk(){ikTargets.clear();} // clearAllIk0x3bb6a4.
void SkeletalPose::applyIkTwoBoneSolver(size_t end,V3 target){
    // The original indexes two preceding entries, not arbitrary parents.
    // Reject malformed/nonconsecutive native data instead of reading outside
    // the array; the installed soldier hand chains satisfy this invariant.
    demand(end>=2&&end<bones.size()&&bones[end].parent==int(end)-1&&bones[end-1].parent==int(end)-2,
        "Unsupported nonconsecutive original IK chain");
    const size_t shoulder=end-2,elbow=end-1;
    world[end]=originalMatrixMultiply(bones[end].local,world[elbow]);
    const V3 pivot=world[shoulder].columns[3].xyz;
    const auto rotation=shoulderRotation(pivot,world[elbow].columns[3].xyz,world[end].columns[3].xyz,target);
    world[shoulder]=originalMatrixMultiply(world[shoulder],rotation);
    world[shoulder].columns[3].xyz=pivot; // 0x3b93ac..9400 preserves shoulder pivot.
    world[elbow].columns[3].xyz=originalTransformPoint(world[shoulder],bones[elbow].local.columns[3].xyz);
    auto& forearm=world[elbow];V3 x=target-forearm.columns[3].xyz,y={0,-1,0};
    forearm.columns[0].xyz=x;forearm.columns[1].xyz=y;
    if(!normalize(x)){forearm.columns[0].xyz=x;return;}forearm.columns[0].xyz=x;
    if(!normalize(y)){forearm.columns[1].xyz=y;return;}forearm.columns[1].xyz=y;
    V3 z=cross(x,y);if(!normalize(z)){forearm.columns[2].xyz=z;return;}forearm.columns[2].xyz=z;
    y=cross(z,x);normalize(y);forearm.columns[1].xyz=y;
    x=cross(y,z);normalize(x);forearm.columns[0].xyz=x;
}
}

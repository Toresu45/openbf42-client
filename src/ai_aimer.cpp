// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_aimer.hpp"
#include "ai_server_vehicle_positions.hpp"
#include "ai_infantry_scout.hpp"
#include <cmath>
#include <limits>
#include <complex>
#include <vector>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
float horizontal(V3 p){const float z=p.z*p.z,x=p.x*p.x;return float(std::sqrt(double(x+z)));}
float trigArgument(float a){if(a>1000.f)return 1000.f;if(a<-1000.f)return -1000.f;return a;}
float sine(float a){return float(std::sin(double(trigArgument(a))));}
float cosine(float a){return float(std::cos(double(trigArgument(a))));}
uint32_t originalUnsigned(float v){
    if(v<0)return 0;
    // PPC bgelr is !LT: unordered takes the UINT_MAX saturation branch.
    if(!(double(v)<4294967296.))return UINT32_MAX;
    return uint32_t(v);
}
}
bool AiAimer::addTargetSample(V3 p,V3 v,double time){
    if(samples_!=0&&!(time>double(float(.001f+lastSampleTime_))))return false;
    position_=p;velocity_=v;sampleTime_=lastSampleTime_=float(time);++samples_;return true;
}
V3 AiAimer::predictedTargetPosition(double time)const{
    const float dt=float(time-double(sampleTime_));V3 out;
    for(unsigned i=0;i<3;++i){const float offset=velocity_[i]*dt;out[i]=position_[i]+offset;}return out;
}
V3 AiAimer::impactPosition(V3 direction,double elapsed)const{
    const float t2=float(elapsed*elapsed);V3 out;const V3 acceleration={0,gravity,0};
    if(drag==0){const float distance=float(double(speed)*elapsed),half=.5f*t2;
        for(unsigned i=0;i<3;++i){const float motion=direction[i]*distance,gravityPart=acceleration[i]*half;out[i]=motion+gravityPart;}
    }else {const float factor=.5f/float(1.f-drag);V3 velocity;
        for(unsigned i=0;i<3;++i)velocity[i]=direction[i]*speed;
        for(unsigned i=0;i<3;++i){const float resist=velocity[i]*drag;const float total=resist+acceleration[i];const float half=total*factor;const float curved=half*t2;const float linear=float(double(velocity[i])*elapsed);out[i]=curved+linear;}
    }return out;
}
namespace {
using Polynomial=std::vector<float>;
Polynomial multiply(const Polynomial& a,const Polynomial& b){
    Polynomial out(a.size()+b.size()-1,0.f);
    // ref2::Polynom multiplication visits left coefficients first, with fmadds.
    for(size_t i=0;i<a.size();++i)for(size_t j=0;j<b.size();++j)out[i+j]=std::fma(a[i],b[j],out[i+j]);
    return out;
}
float signedPower(float a,float b){return a<0?-float(std::pow(double(-a),double(b))):float(std::pow(double(a),double(b)));}
std::complex<float> signedPower(std::complex<float> a,float b){return a.real()<0?-std::pow(-a,b):std::pow(a,b);}
std::vector<float> originalStationaryRoots(Polynomial a){
    while(a.size()>1&&a.back()==0)a.pop_back();std::vector<float> roots;
    if(a.size()==2)roots.push_back(-a[0]/a[1]);
    else if(a.size()==3){
        const float discriminant=std::fma(a[1],a[1],-(4.f*a[2])*a[0]);
        if(discriminant>=0){const float denominator=2.f*a[2];
            if(discriminant<1.e-5f)roots.push_back(-a[1]/denominator);
            else {const float root=float(std::sqrt(double(discriminant)));roots.push_back((-a[1]-root)/denominator);roots.push_back((-a[1]+root)/denominator);}}
    }else if(a.size()==4){
        const float shift=-a[2]/(3.f*a[3]);const Polynomial change{shift,1.f};
        Polynomial transformed{a[0]};
        for(unsigned n=1;n<4;++n){Polynomial term=change;for(auto& v:term)v*=a[n];
            for(unsigned k=1;k<n;++k)term=multiply(term,change);
            transformed.resize(std::max(transformed.size(),term.size()),0.f);
            for(size_t k=0;k<term.size();++k)transformed[k]+=term[k];}
        const float inverse=1.f/transformed[3];for(auto& v:transformed)v*=inverse;
        const float third=transformed[1]/3.f,half=transformed[0]*.5f;
        const float discriminant=std::fma(half,half,third*(third*third));
        constexpr float exponent=.3333333432674408f;
        if(discriminant>1.e-10f){const float root=float(std::sqrt(double(discriminant)));
            roots.push_back((signedPower(-half+root,exponent)+signedPower(-half-root,exponent))+shift);
        }else {
            // std::sqrt<complex<float>> 8787c8 rounds atan2 before sin/cos.
            // Its negative-axis real residue can change powfix's sign branch;
            // retain that defined Mac arithmetic rather than correcting it.
            std::complex<float> root{};
            if(discriminant!=0){const float angle=.5f*float(std::atan2(0.,double(discriminant)));
                const float radius=float(std::sqrt(double(std::fabs(discriminant))));
                root={radius*float(std::cos(double(angle))),radius*float(std::sin(double(angle)))};}
            const auto u=signedPower(std::complex<float>{-half,0}+root,exponent);
            const auto v=signedPower(std::complex<float>{-half,0}-root,exponent);
            const auto difference=(u-v)/2.f*std::complex<float>{0,float(std::sqrt(3.))};
            const auto center=-(u+v)/2.f;
            roots.push_back((u+v).real()+shift);roots.push_back((center-difference).real()+shift);roots.push_back((center+difference).real()+shift);
        }
    }return roots;
}
float aimerDot(V3 a,V3 b){return std::fma(float(a.z),float(b.z),std::fma(float(a.x),float(b.x),float(a.y*b.y)));}
}
std::vector<float> originalAiAimerStationaryRoots(std::array<float,4> coefficients){
    return originalStationaryRoots(Polynomial(coefficients.begin(),coefficients.end()));
}
bool AiAimer::nearestImpactPoint(V3 direction,V3& output,float& elapsed)const{
    const V3 launch=direction*speed,relative=launch-velocity_;const float inverse=1.f/(1.f-drag);
    V3 acceleration;for(unsigned i=0;i<3;++i){const float friction=launch[i]*drag;
        acceleration[i]=(friction+(i==1?gravity:0.f))*inverse;}
    const Polynomial coefficients{-2.f*aimerDot(position_,relative),
        2.f*(aimerDot(relative,relative)-aimerDot(position_,acceleration)),
        3.f*aimerDot(relative,acceleration),aimerDot(acceleration,acceleration)};
    const auto roots=originalStationaryRoots(coefficients);float best=std::numeric_limits<float>::max();bool found=false;
    for(const float time:roots)if(time>=0){const auto impact=impactPosition(direction,time);
        V3 predicted;for(unsigned i=0;i<3;++i){const float change=velocity_[i]*time;predicted[i]=position_[i]+change;}
        const auto difference=predicted-impact;const float error=aimerDot(difference,difference);
        if(error<best){best=error;elapsed=time;output=impact;found=true;}}
    return found;
}
bool AiAimer::firingDirection(double now,float quality,bool highArc,V3& direction,V3& predicted,float* impactTime){
    predicted=predictedTargetPosition(now);float distance=horizontal(predicted);
    float angle=float(std::atan2(double(predicted.y),double(distance)));
    if(highArc)angle=.5f*float(1.5079644918441772f+angle);
    float step=3.1415927410125732f/std::fma(60.f,quality,5.f);
    const bool withDrag=drag!=0;const uint32_t limit=originalUnsigned(std::fma(8.f,quality,2.f));
    bool crossed=false;int initialDirection=0;unsigned iterations=0,count=0;float impact=0;
    constexpr float lower=-1.539380431175232f,upper=1.539380431175232f;
    while(count<limit){
        const float horizontalSpeed=speed*cosine(angle);float flight=distance/horizontalSpeed;
        if(withDrag)flight=float(1.f-drag)*flight;
        float height;
        const float verticalSpeed=speed*sine(angle);
        if(withDrag){const float t2=flight*flight;const float acceleration=std::fma(drag,verticalSpeed,gravity);
            const float half=.5f*acceleration;const float corrected=half/float(1.f-drag);const float curved=corrected*t2;height=std::fma(verticalSpeed,flight,curved);
        }else {const float gravityTime=gravity*flight;const float curved=flight*gravityTime;const float linear=flight*verticalSpeed;height=std::fma(.5f,curved,linear);}
        impact=float(double(flight)+now);verticalExtreme_=.5f*flight;
        predicted=predictedTargetPosition(double(impact));distance=horizontal(predicted);
        if(!std::isfinite(distance)||!std::isfinite(predicted.y))return false;
        const float error=height-predicted.y;
        // Raw bge is !LT, so unordered joins the downward-angle branch.
        if(!(error<0)){
            if(angle<=lower)return false;
            if(initialDirection==0)initialDirection=-1;else if(initialDirection>0)crossed=true;
            if(crossed)step*=.5f;angle-=step;if(angle<lower)angle=lower;
        }else {
            if(angle>=upper)return false;
            if(initialDirection==0)initialDirection=1;else if(initialDirection<0)crossed=true;
            if(crossed)step*=.5f;angle+=step;if(angle>upper)angle=upper;
        }
        if(++iterations>1024)break;
        count+=unsigned(crossed);
    }
    if(!crossed)return false;
    const float scale=cosine(angle)/distance,z=scale*predicted.z,y=sine(angle),x=scale*predicted.x;
    direction={x,y,z};const float square=std::fma(z,z,std::fma(x,x,y*y));
    if(square<.8999999761581421f)return false;
    if(impactTime)*impactTime=impact;return true;
}
}

namespace bf { namespace {
template<class F,class... A> decltype(auto) aimCall(const F& f,A&&... a){demand(bool(f),"Missing original infantry Aimer provider");return f(std::forward<A>(a)...);}
const AiLiveInformation* aimOwn(const AiAimServices& s){
    demand(s.information,"Aimer requires actual own-side Information world");
    const auto* own=s.information->lookup(aimCall(s.currentHandle));
    if(own)demand(own->object&&(s.station?s.station->owns(*own->object):own->object->templateClass==0x9493),"Aimer equipment generation changed");return own;
}
ObjectNode& aimObject(const AiFireTargetInformation& t){demand(bool(t.real)!=bool(t.known),"Aim target must retain exactly one Real/Known generation");return t.real?*t.real->object:t.known->object();}
V3 aimPosition(const AiFireTargetInformation& t){demand(bool(t.real)!=bool(t.known),"Aim target must retain exactly one Real/Known generation");const auto p=t.real?t.real->position():t.known->position();return {p[0],p[1],p[2]};}
V3 normalizeAim(V3 p){
    const float square=std::fma(float(p.z),float(p.z),std::fma(float(p.x),float(p.x),float(p.y*p.y)));
    constexpr float epsilon=1.1920928955078125e-7f;
    if(!(std::fabs(float(square-1.f))<epsilon)){
        if(!(std::fabs(square)<epsilon)){const float inverse=1.f/float(std::sqrt(double(square)));for(unsigned i=0;i<3;++i)p[i]*=inverse;}
        else p={0,0,0};
    }return p;
}
V3 transformSpotted(const M4& m,V3 p){V3 out;
    for(unsigned i=0;i<3;++i){const float y=m.columns[1][i]*p.y;const float xy=std::fma(float(m.columns[0][i]),float(p.x),y);const float xyz=std::fma(float(m.columns[2][i]),float(p.z),xy);out[i]=m.columns[3][i]+xyz;}return out;
}
float radiusSquared(float radius){const float square=radius*radius;return square<.01f?.01f:square;}
}
bool originalAiHasIndirectLineOfFire(AiAimer& aimer,const AiWeaponTemplate& weapon,V3 from,V3 to,
        const std::array<ObjectNode*,3>& excluded,const AiIndirectLineServices& services){
    aimer.speed=weapon.exitVelocity;
    aimer.drag=weapon.drag;
    aimer.gravity=weapon.gravityModifier*aimCall(services.gravity);
    const V3 relative=to-from;
    aimer.addTargetSample(relative,V3{},float(aimCall(services.time)-double(.1f)));
    aimer.addTargetSample(relative,V3{},aimCall(services.time));
    V3 direction{},predicted{};
    if(!aimer.firingDirection(aimCall(services.time),.5f,true,direction,predicted,nullptr))return false;
    direction=normalizeAim(direction);
    const V3 velocity=direction*weapon.exitVelocity;
    demand(aimer.verticalExtreme().has_value(),"Successful indirect shot lacks original half-flight result");
    const float half=*aimer.verticalExtreme();
    const float gravity=aimCall(services.gravity);
    // Retail deliberately uses environment gravity here, without the weapon's
    // gravity modifier or drag, even though its solver above uses both.
    const V3 launch=aimCall(services.weaponPosition);
    V3 middle;
    for(unsigned axis=0;axis<3;++axis){
        const float linear=velocity[axis]*half;
        const float acceleration=axis==1?gravity:0.f;
        const float gtime=acceleration*half;
        const float square=gtime*half;
        const float curved=square*.5f;
        const float translated=launch[axis]+linear;
        middle[axis]=translated+curved;
    }
    if(aimCall(services.collideLine,from,middle,excluded,false,0.f,true))return false;
    return !aimCall(services.collideLine,middle,to,excluded,false,0.f,true);
}
AiInfantryAimPlan::AiInfantryAimPlan(AiAimServices s,uint32_t h,V3 off,AiFireCondition end,uint64_t controls,
        int behavior,bool unspotted,std::optional<V3> point)
    :AiPlanStatement(behavior),fixedPoint_(point),services_(std::move(s)),controls_(controls),target(h),offset(off),allowUnspotted(unspotted),stop(std::move(end)){
    demand(bool(stop),"Infantry aim requires its original stop condition");
}
AiAimAtPointPlan::AiAimAtPointPlan(AiAimServices s,uint32_t h,V3 point,AiFireCondition end,uint64_t controls,int behavior)
    :AiInfantryAimPlan(std::move(s),h,V3{},std::move(end),controls,behavior,false,point){}
AiAimAtObjectPlan::AiAimAtObjectPlan(AiAimServices s,uint32_t h,V3 off,AiFireCondition end,uint64_t controls,int behavior,bool unspotted)
    :AiInfantryAimPlan(std::move(s),h,off,std::move(end),controls,behavior,unspotted,{}) {
    const auto* current=aimOwn(services());demand(current,"AimAtObject construction requires live current Information");
    if(!aimCall(services().primaryObject,current->handle))(void)aimCall(services().primaryHandle,current->handle);
    const auto* seen=aimCall(services().resolve,target);demand(seen,"AimAtObject construction requires actual target Information");
    (void)aimObject(*seen);
    if(!aimCall(services().primaryObject,target))(void)aimCall(services().primaryHandle,target);
}
bool AiInfantryAimPlan::executeDefault(AiPlanContext&,AiPlanFlow& flow){flow={false,true};return false;}
bool AiInfantryAimPlan::aim(V3& output,const M4& weaponWorld,const AiWeaponTemplate& definition,V3 origin,V3 ownVelocity){
    if(fixedPoint_)(void)aimCall(services_.currentHandle);
    const V3 correction=aimCall(services_.correctAim);
    // The point statement owns a copy of its context variable. It has no
    // target Information or sight lookup in its ballistic sample.
    const auto* targetInfo=fixedPoint_?nullptr:aimCall(services_.resolve,target);
    if(!fixedPoint_&&!targetInfo)return false;
    if(!fixedPoint_)(void)aimCall(services_.currentHandle);
    aimerWorld_=weaponWorld;
    for(unsigned i=0;i<3;++i){const float z=weaponWorld.columns[2][i]*origin.z,y=weaponWorld.columns[1][i]*origin.y,x=weaponWorld.columns[0][i]*origin.x;
        const float tz=weaponWorld.columns[3][i]+z,tzy=tz+y;aimerWorld_->columns[3][i]=tzy+x;}
    aimer.drag=definition.drag;aimer.speed=definition.exitVelocity;
    aimer.gravity=definition.gravityModifier*aimCall(services_.gravity);
    V3 targetWorld;
    if(fixedPoint_)targetWorld=*fixedPoint_;
    else if(const auto* seen=aimCall(services_.spotted,target))targetWorld=transformSpotted(aimObject(*targetInfo).worldTransform(),seen->localPoint);
    else {if(!allowUnspotted)return false;targetWorld=aimPosition(*targetInfo);}
    const V3 launch=aimerWorld_->columns[3].xyz;V3 relative,relativeSpeed;
    for(unsigned i=0;i<3;++i){const float diff=targetWorld[i]-launch[i],withOffset=diff+offset[i];relative[i]=withOffset+correction[i];}
    if(fixedPoint_)relativeSpeed=-ownVelocity;
    else {
        V3 velocity={0,0,0};
        const auto* moving=targetInfo;
        if(!moving->mobile&&!aimCall(services_.primaryObject,target)){
            const uint32_t h=aimCall(services_.primaryHandle,target);
            moving=h==UINT32_MAX?nullptr:aimCall(services_.resolve,h);
        }
        if(moving&&moving->mobile)velocity=aimCall(moving->mobile->velocity);
        relativeSpeed=velocity-ownVelocity;
    }
    aimer.addTargetSample(relative,relativeSpeed,aimCall(services_.time));
    float stamp=impactTime_.value_or(0); // Unwritten retail output is never read unless solver succeeds.
    valid_=aimer.firingDirection(aimCall(services_.time),.5f,definition.indirect,direction_,predicted_,&stamp);
    if(valid_)impactTime_=stamp;
    for(unsigned i=0;i<3;++i){const float world=predicted_[i]+launch[i];predicted_[i]=world-correction[i];}
    output=direction_;return valid_;
}
V3 AiInfantryAimPlan::impactPosition(double elapsed)const{
    demand(aimerWorld_.has_value(),"Aimer impact requested before actual launch transform");
    V3 result=aimer.impactPosition(aimerWorld_->columns[2].xyz,elapsed);const V3 position=aimerWorld_->columns[3].xyz;
    for(unsigned i=0;i<3;++i)result[i]+=position[i];return result;
}
bool AiInfantryAimPlan::executeEntry(AiPlanContext& context,AiPlanFlow& flow){
    if(stop(context)){flow={true,true};errors.yaw=3.1415927410125732f;return true;}
    flow.done=false;const auto* own=aimOwn(services_);
    if(!own){flow={false,true};errors.yaw=3.1415927410125732f;return true;}
    V3 velocity={0,0,0},direction={0,0,0};M4 world;
    const AiWeaponTemplate* definition=nullptr;const VehicleWeaponState* firearm=nullptr;
    if(services_.station){
        auto weapon=services_.station->activeFirearm(own->handle);
        demand(weapon&&weapon->definition.initialized,"Mounted Aimer requires an active initialized weapon");
        definition=&weapon->definition;firearm=&weapon->firearm;world=weapon->transformation;
        velocity=services_.station->aimVelocity(*own);
    }else{
        demand(services_.armament&&services_.armament->hasInformation(*own)&&services_.control&&services_.control->hasInformation(own->handle),"Infantry Aimer lacks actual Armament/Control");
        const int slot=services_.armament->activeWeapon(own->handle);const auto weapon=services_.armament->weapon(own->handle,slot);
        demand(bool(weapon)&&weapon->definition().initialized,"Aimer active weapon not initialized");
        definition=&weapon->definition();firearm=&weapon->item().firearms();world=services_.armament->fireTransformation(own->handle,slot);
        if(services_.mobile&&services_.mobile->hasInformation(own->handle))velocity=services_.mobile->speed(own->handle);
        else demand(aimCall(services_.primaryObject,own->handle),"Secondary shooter Mobile root lookup is not admitted");
    }
    if(!aim(direction,world,*definition,firearm->aiProjectileOrigin(),velocity)){
        V3 point;
        if(fixedPoint_)point=*fixedPoint_;
        else {
            const auto* seen=aimCall(services_.resolve,target);
            if(!seen){flow={false,true};errors.yaw=3.1415927410125732f;return true;}
            point=aimPosition(*seen);
        }
        direction=normalizeAim(point-world.columns[3].xyz);
    }
    aimCall(services_.recordAim,direction,valid_?std::optional<V3>{predicted_}:std::nullopt);
    flow.proceed=true;const AiDirection desired{direction.x,direction.y,direction.z};
    errors=services_.station?originalAiTurretAimDirection(services_.station->control(*own->object),own->handle,desired,context.input):
        originalAiTurretAimDirection(*services_.control,own->handle,desired,context.input);
    return true;
}
AiAimPrecision::AiAimPrecision(std::shared_ptr<AiInfantryAimPlan> aim,float radius,bool single)
    :aim_(std::move(aim)),radiusSquared(bf::radiusSquared(radius)),singleShot(single){demand(bool(aim_),"Precision requires shared actual aim statement");}
bool AiAimPrecision::evaluate(){
    if(!aim_->valid())return false;const auto& s=aim_->services();
    if(!aimCall(s.resolve,aim_->target))return false;
    const auto* own=aimOwn(s);demand(own&&(s.station||(s.armament&&s.armament->hasInformation(*own))),"Precision requires actual current Armament");
    demand(aim_->impactTime().has_value(),"Valid Aimer has no original impact timestamp");
    const float impact=*aim_->impactTime();const V3 direction=aim_->lastDirection();
    const AiWeaponTemplate* definition=nullptr;
    if(s.station){auto weapon=s.station->activeFirearm(own->handle);if(weapon)definition=&weapon->definition;}
    else{const auto weapon=s.armament->weapon(own->handle,s.armament->activeWeapon(own->handle));if(weapon)definition=&weapon->definition();}
    auto stamped=[&]{aimCall(s.setHadPrecisionTime,float(aimCall(s.time)));};
    if(definition&&definition->useAimerOnly){
        demand(aim_->aimerTransformation().has_value(),"Valid Aimer missing launch transform");const V3 forward=aim_->aimerTransformation()->columns[2].xyz;
        const float dot=std::fma(float(direction.z),float(forward.z),std::fma(float(direction.x),float(forward.x),float(direction.y*forward.y)));
        if(dot>=1.f){stamped();return true;}
    }
    const V3 predicted=aim_->predictedPosition();const float elapsed=float(double(impact)-aimCall(s.time));const V3 actual=aim_->impactPosition(elapsed);const V3 delta=predicted-actual;
    const float error=std::fma(float(delta.z),float(delta.z),std::fma(float(delta.x),float(delta.x),float(delta.y*delta.y)));
    if(!singleShot){const bool okay=error<radiusSquared;if(okay)stamped();return okay;}
    const float previous=previous_;
    // Raw ble sends unordered previous to reset; the next cror requires an
    // ordered <= comparison. Preserve these distinct original predicates.
    if(previous>.01f&&error<=previous){previous_=error;if(error<=radiusSquared)stamped();return false;}
    previous_=std::numeric_limits<float>::max();const bool okay=previous<=radiusSquared;if(okay)stamped();return okay;
}
AiFireCondition originalAiAimPrecision(std::shared_ptr<AiInfantryAimPlan> aim,float radius,bool single){
    auto condition=std::make_shared<AiAimPrecision>(std::move(aim),radius,single);return [condition](AiPlanContext&){return condition->evaluate();};
}
AiLookAtObjectPlan::AiLookAtObjectPlan(AiAimServices s,uint32_t t,float tol,AiFireCondition end,uint64_t controls,int behavior)
    :AiPlanStatement(behavior),services_(std::move(s)),controls_(controls),target(t),tolerance(tol),stop(std::move(end)){demand(bool(stop),"LookAtObject requires stop condition");}
unsigned AiLookAtObjectPlan::id()const{return 19;}
bool AiLookAtObjectPlan::executeDefault(AiPlanContext&,AiPlanFlow& flow){flow={false,true};return false;}
bool AiLookAtObjectPlan::executeEntry(AiPlanContext& context,AiPlanFlow& flow){
    if(stop(context)){flow={true,true};yawError=3.1415927410125732f;return true;}
    flow.done=false;const auto* own=aimOwn(services_);
    if(!own){flow={false,true};yawError=3.1415927410125732f;return true;}
    const auto* targetInfo=aimCall(services_.resolve,target);
    if(!targetInfo){flow={false,false};yawError=3.1415927410125732f;return true;}
    const auto targetPosition=aimPosition(*targetInfo);const auto* current=aimOwn(services_);demand(current,"LookAtObject lost current Information during target lookup");
    const auto p=current->position();const V3 direction=normalizeAim(targetPosition-V3{p[0],p[1],p[2]});
    auto apply=[&](const auto& control){
        AiMouseLookErrors errors;
        originalAiMouseLookForMovement({direction.x,direction.y,direction.z},control.cameraBasis(own->handle),
            control.cameraRelativeRotation(own->handle).x,control.property(own->handle).infantry(),tolerance,errors,context.input);
        yawError=errors.yaw;previousCameraForward=control.cameraTransformation(own->handle).columns[2].xyz;
    };
    flow.proceed=true;
    if(services_.station)apply(services_.station->control(*own->object));
    else{demand(services_.control&&services_.control->hasInformation(own->handle),"LookAtObject requires actual Control");apply(*services_.control);}
    return true;
}
bool originalAiInfantryAimEntry(AiPlanStatement& p,AiPlanContext& c,AiPlanFlow& f){
    auto* aim=dynamic_cast<AiInfantryAimPlan*>(&p);demand(aim,"Aim interpreter received another statement");return aim->executeEntry(c,f);
}
void originalAiRegisterInfantryAimEntries(AiPlanInterpreter& interpreter,unsigned lod){
    demand(lod<3,"Unsupported original infantry aim interpreter LOD");
    demand(interpreter.addEntry(6,lod,originalAiInfantryAimEntry),"Could not register original Aim entry");
    demand(interpreter.addEntry(19,lod,originalAiInfantryLookEntry),"Could not register original Look entry");
}
}

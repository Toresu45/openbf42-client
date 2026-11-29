// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_control_runtime.hpp"
#include "soldier_preview.hpp"
#include "soldier_model.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
constexpr float pi=0x1.921fb6p+1f;
float dot(V3 a,V3 b){return std::fma(a.z,b.z,std::fma(a.x,b.x,a.y*b.y));}
float clipped(float v){float first=-1.f;if(-1.f<=v){first=v;if(v>1.f)first=1.f;}float out=1.f;if(first<=1.f){out=first;if(first< -1.f)out=-1.f;}return out;}
float yawAngle(const M4& base,V3 direction){
    float angle=float(std::asin(double(clipped(dot(base.columns[0].xyz,direction)))));
    if(!(dot(base.columns[2].xyz,direction)>=0)){const float sign=angle>0?1.f:(angle<0?-1.f:0.f);angle=std::fma(pi,sign,-angle);}return angle;
}
float pitchAngle(const M4& base,V3 direction){return -float(std::asin(double(clipped(dot(base.columns[1].xyz,direction)))));}
}
AiControlTemplateState::AiControlTemplateState(std::shared_ptr<const AiTemplatePlugin> p):declaration(std::move(p)){
    // Both original template factories allocate AIObjectControlInfo (658590).
    demand(declaration&&declaration->slot==5&&declaration->control&&!declaration->retired,"Missing original ControlInfo declaration");
    values=*declaration->control;
}
void AiControlTemplateState::initialize(const std::function<M4()>& body,const std::optional<std::function<M4()>>& camera){
    if(initialized)return;
    demand(bool(body),"Missing original ControlInfo object provider");
    // findCameras has already selected the first actual owned camera. A missing
    // list must not set initialized: retail retries on the next object init.
    if(!camera)return;demand(bool(*camera),"Missing selected original Camera transform provider");
    const auto inverse=originalRigidInverse(body());
    reverseProduct=originalMatrixMultiply(inverse,(*camera)());
    const auto secondInverse=originalRigidInverse(body());
    relative=originalMatrixMultiply((*camera)(),secondInverse);initialized=true;
}
V3 originalAiCameraRelativeRotation(const M4& base,const M4& camera){return {yawAngle(base,camera.columns[2].xyz),pitchAngle(base,camera.columns[2].xyz),0};}
V3 originalAiCameraBasePosition(const M4& relative,const M4& body){return originalTransformPoint(relative,body.columns[3].xyz);}
bool originalAiValidateCameraDirection(const AiControlProperty& c,const M4& base,V3 direction,bool yaw,bool pitch){
    if(pitch&&(c.cameraMinimum[1]!=-pi||c.cameraMaximum[1]!=pi)){const float a=pitchAngle(base,direction);if(a<c.cameraMinimum[1]||!(a<=c.cameraMaximum[1]))return false;}
    if(yaw&&(c.cameraMinimum[0]!=-pi||c.cameraMaximum[0]!=pi)){const float a=yawAngle(base,direction);if(a<c.cameraMinimum[0]||!(a<=c.cameraMaximum[0]))return false;}
    return true;
}
bool originalAiValidateCameraPosition(const AiControlProperty& c,const M4& base,V3 target){
    V3 direction=target-base.columns[3].xyz;const float length2=dot(direction,direction);
    if(std::fabs(length2-1.f)>=0x1p-23f){
        if(std::fabs(length2)<0x1p-23f)return false;
        const float inverse=1.f/float(std::sqrt(double(length2)));direction*=inverse;
    }
    return originalAiValidateCameraDirection(c,base,direction);
}
struct AiSoldierControl::Impl {
    SoldierPreview* actor;std::shared_ptr<AiControlTemplateState> shared;bool initialized=false;
    struct Record {AiLiveInformationWorld* world;const AiLiveInformation* identity;};std::map<uint32_t,Record> records;
    Impl(SoldierPreview& a,std::shared_ptr<AiControlTemplateState> s):actor(&a),shared(std::move(s)){}
    const Record& resolve(uint32_t handle)const{
        auto i=records.find(handle);demand(i!=records.end()&&i->second.world->lookup(handle)==i->second.identity&&i->second.identity->object==&actor->state().object,"ControlInfo lost actual actor generation");return i->second;
    }
    M4 body()const{return actor->state().object.worldTransform();}
    M4 base()const{return originalMatrixMultiply(shared->relative,body());}
};
AiSoldierControl::AiSoldierControl(SoldierPreview& actor,const SoldierVisualDefinition& visual,std::shared_ptr<AiControlTemplateState> shared):impl(std::make_shared<Impl>(actor,std::move(shared))){
    demand(actor.state().object.templateClass==0x9493&&impl->shared&&!impl->shared->declaration->retired,"ControlInfo requires actual Soldier generation and declaration");
    // SoldierPreview currently models one selected authored camera. This uses
    // its actual child pose, not the initial file offset or render shake.
    demand(visual.cameras.size()==1&&visual.cameras[0].pcoId==-1,"Soldier ControlInfo requires admitted sole owner-relative camera");
}
AiLiveObjectPlugin AiSoldierControl::livePlugin(AiLiveInformationWorld& world){
    auto source=impl;AiLiveObjectPlugin plugin;
    plugin.initialize=[source]{source->shared->initialize([source]{return source->body();},std::function<M4()>([source]{return source->actor->cameraObjectWorld();}));source->initialized=true;};
    plugin.positionChanged=[]{};
    plugin.createInformation=[source,&world](uint32_t handle)->std::optional<AiLiveInformationPlugin>{
        demand(source->initialized,"ControlInfo factory preceded object initialization");const auto* info=world.lookup(handle);
        demand(info&&info->object==&source->actor->state().object,"ControlInfo factory received different actor Information");
        demand(source->records.emplace(handle,Impl::Record{&world,info}).second,"Duplicate ControlInfo Information");
        AiLiveInformationPlugin out;out.slot=5;out.update=[](float){};
        out.destroy=[source,handle]{demand(source->records.erase(handle)==1,"ControlInfo destroyed twice");};return out;
    };return plugin;
}
bool AiSoldierControl::initialized()const{return impl->initialized;}
bool AiSoldierControl::hasInformation(uint32_t handle)const{auto i=impl->records.find(handle);return i!=impl->records.end()&&i->second.world->lookup(handle)==i->second.identity;}
bool AiSoldierControl::hasInformation(const AiLiveInformation& info)const{auto i=impl->records.find(info.handle);return i!=impl->records.end()&&i->second.identity==&info&&i->second.world->lookup(info.handle)==&info;}
size_t AiSoldierControl::informationCount()const{return impl->records.size();}
M4 AiSoldierControl::cameraTransformation(uint32_t handle)const{impl->resolve(handle);return impl->actor->cameraObjectWorld();}
V3 AiSoldierControl::poseCameraPosition(uint32_t handle,int pose)const{impl->resolve(handle);return impl->actor->aiPoseCameraPosition(pose);}
M4 AiSoldierControl::cameraBaseTransformation(uint32_t handle)const{impl->resolve(handle);return impl->base();}
V3 AiSoldierControl::cameraBasePosition(uint32_t handle)const{impl->resolve(handle);return originalAiCameraBasePosition(impl->shared->relative,impl->body());}
V3 AiSoldierControl::cameraRelativeRotation(uint32_t handle)const{
    impl->resolve(handle);demand(impl->shared->reverseProduct.has_value(),"ControlInfo camera template not initialized");
    (void)originalMatrixMultiply(impl->body(),*impl->shared->reverseProduct);
    const auto base=impl->base();return originalAiCameraRelativeRotation(base,impl->actor->cameraObjectWorld());
}
bool AiSoldierControl::validateDirection(uint32_t handle,V3 direction,bool yaw,bool pitch)const{impl->resolve(handle);return originalAiValidateCameraDirection(impl->shared->values,impl->base(),direction,yaw,pitch);}
bool AiSoldierControl::validatePosition(uint32_t handle,V3 target)const{impl->resolve(handle);return originalAiValidateCameraPosition(impl->shared->values,impl->base(),target);}
const AiControlProperty& AiSoldierControl::property(uint32_t handle)const{impl->resolve(handle);return impl->shared->values;}
AiCameraBasis AiSoldierControl::cameraBasis(uint32_t handle)const{const auto camera=cameraTransformation(handle);AiCameraBasis result;for(unsigned n=0;n<3;++n){result.right[n]=camera.columns[0][n];result.up[n]=camera.columns[1][n];result.forward[n]=camera.columns[2][n];}return result;}
}

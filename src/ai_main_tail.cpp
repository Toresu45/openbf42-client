// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_main_tail.hpp"
#include "ai_bot_construction.hpp"
#include "ai_runtime_lifecycle.hpp"
#include "binary.hpp"

namespace bf {
namespace {
float publishedTime(const std::function<double()>& time){
    demand(bool(time),"AI debug renderer requires the actual published game timer");
    return float(time());
}
template<class T> void expire(std::list<T>& records,const std::function<double()>& time){
    for(auto it=records.begin();it!=records.end();){
        demand(bool(time),"AI debug expiry requires the actual published game timer");
        const double now=time();
        // fsubs rounds the DOUBLE timer minus the widened stored float. Do
        // not round the returned timer to float before the subtraction.
        const float elapsed=float(now-double(it->born));
        if(elapsed>it->duration)it=records.erase(it);else ++it;
    }
}
}
AiDebugRendererState::AiDebugRendererState(const AiDebugRendererResources& r):AiDebugRendererState(r,{}){}
AiDebugRendererState::AiDebugRendererState(const AiDebugRendererResources& r,
    const std::function<void(AiDebugRendererState&)>& beforeResources){
    if(beforeResources)beforeResources(*this);
    demand(bool(r.createLine),"AI debug constructor requires actual line renderer creation");
    line_=r.createLine(64,1);
    demand(bool(r.createCircle),"AI debug constructor requires actual circle renderer creation");
    circle_=r.createCircle(16,1);
}
void AiDebugRendererState::destroy(const AiDebugRendererResources& r){
    demand(!resetFailed_&&!destroyed_,"AI debug destruction requires an intact live owner");
    try{
        if(line_){demand(bool(r.deleteLine),"AI debug destruction requires actual line renderer destruction");r.deleteLine(line_);line_=nullptr;}
        if(circle_){demand(bool(r.deleteCircle),"AI debug destruction requires actual circle renderer destruction");r.deleteCircle(circle_);circle_=nullptr;}
        texts.clear();spheres.clear();areas.clear();lines.clear();
        destroyed_=true;
    }catch(...){resetFailed_=true;throw;}
}
void AiDebugRendererState::reset(const AiDebugRendererResources& r){
    demand(!resetFailed_&&!destroyed_,"An interrupted or destroyed AI debug owner cannot be reset");
    try{
        if(line_){demand(bool(r.deleteLine),"AI debug reset requires actual line renderer destruction");r.deleteLine(line_);}
        if(circle_){demand(bool(r.deleteCircle),"AI debug reset requires actual circle renderer destruction");r.deleteCircle(circle_);}
        demand(bool(r.createLine),"AI debug reset requires actual line renderer creation");
        line_=r.createLine(64,1);
        demand(bool(r.createCircle),"AI debug reset requires actual circle renderer creation");
        circle_=r.createCircle(16,1);
        lines.clear();spheres.clear();texts.clear();
        // Original reset deliberately leaves the area-line-strip list alone.
    }catch(...){resetFailed_=true;throw;}
}
void AiDebugRendererState::setEnable(uint8_t value,const AiDebugRendererResources& r){
    demand(!resetFailed_&&!destroyed_,"An interrupted or destroyed AI debug owner cannot be resumed");
    if(enabled_!=0&&value==0)reset(r);
    enabled_=value;
}
void AiDebugRendererState::update(const std::function<double()>& time){
    demand(!resetFailed_&&!destroyed_,"An interrupted or destroyed AI debug owner cannot be resumed");
    if(enabled_==0)return;
    expire(lines,time);
    for(auto it=areas.begin();it!=areas.end();){
        if(it->duration==0){++it;continue;}
        demand(bool(time),"AI debug area expiry requires the actual published game timer");
        const double now=time();
        demand(it->born.has_value(),"AI debug area timestamp was never established");
        const float elapsed=float(now-double(*it->born));
        if(elapsed>it->duration)it=areas.erase(it);else ++it;
    }
    expire(spheres,time);expire(texts,time);
}
void AiDebugRendererState::renderLine(simd::float3 from,simd::float3 to,uint32_t color,float duration,const std::function<double()>& time){
    demand(!resetFailed_&&!destroyed_,"An interrupted or destroyed AI debug owner cannot be resumed");
    if(!enabled_)return;
    AiDebugLine record{from,to,color,duration,0};
    record.born=publishedTime(time);lines.push_back(record);
}
void AiDebugRendererState::renderArea(const std::list<simd::float3>& points,uint32_t color,float height,float duration,const std::function<double()>& time){
    demand(!resetFailed_&&!destroyed_,"An interrupted or destroyed AI debug owner cannot be resumed");
    if(!enabled_)return;
    areas.emplace_back();auto& record=areas.back();
    record.points=points;record.color=color;record.height=height;record.duration=duration;
    record.born=publishedTime(time);
}
void AiDebugRendererState::renderSphere(simd::float3 center,float radius,uint32_t color,float duration,const std::function<double()>& time){
    demand(!resetFailed_&&!destroyed_,"An interrupted or destroyed AI debug owner cannot be resumed");
    if(!enabled_)return;
    AiDebugSphere record{center,radius,color,duration,0};
    record.born=publishedTime(time);spheres.push_back(record);
}
void AiDebugRendererState::renderText(simd::float3 position,const std::string& text,uint32_t color,float duration,const std::function<double()>& time){
    demand(!resetFailed_&&!destroyed_,"An interrupted or destroyed AI debug owner cannot be resumed");
    if(!enabled_)return;
    AiDebugText record{position,text,color,duration,0};
    record.born=publishedTime(time);texts.push_back(std::move(record));
}
bool AiMainTailState::isRenderStatsEnabled(const AiMainClock& clock)const{
    const float elapsed=float(clock.gameTime())-renderStatsTimestamp;
    return elapsed<1.f;
}
void AiMainTailState::recordStatsRenderEntry(const AiMainClock& clock){renderStatsTimestamp=float(clock.gameTime());}
void AiMainTailState::setAttachCamera(uint8_t value,const std::function<uint32_t()>& count){
    if(attachCamera==0&&value!=0){
        demand(bool(count),"Main camera attachment requires the actual published bot count");
        if(count()==0)return;
        const uint32_t total=count();
        if(total<=attachedBotIndex)attachedBotIndex=0;
    }
    attachCamera=value;
}
void AiMainTailState::attachCameraCycle(const std::function<uint32_t()>& count){
    if(attachCamera==0)return;
    ++attachedBotIndex;
    demand(bool(count),"Main camera cycling requires the actual published bot count");
    const uint32_t total=count();
    if(total<=attachedBotIndex)attachedBotIndex=0;
}
void originalAiUpdateAttachedCamera(AiMainTailState& state,const AiMainAttachedCameraServices& s){
    if(state.attachCamera==0)return;
    demand(bool(s.registeredBot),"Main attached camera requires the actual registered bot");
    auto* bot=s.registeredBot(state.attachedBotIndex);
    demand(bot,"Main attached camera selected a missing registered bot");
    const uint32_t handle=bot->currentEquipment;
    demand(bool(s.informationHandles),"Main attached camera requires the actual Information pool");
    const auto* handles=s.informationHandles();
    demand(handles,"Main attached camera requires a published Information pool");
    void* information=handles->lookup(handle);
    if(!information)return;
    demand(bool(s.informationObject),"Main attached camera requires the actual Information object association");
    ObjectNode* equipment=s.informationObject(information);
    demand(bool(s.localPlayer),"Main attached camera requires the actual local-player producer");
    auto* local=s.localPlayer();if(!local)return;
    demand(bool(s.selectedCamera),"Main attached camera requires the local player's selected camera");
    auto selected=s.selectedCamera(*local);if(!selected)return;
    demand(selected->identity&&bool(selected->queryObject),"Main attached camera requires a real selected camera interface");
    auto camera=selected->queryObject();if(!camera)return;
    demand(camera->identity,"Main attached camera requires a real queried camera object");
    demand(bool(s.borrowedCameraTransformation),"Main attached camera requires the bot's borrowed camera matrix");
    const auto& transform=s.borrowedCameraTransformation(bot->player());
    demand(equipment&&bool(s.boundingRadius),"Main attached camera requires the actual equipment radius");
    const float radius=s.boundingRadius(*equipment);
    demand(bool(camera->setAbsoluteTransformation),"Main attached camera requires the actual camera transform setter");
    camera->setAbsoluteTransformation(transform);
    // Deliberately read AFTER the setter: source and destination can alias.
    // Separate scalar products preserve PPC fmuls/fsubs instead of FMA.
    simd::float3 position;
    for(unsigned i=0;i!=3;++i){
        volatile float offset=transform.columns[2][i]*radius;
        position[i]=transform.columns[3][i]-offset;
    }
    demand(bool(camera->setAbsolutePosition),"Main attached camera requires the actual camera position setter");
    camera->setAbsolutePosition(position);
}
void originalAiMainActionTail(AiMainTailState& state,const AiMainClock& clock,const AiMainTailServices& s){
    demand(bool(s.currentDebugRenderer),"Main action requires its actual debug-renderer association");
    if(s.currentDebugRenderer()){
        const uint8_t enabled=state.isRenderStatsEnabled(clock)?1:0;
        auto* debug=s.currentDebugRenderer();
        demand(debug,"Main debug-renderer association disappeared before setEnable");
        debug->setEnable(enabled,s.debugResources);
        debug=s.currentDebugRenderer();
        demand(debug,"Main debug-renderer association disappeared before update");
        debug->update(s.publishedGameTime);
    }
    originalAiUpdateAttachedCamera(state,s.attachedCamera);
}
}

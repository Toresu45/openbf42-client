// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_bot_projectile_slots.hpp"
#pragma STDC FP_CONTRACT OFF
namespace bf { namespace {
float distanceXZSquared(V3 a,V3 b){
    // distXZSqr60ae18 uses separate fsubs/fmuls/fadds, not an FMA or sqrt.
    const float z=a.z-b.z,x=a.x-b.x;
    return x*x+z*z;
}
std::array<float,3> array(V3 p){return {p.x,p.y,p.z};}
}
AiBotProjectileSlots::AiBotProjectileSlots(const std::function<int32_t()>& maximumBots,
    std::function<V3(const ObjectNode&)> position):position_(std::move(position)){
    demand(bool(maximumBots),"Missing original AISettings max-bot getter");
    const int32_t count=maximumBots();
    demand(count>=0&&uint32_t(count)<=UINT32_MAX/4,
        "Native guard: invalid original projectile-table allocation size");
    slots_.reserve(size_t(count));
    for(int32_t i=0;i<count;++i)slots_.push_back(std::make_unique<AiBotProjectileSlot>());
}
AiBotProjectileSlots::~AiBotProjectileSlots(){for(auto& entry:slots_)entry.reset();}
const AiBotProjectileSlot& AiBotProjectileSlots::slot(unsigned id)const{
    demand(id<slots_.size()&&bool(slots_[id]),"Native guard: invalid original bot-projectile index");
    return *slots_[id];
}
AiBotProjectileSlot& AiBotProjectileSlots::mutableSlot(unsigned id){
    return const_cast<AiBotProjectileSlot&>(static_cast<const AiBotProjectileSlots&>(*this).slot(id));
}
void AiBotProjectileSlots::add(unsigned id,ObjectNode& projectile,V3 target){
    auto& s=mutableSlot(id);s.active=true;s.passed=false;s.projectile=&projectile;s.target=target;
    demand(bool(position_),"Missing actual projectile absolute-position getter");
    s.start=position_(projectile);s.before=position_(projectile);
    s.targetDistanceSquared=distanceXZSquared(s.start,s.target);
    s.maximumHeight=float(s.before.y);
}
void AiBotProjectileSlots::update(){
    for(auto& entry:slots_){
        auto& s=*entry;if(!s.active)continue;
        demand(s.passed.has_value(),"Unwritten original bot-projectile passed byte");
        if(*s.passed)continue;
        demand(s.projectile.has_value()&&*s.projectile&&bool(position_),"Missing tracked original projectile/position getter");
        const V3 current=position_(**s.projectile);
        const float distance=distanceXZSquared(s.start,current);
        demand(s.maximumHeight.has_value(),"Unwritten original projectile maximum height");
        // Raw bge is !CR.LT, including unordered: retain old on NaN.
        if(*s.maximumHeight<current.y)s.maximumHeight=float(current.y);
        demand(s.targetDistanceSquared.has_value(),"Unwritten original projectile target distance");
        // Raw ble is !CR.GT, including unordered (no intervening cror).
        if(!(*s.targetDistanceSquared>distance)){s.passed=true;s.after=current;}
        else s.before=current;
    }
}
void AiBotProjectileSlots::remove(unsigned id){auto& s=mutableSlot(id);s.active=false;s.passed=false;}
void AiBotProjectileSlots::reset(){for(unsigned i=0;i<slots_.size();++i)remove(i);}
void AiBotProjectileSlots::removeAll(){
    for(auto& entry:slots_){entry.reset();entry=std::make_unique<AiBotProjectileSlot>();}
}
bool AiBotProjectileSlots::passedPoint(unsigned id)const{
    const auto& s=slot(id);demand(s.passed.has_value(),"Unwritten original bot-projectile passed byte");return *s.passed;
}
float AiBotProjectileSlots::maximumHeight(unsigned id)const{
    const auto& s=slot(id);demand(s.maximumHeight.has_value(),"Unwritten original projectile maximum height");return *s.maximumHeight;
}
std::optional<AiPassedProjectile> AiBotProjectileSlots::readForPlan(unsigned id,AiBotProjectileMemory& memory){
    const auto& s=slot(id);
    if(s.passed.has_value())return passedProjectile(id);
    // At 6fa248 the zero branch leaves FireCorrectionData alone. The other
    // copies three vectors and an unwritten height, sets three flags, then
    // clears the two slot bytes. Both outcomes leave this fresh slot inactive
    // with passed=false. Reused destinations may have distinguishable vectors.
    const auto same=[](const std::array<float,3>& dest,V3 src){
        const auto incoming=array(src);
        return std::memcmp(dest.data(),incoming.data(),3*sizeof(float))==0;
    };
    demand(!s.active&&!s.maximumHeight&&same(memory.projectile.before,s.before)&&
        same(memory.projectile.after,s.after)&&same(memory.projectile.target,s.target),
        "Unresolved conditional original projectile vector copy on a reused bot");
    memory.projectile.maximumHeight.reset();
    memory.field05.includeTrue();memory.field50.includeTrue();memory.field51.includeTrue();
    remove(id);
    return {};
}
std::optional<AiPassedProjectile> AiBotProjectileSlots::passedProjectile(unsigned id)const{
    if(!passedPoint(id))return {};
    const auto& s=slot(id);
    return AiPassedProjectile{array(s.before),array(s.after),array(s.target),maximumHeight(id)};
}
}

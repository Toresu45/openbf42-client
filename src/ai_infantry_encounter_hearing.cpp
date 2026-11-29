// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_infantry_encounter_hearing.hpp"
#include "ai_infantry_encounter_internal.hpp"
#include "ai_soldier_sound.hpp"
namespace bf {
struct AiInfantryEncounterHearing::Impl {
    struct Record {AiHearingInformation object;AiHearingMobile mobile;};
    struct Receiver {AiBotHearingMemory memory;AiHearingServices services;AiSoundListener listener;};
    AiEncounterWorld& world;
    std::map<uint32_t,Record> records;
    std::map<uint32_t,AiSoldierSoundEmitter> emitters;
    std::vector<AiSoundPlayer> players;
    std::list<const AiSoundPlayer*> ordered;
    std::map<size_t,Receiver> receivers;
    AiSoundDispatchState cursor;
    AiSoundDispatchServices dispatcher;
    const AiLiveInformation& real(uint32_t h) const{
        const auto* i=world.live.lookup(h);demand(i,"Hearing lost its Soldier generation");return *i;
    }
    const AiKnownInformation& known(uint32_t h) const{
        const auto* i=world.knowledge.world().lookup(h);demand(i,"Hearing lost its Known generation");return *i;
    }
    const AiHearingInformation* resolve(uint32_t h){
        const auto* own=world.live.lookup(h);
        const auto* observation=world.knowledge.world().lookup(h);
        if(!own&&!observation)return nullptr;
        if(auto it=records.find(h);it!=records.end())return &it->second.object;
        auto& root=own?*own->object:observation->object();
        auto* source=world.live.information(root);
        demand(source&&world.primary.identity(root),"Encounter hearing reached a non-soldier generation");
        const auto flags=own?own->flags:observation->flags();
        demand((flags&0x14u)==0x14u,"Encounter soldier hearing requires actual Mobile and Armament");
        SoldierPreview* actor=nullptr;
        for(const auto& owner:world.owners.records()){
            auto* soldier=owner->soldier();
            if(soldier && &soldier->state().object==&root){actor=soldier;break;}
        }
        demand(actor,"Hearing source has no Soldier pose owner");
        auto& rec=records[h];auto& obj=rec.object;obj.handle=h;obj.types=own?own->types:observation->types();
        obj.mobile=&rec.mobile;
        rec.mobile.objectTemplate=[this,id=source->handle]() -> const AiMobileProperty& {
            return world.primary.mobile(*real(id).object).property(id);
        };
        rec.mobile.speedMagnitude=[this,h,isKnown=bool(observation)]{return isKnown?world.knowledge.mobile(h).speedMagnitude():
            world.primary.mobile(*real(h).object).speedMagnitude(h);};
        rec.mobile.soundSphereRadius=[this,h,isKnown=bool(observation)]{return isKnown?world.knowledge.mobile(h).soundSphereRadius():
            world.primary.mobile(*real(h).object).soundSphereRadius(h);};
        obj.lastFiredWeapon=[this,h,isKnown=bool(observation)]{return originalAiHearingWeapon(isKnown?world.knowledge.armament(h).lastFiredWeapon():
            world.primary.armament(*real(h).object).lastFiredWeapon(h));};
        obj.position=[this,h,isKnown=bool(observation)]{const auto p=isKnown?known(h).position():real(h).position();return V3{p[0],p[1],p[2]};};
        obj.actualObjectPosition=[this,id=source->handle]{return real(id).object->worldPosition();};
        obj.actualSoldierPose=[actor]{return int(originalAiObjectSoldierPose(true,int(actor->pose())));};
        if(observation)obj.setConfidenceTime=[this,h](double time,float confidence){world.knowledge.world().setTime(h,time,confidence);};
        return &obj;
    }
    explicit Impl(AiEncounterWorld& w):world(w),players(w.owners.records().size()){
        demand(!players.empty(),"Hearing requires deployed players");
        for(size_t n=0;n<players.size();++n){
            auto& owner=w.actor(n);
            players[n].vehicle=[&owner]() -> ObjectNode* {
                auto* controlled=owner.controlledObject();
                if(!owner.player.alive)return controlled;
                auto* soldier=owner.soldier();demand(soldier,"Living infantry player has no soldier");
                auto* root=&soldier->state().object;
                demand(!controlled||controlled==root,"Hearing requires an on-foot infantry player");
                return root;
            };
            ordered.push_back(&players[n]);
        }
        dispatcher.players=[this]() -> const auto& {return ordered;};
        dispatcher.cpuTime=w.budgetTime;
        dispatcher.aiTime=w.clock;
        dispatcher.activeBots=[this]() -> const auto& {return world.manager.active();};
        dispatcher.queryAiObject=[this](ObjectNode& o) -> const AiSoundEmitter* {
            if(!world.primary.identity(o))return nullptr;
            const auto* i=world.live.information(o);demand(i,"Sound source has no Information");
            auto it=emitters.try_emplace(i->handle,i->handle,world.live,world.primary,world.knowledge).first;
            return &it->second.source;
        };
        dispatcher.equipmentPosition=[this](uint32_t h) -> std::optional<AiSoundPositionStorage> {
            const auto* i=world.live.lookup(h);if(!i)return {};
            const auto* matrix=&i->object->worldTransform();return [matrix]{return matrix->columns[3].xyz;};
        };
        dispatcher.listener=[this](unsigned stableSlot) -> const AiSoundListener* {
            auto* entry=world.manager.botAt(stableSlot);
            for(auto& [n,receiver]:receivers)if(&world.bots.at(n)==entry)return &receiver.listener;
            throw std::runtime_error("Active encounter bot has no hearing receiver");
        };
    }
    void bind(size_t n,const AiBotFiringState& firing){
        demand(world.actor(n).bot,"Hearing listener requires a registered bot");
        auto [i,fresh]=receivers.try_emplace(n);demand(fresh,"Duplicate hearing binding");
        auto& receiver=i->second;auto& s=receiver.services;auto& entry=world.bots.at(n);
        demand(entry.side&&entry.currentEquipment,"Hearing bound before bot registration");
        s.resolve=[this](uint32_t h){return resolve(h);};
        s.currentInformation=[this,&entry]{const auto* self=entry.currentEquipment();return self?resolve(self->handle):nullptr;};
        s.lastFireTime=[&firing]{return firing.lastFireTime;};s.aiTime=world.clock;s.cpuTime=dispatcher.cpuTime;s.sharedUniform=world.uniform;
        receiver.listener={entry.side,[&entry]{const auto* i=entry.currentEquipment();return i?i->handle:UINT32_MAX;},&receiver.memory,&s};
    }
};
AiInfantryEncounterHearing::AiInfantryEncounterHearing(AiEncounterWorld& w):impl_(std::make_unique<Impl>(w)){}
AiInfantryEncounterHearing::~AiInfantryEncounterHearing()=default;
void AiInfantryEncounterHearing::bind(size_t n,const AiBotFiringState& firing){impl_->bind(n,firing);}
AiSoundDispatchResult AiInfantryEncounterHearing::dispatch(double budget){return originalAiDispatchSounds(impl_->cursor,budget,impl_->dispatcher);}
size_t AiInfantryEncounterHearing::update(size_t n,double budget){
    auto& r=impl_->receivers.at(n);return r.memory.update(double(.1f)*budget,r.services);
}
AiBotHearingMemory& AiInfantryEncounterHearing::memory(size_t n){return impl_->receivers.at(n).memory;}
}

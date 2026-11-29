// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "probe_remote_continuous_flight176.hpp"
namespace bf::flightfixture176 {
// The local loopback peer supplies a player and one passenger. Add the other
// 62 slots through the server-event interface in the optional full-room test.
class Traffic {
    RemoteGameWorld& world_;
    ObjectNode& plane_;
    uint16_t id_;
    struct Soldier { uint16_t id;uint8_t player;V3 start; };
    std::vector<Soldier> soldiers_;
    std::deque<std::pair<uint32_t,net::NetworkGhostPayload>> samples_;
    std::optional<uint32_t> lastSequence_;
    int lower_,upper_;
    unsigned stateBits_=0,ticks_=0;
public:
    unsigned deliveries=0;
    float maxHullCorrection=0,maxCorrectionInTicks=0;
    Traffic(RemoteGameWorld& world,ObjectNode& plane,uint16_t id,ObjectNode& soldier,V3 center,
            const Terrain& terrain,uint32_t kit):world_(world),plane_(plane),id_(id){
        const auto& type=*world.simpleOwner(soldier)->definition();
        const auto& anim=*type.soldierSkeleton->animations;
        lower_=anim.find("Lb_Stand");upper_=anim.find("Ub_StandAim");
        demand(lower_>=0&&upper_>=0,"Crowd needs the installed soldier animation states");
        while(((size_t(1)<<stateBits_)-1)<anim.states.size())++stateBits_;
        for(uint8_t player=1;soldiers_.size()<62;++player){
            if(world.player(player))continue;
            const uint16_t base=uint16_t(30000+soldiers_.size()*64);
            V3 start=center+V3{float(soldiers_.size()%8)*6,0,float(soldiers_.size()/8)*6};
            start.y=terrain.heightAt(start.x,start.z)+1;
            net::ServerCreateObjectEvent::Transform pose{{start.x,start.y,start.z},{}};
            world.applyEvent(net::ServerCreateObjectEvent{1571,base,pose});
            world.applyEvent(net::ServerCreateObjectEvent{type.id(),uint16_t(base+1),pose});
            world.applyEvent(net::ServerCreateObjectEvent{kit,uint16_t(base+2),pose});
            net::ServerCreatePlayerEvent p;p.team=(player%2)+1;p.remote=p.isAI=true;p.playerId=player;
            p.networkId=base+32;p.defaultCameraId=base;p.defaultVehicleId=base+1;p.kitId=base+2;
            p.name="Motion fixture "+std::to_string(player);world.applyEvent(p);
            net::ServerScoreMessageEvent alive;alive.reason=7;alive.playerId=player;world.applyEvent(alive);
            soldiers_.push_back({p.defaultVehicleId,player,start});
        }
    }
    void leave(){
        for(const auto& peer:soldiers_){
            world_.applyEvent(net::ServerDestroyPlayerEvent{peer.player});
            world_.applyEvent(net::ServerDestroyObjectEvent{peer.id});
            world_.applyEvent(net::ServerDestroyObjectEvent{uint16_t(peer.id+1)});
            world_.applyEvent(net::ServerDestroyObjectEvent{uint16_t(peer.id-1)});
        }
        soldiers_.clear();
    }
    void observe(uint32_t sequence){
        if(lastSequence_==sequence)return;
        if(lastSequence_)ticks_+=sequence-*lastSequence_;
        lastSequence_=sequence;
        samples_.emplace_back(sequence,encode(world_,plane_,id_,ticks_));
        if(ticks_%2!=0)return;
        // A 15 Hz stream, with the correction three 30 Hz inputs in the past.
        while(!samples_.empty()&&sequence-samples_.front().first>=3){
            const auto& [ack,body]=samples_.front();
            const bool newest=samples_.size()==1||sequence-samples_[1].first<3;
            if(newest){
                const auto before=plane_.worldPosition();
                deliver(world_,id_,ticks_+50-(sequence-ack),ack,body);
                const float distance=simd_distance(before,plane_.worldPosition());
                const float perTick=simd_length(world_.simpleOwner(plane_)->dynamicPhysics()->linear.velocity)/30.f;
                demand(perTick>.01f,"Airborne pilot has no flight velocity");
                maxHullCorrection=std::max(maxHullCorrection,distance);
                maxCorrectionInTicks=std::max(maxCorrectionInTicks,distance/perTick);
                ++deliveries;
            }
            samples_.pop_front();
        }
        net::NetworkGhostBatch batch;batch.simulationFrame=450+ticks_;
        for(const auto& peer:soldiers_){
            V3 p=peer.start;p.z+=float(ticks_%240)*.10f;
            net::NetworkBitWriter state(48);state.writeUnsigned(0x61,14);state.writeBool(false);
            writeVector(state,p);state.writeUnsigned(lower_,stateBits_);state.writeUnsigned(upper_,stateBits_);
            batch.records.push_back({net::NetworkGhostRecord::Action::Update,peer.id,false,{state.bytes(),state.bitSize()}});
        }
        world_.applyGhosts(batch);
    }
};
}

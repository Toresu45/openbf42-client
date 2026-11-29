// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "free_camera_networkable.hpp"
#include "network_soldier150.hpp"
namespace bf {
struct ObjectFreeCameraNetworkServices;
class ObjectSimpleOwner136;
class SoldierNetworkable151 {
    FreeCameraNetworkMemory& memory_;
    ObjectSimpleOwner136& owner_;
    ObjectNode& object_;
    uint8_t* objectBlock_=nullptr;
    uint8_t* updateBlock_=nullptr;
    ObjectNetworkableBaseState state_;
    std::unique_ptr<ObjectNetworkBaselineStorage<0x88>> ring_;
    int currentInterpolation_=-1;
    SoldierNetworkable151(FreeCameraNetworkMemory&,ObjectSimpleOwner136&);
    void initialize();
    void forceItem(uint32_t);
    void setSoldierState(uint16_t);
    void setSoldierHealth(uint32_t);
    net::SoldierUpdate150 decode(net::NetworkBitReader&,const std::array<float,3>&,
        float time,bool full,const std::optional<net::SoldierBaseline150>&)const;
public:
    static constexpr uint32_t classId=0x985b;
    static std::unique_ptr<SoldierNetworkable151> attach(ObjectSimpleOwner136&,const std::string&,const ObjectFreeCameraNetworkServices&);
    ~SoldierNetworkable151();
    SoldierNetworkable151(const SoldierNetworkable151&)=delete;
    uint32_t minimumNetworkBitSize()const{return 40;}
    ObjectNode* object()const{return &object_;}
    const NetworkableInfo* info()const{return state_.info;}
    int32_t& ownerPlayerId(){return state_.ownerPlayerId;}
    uint16_t networkId()const{return state_.networkId;}
    void publishNetworkId(uint16_t id){state_.networkId=id;}
    float priority()const{return state_.priority;}
    void setCreateObjectFlag(uint8_t value){state_.field14=value;}
    void setGhostActive(bool value){state_.field0c=uint8_t(value);}
    const ObjectNetworkableBaseState& state()const{return state_;}
    const ObjectNetworkBaselineStorage<0x88>& samples()const{return *ring_;}
    net::SoldierBaseline150 controlBaseline()const;
    void validate(net::NetworkBitReader&,const std::array<float,3>&,float time,bool full,const std::optional<net::SoldierBaseline150>&,
        std::optional<std::array<float,3>>* receivedVelocity=nullptr)const;
    void receive(net::NetworkBitReader&,const std::array<float,3>&,float time,bool initial,bool full,
        const std::optional<net::SoldierBaseline150>&,uint8_t& managerMovingFlag);
    void predict(float time,uint32_t interpolation,uint32_t extrapolation,uint32_t globalMode);
};
}

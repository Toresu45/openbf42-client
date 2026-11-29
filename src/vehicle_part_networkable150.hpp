// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "free_camera_networkable.hpp"
#include "object_free_camera_owner.hpp"
#include "networkable_info.hpp"
namespace bf {
// References in one vehicle descriptor share the original INetworkable
// lifetime and metadata, while each class owns its own wire layout.
class VehiclePartNetworkable150 {
protected:
    ObjectNetworkableBaseState state_;
    ObjectNode& object_;
    explicit VehiclePartNetworkable150(ObjectNode& object):object_(object){}
public:
    virtual ~VehiclePartNetworkable150()=default;
    ObjectNode* object()const{return &object_;}
    const NetworkableInfo* info()const{return state_.info;}
    uint16_t networkId()const{return state_.networkId;}
    void publishNetworkId(uint16_t id){state_.networkId=id;}
    float priority()const{return state_.priority;}
    void setGhostActive(bool active){state_.field0c=uint8_t(active);}
    void setCreateObjectFlag(uint8_t value){state_.field14=value;}
    const ObjectNetworkableBaseState& state()const{return state_;}
    // For these component receivers the correction body is identical to a ghost
    // and ignores external delta references. Their snapshot can still take space.
    virtual std::optional<size_t> independentCorrectionHalfwords()const{return {};}
    virtual uint32_t minimumNetworkBitSize()const=0;
    virtual void validate(net::NetworkBitReader&)const=0;
    virtual void receive(net::NetworkBitReader&,float time,bool initial)=0;
    virtual void predict(float time,uint32_t interpolation,uint32_t extrapolation)=0;
};
}

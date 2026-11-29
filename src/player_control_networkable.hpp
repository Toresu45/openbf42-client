// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "free_camera_networkable.hpp"
namespace bf {
struct ObjectFreeCameraNetworkServices;
// PlayerControlObjectNetworkable 0x985f. Nested PCO factory with the common
// network memory pool; this class has no baselines and contributes zero bits.
class PlayerControlNetworkable {
    FreeCameraNetworkMemory& memory_;
    uint8_t* allocation_;
    ObjectNetworkableBaseState state_;
    ObjectNode* object_=nullptr;
    uint32_t references_=1;
    explicit PlayerControlNetworkable(FreeCameraNetworkMemory&);
    void release();
public:
    static constexpr uint32_t classId=0x985f;
    ~PlayerControlNetworkable();
    PlayerControlNetworkable(const PlayerControlNetworkable&)=delete;
    static std::unique_ptr<PlayerControlNetworkable> attach(ObjectNode&,const std::string& declaration,
        const ObjectFreeCameraNetworkServices&);
    const ObjectNetworkableBaseState& state()const{return state_;}
    ObjectNode* object()const{return object_;}
    const NetworkableInfo* info()const{return state_.info;}
    uint16_t networkId()const{return state_.networkId;}
    void publishNetworkId(uint16_t id){state_.networkId=id;}
    uint32_t minimumNetworkBitSize()const{return 0;}
    float priority()const{return state_.priority;}
    void setGhostActive(bool value){state_.field0c=uint8_t(value);}
    int32_t& ownerPlayerId(){return state_.ownerPlayerId;}
    uint32_t references()const{return references_;}
};
}

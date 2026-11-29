// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "free_camera_networkable.hpp"
#include "network_simple_object140.hpp"
namespace bf {
struct ObjectFreeCameraNetworkServices;
struct VehicleRootPhysics;
struct DynamicPhysicsConstruction140;
class ArmorState;
struct SimpleObjectNetworkReceiveServices {
    // These must be the same direct components sampled by initialize().
    VehicleRootPhysics* body=nullptr;
    ArmorState* armor=nullptr;
    std::function<uint8_t()> framesBeforeSleep;
    std::function<void(uint8_t)> writeObjectField10a; // Linux object+102.
    DynamicPhysicsConstruction140* dynamicBody=nullptr;
};
// The root PCO takes SimpleObject's network class. Its owner ID belongs to
// this component, independent of the networkable installed on any child seat.
class SimpleObjectNetworkable {
    FreeCameraNetworkMemory& memory_;
    uint8_t* allocation_;
    uint8_t* update_=nullptr;
    ObjectNode* object_=nullptr;
    const VehicleRootPhysics* body_=nullptr;
    const DynamicPhysicsConstruction140* dynamicBody_=nullptr;
    const ArmorState* armor_=nullptr;
    std::optional<SimpleObjectNetworkReceiveServices> receive_;
    ObjectNetworkableBaseState state_;
    std::unique_ptr<SimpleObjectBaselineStorage> baseline_;
    std::optional<int32_t> previousInterpolation_,currentInterpolation_;
    std::optional<double> predictionTime_;
    explicit SimpleObjectNetworkable(FreeCameraNetworkMemory&);
    void initialize(ObjectNode&,const VehicleRootPhysics*,const ArmorState*);
    static std::unique_ptr<SimpleObjectNetworkable> attach(ObjectNode&,const std::string&,
        const ObjectFreeCameraNetworkServices&,const VehicleRootPhysics*,const DynamicPhysicsConstruction140*,const ArmorState*);
    net::SimpleObjectNetworkUpdate140 decodeReceive(net::NetworkBitReader&,
        const std::array<float,3>&,float,bool,bool,
        const std::optional<net::SimpleObjectBaselineReferences140>&)const;
public:
    static constexpr uint32_t classId=0x9858;
    SimpleObjectNetworkable(const SimpleObjectNetworkable&)=delete;
    ~SimpleObjectNetworkable();
    // A null body denotes a StaticPhysicsNode. Armor is the direct component.
    static std::unique_ptr<SimpleObjectNetworkable> attachRootPco(ObjectNode&,
        const std::string& declaration,const ObjectFreeCameraNetworkServices&,const VehicleRootPhysics*,const ArmorState*);
    static std::unique_ptr<SimpleObjectNetworkable> attachObject(ObjectNode&,
        const std::string& declaration,const ObjectFreeCameraNetworkServices&,DynamicPhysicsConstruction140*,ArmorState*);
    const ObjectNetworkableBaseState& state()const{return state_;}
    const SimpleObjectBaselineStorage& baseline()const{return *baseline_;}
    const ArmorState* directArmor()const{return armor_;}
    ObjectNode* object()const{return object_;}
    int32_t& ownerPlayerId(){return state_.ownerPlayerId;}
    int32_t ownerPlayerId()const{return state_.ownerPlayerId;}
    uint16_t networkId()const{return state_.networkId;}
    void publishNetworkId(uint16_t id){state_.networkId=id;}
    uint32_t minimumNetworkBitSize()const{return 10;} // 80d73c, despite 11-bit update mask.
    const NetworkableInfo* info()const{return state_.info;}
    float priority()const{return state_.priority;}
    void setCreateObjectFlag(uint8_t value){state_.field14=value;}
    void setGhostActive(bool value){state_.field0c=uint8_t(value);}
    net::SimpleObjectBaselineReferences140 controlBaseline()const;
    void bindReceiveServices(SimpleObjectNetworkReceiveServices);
    bool hasReceiveServices()const{return receive_.has_value();}
    void validateNetworkUpdate(net::NetworkBitReader&,const std::array<float,3>&,
        float timestampMilliseconds,bool initial,bool fullPrecision=false,
        const std::optional<net::SimpleObjectBaselineReferences140>& baseline={},
        std::optional<std::array<float,3>>* receivedVelocity=nullptr)const;
    void receiveNetworkUpdate(net::NetworkBitReader&,const std::array<float,3>&,
        float timestampMilliseconds,bool initial,bool fullPrecision=false,
        const std::optional<net::SimpleObjectBaselineReferences140>& baseline={},
        std::optional<float> debugExactTime={});
    void predictNetwork(float timestampMilliseconds,uint32_t interpolationMilliseconds,
        uint32_t extrapolationMilliseconds,uint32_t managerPredictionMode);
};
}

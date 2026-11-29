// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_part_networkable150.hpp"
namespace bf {
class ObjectSimpleOwner136;
class ObjectiveNetworkable161 final:public VehiclePartNetworkable150 {
    struct Sample {float time=0,completion=0;std::array<float,3> position{};};
    using Ring=std::array<Sample,16>;
    ObjectSimpleOwner136& owner_;
    FreeCameraNetworkMemory& memory_;
    uint8_t* allocation_;
    Ring* samples_=nullptr;
    ObjectiveNetworkable161(ObjectSimpleOwner136&,FreeCameraNetworkMemory&);
    static unsigned read(net::NetworkBitReader&,Sample&);
public:
    static constexpr uint32_t classId=0x9864;
    static std::unique_ptr<ObjectiveNetworkable161> attach(ObjectSimpleOwner136&,const ObjectFreeCameraNetworkServices&);
    ~ObjectiveNetworkable161() override;
    uint32_t minimumNetworkBitSize()const override{return 7;}
    void validate(net::NetworkBitReader&)const override;
    void receive(net::NetworkBitReader&,float time,bool initial) override;
    void predict(float,uint32_t,uint32_t) override {}
};
}

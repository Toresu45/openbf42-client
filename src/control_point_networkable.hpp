// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_part_networkable150.hpp"
namespace bf {
class ObjectSimpleOwner136;
class ControlPointNetworkable final:public VehiclePartNetworkable150 {
public:
    static constexpr uint32_t classId=0x9862;
    static std::unique_ptr<ControlPointNetworkable> attach(ObjectSimpleOwner136&,const ObjectFreeCameraNetworkServices&);
    ~ControlPointNetworkable() override;
    uint32_t minimumNetworkBitSize()const override{return 4;}
    void validate(net::NetworkBitReader&)const override;
    void receive(net::NetworkBitReader&,float,bool initial) override;
    void predict(float,uint32_t,uint32_t) override {}
private:
    struct Sample {int32_t team=-1;bool enabled=false;};
    using Ring=std::array<Sample,16>;
    ControlPointNetworkable(ObjectSimpleOwner136&,FreeCameraNetworkMemory&);
    static uint32_t read(net::NetworkBitReader&,Sample&);
    ObjectSimpleOwner136& owner_;
    FreeCameraNetworkMemory& memory_;
    uint8_t* allocation_=nullptr;
    Ring* samples_=nullptr;
};
}

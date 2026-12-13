// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_part_networkable150.hpp"
#include "object_spring151.hpp"
#include <bitset>
namespace bf {
class SpringNetworkable151 final:public VehiclePartNetworkable150 {
    struct Sample {
        float time=0;
        uint32_t reserved=0;
        std::array<float,3> position{},error{};
        float wheelSpeed=0;
    };
    using Ring=std::array<Sample,16>;
    static_assert(sizeof(Sample)==0x24);
    FreeCameraNetworkMemory& memory_;
    ObjectSpring151& spring_;
    uint8_t* allocation_;
    Ring* samples_=nullptr;
    std::bitset<16> hasWheelSpeed_;
    SpringNetworkable151(FreeCameraNetworkMemory&,ObjectNode&,ObjectSpring151&);
    static bool read(net::NetworkBitReader&,Sample&);
public:
    static constexpr uint32_t classId=0x985c;
    ~SpringNetworkable151();
    SpringNetworkable151(const SpringNetworkable151&)=delete;
    static std::unique_ptr<SpringNetworkable151> attach(ObjectNode&,const std::string&,
        const ObjectFreeCameraNetworkServices&,ObjectSpring151&);
    std::optional<size_t> independentCorrectionHalfwords()const override{return 0;}
    uint32_t minimumNetworkBitSize()const override{return 0;} // Inherited INetworkable slot +0x24, 0x80abfc.
    void validate(net::NetworkBitReader&)const override;
    void receive(net::NetworkBitReader&,float time,bool initial) override;
    void predict(float,uint32_t,uint32_t) override {} // 0x7aafc returns immediately.
};
}

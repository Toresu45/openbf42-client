// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_part_networkable150.hpp"
#include "object_firearm_life151.hpp"
namespace bf {
class FirearmNetworkable151 final:public VehiclePartNetworkable150 {
    struct Sample {int32_t active=0,count=0,reserved=0;};
    using Ring=std::array<Sample,16>;
    static_assert(sizeof(Ring)==0xc0);
    FreeCameraNetworkMemory& memory_;
    ObjectFirearmLife151& weapon_;
    uint8_t* allocation_;
    Ring* samples_=nullptr;
    FirearmNetworkable151(FreeCameraNetworkMemory&,ObjectNode&,ObjectFirearmLife151&);
    uint32_t read(net::NetworkBitReader&,Sample&)const;
public:
    static constexpr uint32_t classId=0x9861;
    ~FirearmNetworkable151();
    FirearmNetworkable151(const FirearmNetworkable151&)=delete;
    static std::unique_ptr<FirearmNetworkable151> attach(ObjectNode&,const std::string&,
        const ObjectFreeCameraNetworkServices&,ObjectFirearmLife151&);
    uint32_t minimumNetworkBitSize()const override{return 2;}
    std::optional<size_t> independentCorrectionHalfwords()const override{return 0;}
    void validate(net::NetworkBitReader&)const override;
    void receive(net::NetworkBitReader&,float,bool)override;
    void predict(float,uint32_t,uint32_t)override{} // 0x80aa04
};
}

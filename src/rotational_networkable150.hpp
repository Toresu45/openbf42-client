// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_part_networkable150.hpp"
#include "object_rotational149.hpp"
namespace bf {
class RotationalNetworkable150 final:public VehiclePartNetworkable150 {
    struct Sample {
        float time;
        std::array<float,3> speeds,angles;
        float pitchExcess;
        std::array<float,3> field20;
    };
    using Ring=std::array<Sample,16>;
    FreeCameraNetworkMemory& memory_;
    ObjectRotationalConstruction149& rotation_;
    const ObjectRotationalTemplate149& definition_;
    simd::float4x4 authored_;
    uint8_t* allocation_=nullptr;
    Ring* samples_=nullptr;
    unsigned enabled_=0;
    RotationalNetworkable150(FreeCameraNetworkMemory&,ObjectNode&,ObjectRotationalConstruction149&,
                            const ObjectRotationalTemplate149&);
    unsigned read(net::NetworkBitReader&,Sample&)const;
    void setPose(const std::array<float,3>& angles,const std::array<float,3>& speeds);
public:
    static constexpr uint32_t classId=0x9859;
    ~RotationalNetworkable150();
    RotationalNetworkable150(const RotationalNetworkable150&)=delete;
    static std::unique_ptr<RotationalNetworkable150> attach(ObjectNode&,const std::string&,
        const ObjectFreeCameraNetworkServices&,ObjectRotationalConstruction149&,const ObjectRotationalTemplate149&);
    std::optional<size_t> independentCorrectionHalfwords()const override{return 24;}
    uint32_t minimumNetworkBitSize()const override{return 7;}
    unsigned enabledFields()const{return enabled_;}
    void validate(net::NetworkBitReader&)const override;
    void receive(net::NetworkBitReader&,float time,bool initial) override;
    void predict(float time,uint32_t interpolation,uint32_t extrapolation) override;
};
}

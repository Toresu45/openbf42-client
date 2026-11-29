// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_part_networkable150.hpp"
#include "free_camera_networkable.hpp"
#include "networkable_info.hpp"
#include "object_engine149.hpp"
#include "object_rotational149.hpp"
namespace bf {
class EngineNetworkable150 final:public VehiclePartNetworkable150 {
public:
    static constexpr uint32_t classId=0x9863;
    // EngineNetworkable::init clears all sixteen 0x28-byte records.
    struct Sample {
        float time=0;
        bool running=false,disabled=false,braking=false;
        uint8_t padding=0;
        uint32_t gear=0,reserved=0;
        float feedback=0,rollSpeed=0,rollAngle=0,yawAngle=0,rpm=0,turn=0;
    };
    ~EngineNetworkable150();
    EngineNetworkable150(const EngineNetworkable150&)=delete;
    static std::unique_ptr<EngineNetworkable150> attach(ObjectNode&,const std::string&,
        const ObjectFreeCameraNetworkServices&,CarEngine&,ObjectRotationalConstruction149&,
        const ObjectRotationalTemplate149&);
    std::optional<size_t> independentCorrectionHalfwords()const override{return 16;}
    uint32_t minimumNetworkBitSize()const override{return 11;}
    const Sample& current()const{return samples_->at(state_.baselineIndex);}
    void validate(net::NetworkBitReader&)const override;
    void receive(net::NetworkBitReader&,float time,bool initial) override;
    void predict(float time,uint32_t interpolation,uint32_t extrapolation) override;
private:
    EngineNetworkable150(FreeCameraNetworkMemory&,ObjectNode&,CarEngine&,ObjectRotationalConstruction149&,
        const ObjectRotationalTemplate149&);
    unsigned read(net::NetworkBitReader&,Sample&)const;
    void apply(unsigned mask,const Sample&);
    FreeCameraNetworkMemory& memory_;
    CarEngine& drive_;
    ObjectRotationalConstruction149& rotation_;
    const ObjectRotationalTemplate149& definition_;
    uint8_t* allocation_=nullptr;
    using Ring=std::array<Sample,16>;
    Ring* samples_=nullptr;
};
}

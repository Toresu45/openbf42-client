// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_kit151.hpp"
#include "vehicle_part_networkable150.hpp"
namespace bf {
class KitNetworkable152 final:public VehiclePartNetworkable150 {
    struct Sample {
        float time=0;
        std::array<float,3> position{};
        std::array<float,4> quaternion{0,0,0,1};
        int32_t owner=-1;
        uint32_t reserved=0;
        bool enabled=true;
        int32_t team=-1;
    };
    using Ring=std::array<Sample,16>;
    static_assert(sizeof(Ring)==0x300);
    FreeCameraNetworkMemory& memory_;
    ObjectKitItem151& item_;
    const ObjectKitTemplate151& definition_;
    uint8_t* allocation_;
    Ring* samples_=nullptr;
    KitNetworkable152(FreeCameraNetworkMemory&,ObjectNode&,ObjectKitItem151&,const ObjectKitTemplate151&);
    unsigned read(net::NetworkBitReader&,Sample&)const;
public:
    static constexpr uint32_t classId=0x985e;
    ~KitNetworkable152();
    KitNetworkable152(const KitNetworkable152&)=delete;
    static std::unique_ptr<KitNetworkable152> attach(ObjectNode&,const std::string&,
        const ObjectFreeCameraNetworkServices&,ObjectKitItem151&,const ObjectKitTemplate151&);
    const ObjectKitItem151& item()const{return item_;}
    uint32_t minimumNetworkBitSize()const override{return 8;}
    std::optional<size_t> independentCorrectionHalfwords()const override{return 0;}
    void validate(net::NetworkBitReader&)const override;
    void receive(net::NetworkBitReader&,float time,bool initial)override;
    void predict(float,uint32_t,uint32_t)override{} // KitNetworkable::predict 0x6e978.
};
}

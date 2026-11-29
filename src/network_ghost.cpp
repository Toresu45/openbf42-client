// SPDX-License-Identifier: GPL-3.0-or-later
#include "network_ghost.hpp"
#include "network_read_error.hpp"
#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <utility>
namespace bf::net {
namespace {
float rawFloat(NetworkBitReader& bits) {
    static_assert(sizeof(float)==4&&std::numeric_limits<float>::is_iec559);
    const auto raw=bits.readUnsigned(32);float value;std::memcpy(&value,&raw,4);return value;
}
NetworkGhostPayload retain(NetworkBitReader& bits,size_t count) {
    auto bounded=bits.readSubstream(count);
    NetworkGhostPayload result;result.bitCount=count;result.bytes.resize((count+7)/8);
    bounded.readBits(result.bytes.data(),count);return result;
}
std::array<float,3> readCompressedVector(NetworkBitReader& source,
        const std::array<float,3>& reference,float precision,const std::array<unsigned,4>& widths) {
    auto bits=source;std::array<float,3> result{};
    const auto mode=bits.readUnsigned(2);
    if(mode==0)for(auto& value:result)value=rawFloat(bits);
    else {
        for(size_t i=0;i<3;++i)
            result[i]=std::fma(precision,float(bits.readSigned(widths[mode])),reference[i]);
    }
    source=bits;return result;
}
}
std::array<float,3> readNetworkCompressedVector(NetworkBitReader& source,
        const std::array<float,3>& reference,float precision) {
    return readCompressedVector(source,reference,precision,{32,20,16,12}); // BitStream table 0x91aaf0.
}
std::array<float,3> readNetworkHighCompressedVector(NetworkBitReader& source,
        const std::array<float,3>& reference,float precision) {
    return readCompressedVector(source,reference,precision,{32,12,10,8}); // BitStream table 0x91ab00.
}
float readNetworkSignedNormalized(NetworkBitReader& bits,unsigned width){
    if(width<1||width>32)throw std::invalid_argument("Invalid original normalized float width");
    const double maximum=width==32?4294967295.0:double((uint32_t(1)<<width)-1);
    const float normalized=float(double(bits.readUnsigned(width))/maximum);
    return float(2.0*double(normalized)-1.0);
}
std::array<float,4> readNetworkUnitQuaternion(NetworkBitReader& source,unsigned componentBits) {
    if(componentBits<1||componentBits>32)throw std::invalid_argument("Invalid quaternion component width");
    auto bits=source;std::array<float,4> result{};
    const bool negativeW=bits.readBool();
    for(size_t i=0;i<3;++i)result[i]=readNetworkSignedNormalized(bits,componentBits);
    const float yy=result[1]*result[1];
    const float xy=std::fma(result[0],result[0],yy);
    const float xyz=std::fma(result[2],result[2],xy);
    const float square=1.f-(xyz<1.f?xyz:1.f);
    result[3]=float(std::sqrt(double(square)));
    if(negativeW)result[3]=-result[3];
    source=bits;return result;
}
NetworkFreeCameraUpdate readNetworkFreeCameraUpdate(NetworkBitReader& source,
        const std::array<float,3>& compressionOrigin) {
    auto bits=source;NetworkFreeCameraUpdate result;
    result.mask=uint8_t(bits.readUnsigned(4));
    if(result.mask&2)result.position=readNetworkCompressedVector(bits,compressionOrigin,0.0005f);
    if(result.mask&1)result.orientation=readNetworkUnitQuaternion(bits,32);
    if(result.mask&4)result.cameraValue=bits.readSigned(8);
    if(result.mask&8)result.cameraFlag=bits.readBool();
    source=bits;return result;
}
NetworkGhostBatch readNetworkGhostStream(NetworkBitReader& source) {
    auto bits=source;const auto begin=bits.position();NetworkGhostBatch result;
    auto stage=NetworkReadFault::Stage::GhostStream;
    int id=-1;
    try {
    result.simulationFrame=bits.readUnsigned(32);
    const auto count=bits.readUnsigned(8);
    if(bits.readBool()) {
        stage=NetworkReadFault::Stage::ControlHeader;
        const auto countBits=bits.readUnsigned(12);
        auto controlBits=bits.readSubstream(countBits);
        NetworkGhostControl control;
        control.inputSequence=controlBits.readSigned(32);
        control.feedbackFlag=controlBits.readBool();
        control.compressionOrigin=readNetworkCompressedVector(controlBits,{},1.f);
        control.networkId=uint16_t(controlBits.readUnsigned(16));
        id=control.networkId;
        control.delta=controlBits.readBool();
        control.baselineIndex=uint8_t(controlBits.readUnsigned(3));
        control.state=retain(controlBits,controlBits.remainingBits());
        result.control=std::move(control);
    }
    result.records.reserve(count);
    for(unsigned i=0;i<count;++i) {
        stage=NetworkReadFault::Stage::GhostHeader;
        id=-1;
        NetworkGhostRecord record;
        const auto action=bits.readUnsigned(2);
        record.networkId=uint16_t(bits.readUnsigned(16));
        id=record.networkId;
        if(action==2)throw std::runtime_error("Original ghost action 2 is invalid");
        record.action=NetworkGhostRecord::Action(action);
        if(action==1) {
            record.initial=bits.readBool();
            const auto stateBits=bits.readUnsigned(11);
            record.state=retain(bits,stateBits);
        }
        result.records.push_back(std::move(record));
    }
    result.bitCount=bits.position()-begin;source=bits;return result;
    }catch(const NetworkReadError& error){throw error.at(stage,id);}
}
} // namespace bf::net

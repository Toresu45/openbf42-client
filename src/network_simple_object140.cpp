// SPDX-License-Identifier: GPL-3.0-or-later
#include "network_simple_object140.hpp"
#include <stdexcept>
namespace bf::net {
SimpleObjectNetworkUpdate140 readSimpleObjectNetworkUpdate140(NetworkBitReader& source,
        const SimpleObjectWireContext140& context){
    auto bits=source;SimpleObjectNetworkUpdate140 result;
    result.mask=uint16_t(bits.readUnsigned(11));
    const auto& refs=context.baseline;
    if(result.mask&2)result.position=readNetworkCompressedVector(bits,refs?refs->position:context.compressionOrigin,.0005f);
    if(result.mask&1)result.orientation=readNetworkUnitQuaternion(bits,context.fullPrecision?32:16);
    if(context.mobile){
        if(result.mask&4)result.linearVelocity=readNetworkCompressedVector(bits,refs?refs->linearVelocity:std::array<float,3>{},.001f);
        if(result.mask&0x20)result.linearAcceleration=readNetworkCompressedVector(bits,{},.0001f);
        if(result.mask&8)result.angularVelocity=readNetworkCompressedVector(bits,refs?refs->angularVelocity:std::array<float,3>{},.001f);
        if(result.mask&0x40)result.angularAcceleration=readNetworkCompressedVector(bits,{},.0001f);
        if(result.mask&0x100)result.friction=readNetworkCompressedVector(bits,{},.0001f);
        if(result.mask&0x200)result.rotationalFriction=readNetworkCompressedVector(bits,{},.0001f);
        if(result.mask&0x80)result.sleeping=bits.readBool();
    }
    if(context.maximumHitpoints&&(result.mask&0x10)){
        // readUnsigned(0,max): original width tests (2^n-1) >= max+1.
        // Preserve its power-of-two boundary and zero-width UINT_MAX case;
        // reject the nonterminating original shift loop at max in [INT32_MAX, UINT_MAX-1].
        const uint32_t range=*context.maximumHitpoints+1;
        unsigned width=0;
        if(range){
            if(range>uint32_t(INT32_MAX))throw std::runtime_error("Original Armor wire range does not terminate");
            do{++width;}while(((uint64_t(1)<<width)-1)<range);
        }
        result.hitpoints=bits.readUnsigned(width);
    }
    if(result.mask&0x400)result.objectField102=uint8_t(bits.readUnsigned(2));
    source=bits;return result;
}
}

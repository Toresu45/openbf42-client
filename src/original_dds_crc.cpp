// SPDX-License-Identifier: GPL-3.0-or-later
#include "original_dds_crc.hpp"
#include <algorithm>
#include <limits>

namespace bf::net {
DdsChecksumSpan selectOriginalDdsChecksumSpan(const uint8_t* data,size_t size,Dds2DAllocation allocation) {
    DdsChecksumSpan result;
    auto fail=[&](DdsChecksumSpan::Status status,const char* diagnostic){result.status=status;result.diagnostic=diagnostic;return result;};
    using Status=DdsChecksumSpan::Status;
    if(!data||size<128)return fail(Status::OriginalLoadRejected,"DDS header is truncated");
    auto u32=[&](size_t at){uint32_t value=0;for(unsigned i=0;i<4;++i)value|=uint32_t(data[at+i])<<(8*i);return value;};
    if(u32(0)!=0x20534444)return fail(Status::OriginalLoadRejected,"DDS signature is absent");
    const uint32_t width=u32(16),height=u32(12),mips=std::max(u32(28),1u);
    if(!width||!height)return fail(Status::OriginalLoadRejected,"DDS dimensions are zero");
    // TextureHandlerDDS::load queries the supplied destination's 2D interface.
    // With a 2D target it reads the first mip chain, irrespective of CAPS2/depth.
    if(!allocation.width||!allocation.height||allocation.mipCount>32||mips>32)
        return fail(Status::Unsupported,"Original destination allocation or bounded mip count is unavailable");
    uint32_t bits=0;bool compressed=false;
    switch(u32(84)) {
    case 0x31545844:bits=4;compressed=true;result.textureFormat=12;break;
    case 0x33545844:bits=8;compressed=true;result.textureFormat=14;break;
    case 0x35545844:bits=8;compressed=true;result.textureFormat=16;break;
    case 0x32545844:case 0x34545844:
        return fail(Status::OriginalLoadRejected,"Original DDS load rejects DXT2 and DXT4");
    default:
        bits=u32(88);
        if(bits==16) {
            const auto green=u32(96);
            if(green==0xf0)result.textureFormat=4;
            else if(green==0x3e0)result.textureFormat=5;
            else if(green==0x7e0)result.textureFormat=6;
            else return fail(Status::OriginalLoadRejected,"Original DDS16 format has an unsupported green mask");
        }else if(bits!=24&&bits!=32)
            return fail(Status::OriginalLoadRejected,"Original DDS format is unsupported");
        else result.textureFormat=bits==24?1:2;
    }
    uint32_t first=0;
    while(first<32&&(width>>first)!=allocation.width)++first;
    if(first==32||(height>>first)!=allocation.height)
        return fail(Status::OriginalLoadRejected,"DDS dimensions do not match the original texture allocation");
    result.firstSourceMip=first;
    if(!allocation.mipCount){result.status=Status::NoContribution;result.diagnostic="Original destination reports zero loaded mip levels";return result;}
    const auto end=std::min<uint32_t>(mips,first+allocation.mipCount);
    size_t offset=128;
    for(uint32_t mip=0;mip<end;++mip) {
        const uint32_t w=width>>mip,h=height>>mip;
        const uint64_t pixels=uint64_t(w)*h;
        if(pixels>std::numeric_limits<uint32_t>::max()/bits)
            return fail(Status::Unsupported,"Original DDS byte-count multiplication would overflow");
        uint64_t bytes=(pixels*bits)>>3;
        if(compressed&&(w<4||h<4)) {
            bytes=bits*2;
            if(w>4)bytes*=w>>2;
            if(h>4)bytes*=h>>2;
        }
        if(offset>size||bytes>size-offset)
            return fail(Status::OriginalLoadRejected,"DDS mip data is truncated");
        if(mip>=first) {
            result.offset=offset;result.size=size_t(bytes);result.selectedSourceMip=mip;
            result.status=Status::Selected;
        }
        offset+=size_t(bytes);
    }
    if(end<=first){result.status=Status::NoContribution;result.diagnostic="Original load reaches no destination mip";}
    return result;
}
}

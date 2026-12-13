// SPDX-License-Identifier: GPL-3.0-or-later
#include "dds.hpp"
#include "binary.hpp"
#include <array>
#include <algorithm>
namespace bf {
Image decodeDDS(const Bytes& bytes) {
    Reader r{bytes};demand(r.u32()==0x20534444 && r.u32()==124,"Not a DDS texture");
    auto headerFlags=r.u32();auto h=r.u32(),w=r.u32();auto pitch=r.u32();r.skip(52);
    demand(r.u32()==32,"Invalid DDS pixel format");auto flags=r.u32(),fourcc=r.u32(),bits=r.u32();
    uint32_t masks[4];for(auto& m:masks)m=r.u32();r.skip(20);
    demand(w>0 && h>0 && w<=8192 && h<=8192 && uint64_t(w)*h<=16777216,"DDS dimensions exceed limit");
    Image image{w,h,Bytes(size_t(w)*h*4)};
    if(!(flags&4)) {
        demand((flags&64) && (bits==16 || bits==24 || bits==32),"Unsupported uncompressed DDS format");
        size_t stride=(headerFlags&8)&&pitch ? pitch : size_t(w)*(bits/8);demand(stride>=size_t(w)*(bits/8),"Invalid DDS pitch");
        demand(stride<=bytes.size()/h && 128+stride*h<=bytes.size(),"Truncated DDS pixels");
        for(uint32_t y=0;y<h;++y)for(uint32_t x=0;x<w;++x) {
            size_t at=128+y*stride+x*(bits/8);uint32_t pixel=0;for(uint32_t i=0;i<bits/8;++i)pixel|=uint32_t(bytes[at+i])<<(i*8);
            for(int c=0;c<4;++c) {uint32_t mask=masks[c];uint8_t v=c==3?255:0;
                if(mask) {unsigned shift=0;while(!(mask&1)){mask>>=1;++shift;}demand((mask&(mask+1))==0,"Noncontiguous DDS mask");v=uint8_t(uint64_t((pixel>>shift)&mask)*255/mask);}
                image.rgba[(size_t(y)*w+x)*4+c]=v;
            }
        }
        return image;
    }
    bool dxt1=fourcc==0x31545844,dxt3=fourcc==0x33545844,dxt5=fourcc==0x35545844;
    demand(dxt1||dxt3||dxt5,"Unsupported DDS FourCC (supports DXT1/3/5)");
    size_t blockBytes=dxt1?8:16;r.need(size_t((w+3)/4)*((h+3)/4)*blockBytes);
    for(uint32_t by=0;by<h;by+=4)for(uint32_t bx=0;bx<w;bx+=4) {
        std::array<uint8_t,16> alpha;alpha.fill(255);
        if(dxt3)for(int i=0;i<8;++i){auto a=r.u8();alpha[i*2]=(a&15)*17;alpha[i*2+1]=(a>>4)*17;}
        if(dxt5) {
            uint8_t a[8];a[0]=r.u8();a[1]=r.u8();
            if(a[0]>a[1])for(int i=2;i<8;++i)a[i]=uint8_t(((8-i)*a[0]+(i-1)*a[1])/7);
            else {for(int i=2;i<6;++i)a[i]=uint8_t(((6-i)*a[0]+(i-1)*a[1])/5);a[6]=0;a[7]=255;}
            uint64_t codes=0;for(int i=0;i<6;++i)codes|=uint64_t(r.u8())<<(i*8);
            for(int i=0;i<16;++i)alpha[i]=a[(codes>>(i*3))&7];
        }
        uint16_t c0=r.u16(),c1=r.u16();uint8_t colors[4][4]={{0}};
        for(int i=0;i<2;++i){auto c=i?c1:c0;colors[i][0]=uint8_t(((c>>11)*255+15)/31);colors[i][1]=uint8_t((((c>>5)&63)*255+31)/63);colors[i][2]=uint8_t(((c&31)*255+15)/31);colors[i][3]=255;}
        for(int c=0;c<3;++c) {
            colors[2][c]=dxt1&&c0<=c1 ? (colors[0][c]+colors[1][c])/2 : (2*colors[0][c]+colors[1][c])/3;
            colors[3][c]=dxt1&&c0<=c1 ? 0 : (colors[0][c]+2*colors[1][c])/3;
        }
        colors[2][3]=255;colors[3][3]=dxt1&&c0<=c1?0:255;
        auto codes=r.u32();
        for(uint32_t y=0;y<4;++y)for(uint32_t x=0;x<4;++x) {
            if(bx+x>=w||by+y>=h)continue;
            auto i=y*4+x,code=(codes>>(i*2))&3;size_t at=(size_t(by+y)*w+bx+x)*4;
            for(int c=0;c<3;++c)image.rgba[at+c]=colors[code][c];image.rgba[at+3]=dxt1?colors[code][3]:alpha[i];
        }
    }
    return image;
}
std::vector<Image> decodeDDSMipmaps(const Bytes& bytes) {
    std::vector<Image> images{decodeDDS(bytes)};
    auto u32=[&](size_t at){Reader r{bytes};r.skip(at);return r.u32();};
    uint32_t flags=u32(8),count=flags&0x20000?u32(28):1;
    demand(count>=1&&count<=14,"Invalid DDS mip count");
    uint32_t w=images[0].width,h=images[0].height;
    bool compressed=u32(80)&4;uint32_t code=u32(84),bits=u32(88);
    auto size=[&](uint32_t width,uint32_t height,bool base) -> size_t {
        if(compressed)return size_t((width+3)/4)*((height+3)/4)*(code==0x31545844?8:16);
        size_t stride=base&&(flags&8)&&u32(20)?u32(20):size_t(width)*(bits/8);
        return stride*height;
    };
    size_t offset=128+size(w,h,true);
    for(uint32_t level=1;level<count;++level) {
        demand(w>1||h>1,"DDS mip chain extends beyond one pixel");
        w=std::max(w/2,1u);h=std::max(h/2,1u);size_t length=size(w,h,false);
        demand(offset<=bytes.size()&&length<=bytes.size()-offset,"Truncated DDS mip level");
        Bytes image(bytes.begin(),bytes.begin()+128);
        auto put=[&](size_t at,uint32_t value){for(unsigned i=0;i<4;++i)image[at+i]=uint8_t(value>>(8*i));};
        put(12,h);put(16,w);put(20,compressed?uint32_t(length):w*(bits/8));put(28,1);
        image.insert(image.end(),bytes.begin()+offset,bytes.begin()+offset+length);
        images.push_back(decodeDDS(image));offset+=length;
    }
    return images;
}
}

// SPDX-License-Identifier: GPL-3.0-or-later
#include "front_movie.hpp"
#include "front_movie_codec.h"
#include "binary.hpp"
#include <array>
#include <cmath>

namespace bf {
namespace {
uint32_t le32(const uint8_t* p) {
    return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);
}
void readBytes(std::istream& input,void* output,size_t size) {
    demand(bool(input.read(static_cast<char*>(output),std::streamsize(size))),"Incomplete Bink video");
}
}
struct FrontMovie::Impl {
    std::ifstream file;
    std::vector<uint32_t> offsets;
    Bytes packet;
    Image image;
    uint32_t tag,tracks,count;
    std::array<uint8_t,4> flags;
    double fps;
    int previous=-1;
    std::unique_ptr<BFMovieDecoder,decltype(&bfmovie_destroy)> decoder{nullptr,bfmovie_destroy};

    explicit Impl(const std::filesystem::path& path):file(path,std::ios::binary) {
        demand(bool(file),"Cannot open Bink movie");
        std::array<uint8_t,44> header;
        readBytes(file,header.data(),header.size());
        demand(header[0]=='B'&&header[1]=='I'&&header[2]=='K'&&
            std::string_view("bdfghik").find(char(header[3]))!=std::string_view::npos,"Unsupported Bink video version");
        tag=le32(header.data());
        const uint64_t fileSize=uint64_t(le32(header.data()+4))+8;
        count=le32(header.data()+8);image.width=le32(header.data()+20);image.height=le32(header.data()+24);
        const auto rate=le32(header.data()+28),scale=le32(header.data()+32);
        std::copy_n(header.begin()+36,4,flags.begin());tracks=le32(header.data()+40);
        demand(fileSize<=std::filesystem::file_size(path)&&fileSize<=UINT32_MAX&&
            count>0&&count<=1000000&&tracks<=256&&rate&&scale,"Invalid Bink movie header");
        demand(image.width&&image.height&&uint64_t(image.width)*image.height<=16777216,"Invalid Bink movie dimensions");
        fps=double(rate)/scale;
        const uint32_t table=44+(header[3]=='k'?4:0)+12*tracks;
        demand(uint64_t(table)+4*count<=fileSize,"Truncated Bink movie index");
        file.seekg(table);offsets.reserve(count+1);
        for(uint32_t i=0;i<count;++i) {
            uint8_t bytes[4];readBytes(file,bytes,4);
            uint32_t value=le32(bytes),at=value&~1u;
            demand(at>=table+4*count&&at<fileSize&&(i==0||at>(offsets.back()&~1u)),"Invalid Bink movie offset");
            offsets.push_back(i==0?value|1u:value);
        }
        offsets.push_back(uint32_t(fileSize)&~1u);
        image.rgba.resize(size_t(image.width)*image.height*4);
        restart();
    }
    void restart() {
        decoder.reset(bfmovie_create(image.width,image.height,tag,flags.data()));
        demand(bool(decoder),"Cannot create Bink video decoder");
    }
    void decode(uint32_t index,bool show) {
        const uint32_t at=offsets[index]&~1u,end=offsets[index+1]&~1u;
        uint32_t size=end-at;
        file.seekg(at);
        for(uint32_t i=0;i<tracks;++i) {
            demand(size>=4,"Truncated Bink channel");
            uint8_t bytes[4];readBytes(file,bytes,4);
            const auto audio=le32(bytes);
            demand(audio<=size-4,"Invalid Bink channel length");
            file.seekg(audio,std::ios::cur);size-=4+audio;
        }
        demand(size>0&&size<=64*1024*1024,"Invalid Bink video packet size");
        packet.resize(size);readBytes(file,packet.data(),size);
        demand(bfmovie_frame(decoder.get(),packet.data(),int(size),offsets[index]&1,
            show?image.rgba.data():nullptr)!=0,"Could not decode Bink frame");
    }
};
FrontMovie::FrontMovie()=default;
FrontMovie::~FrontMovie()=default;
double FrontMovie::duration()const{return impl_?double(impl_->count)/impl_->fps:0;}
bool FrontMovie::hasAudio()const{return impl_&&impl_->tracks!=0;}
void FrontMovie::close(){impl_.reset();error_.clear();}
bool FrontMovie::open(const std::filesystem::path& path) {
    close();
    try{impl_=std::make_unique<Impl>(path);return true;}
    catch(const std::exception& e){error_=e.what();return false;}
}
const Image* FrontMovie::frame(double elapsed) {
    if(!impl_||!std::isfinite(elapsed)||elapsed<0)return nullptr;
    try {
        auto& s=*impl_;
        const double position=std::fmod(elapsed,double(s.count)/s.fps)*s.fps;
        const int target=std::min(int(position),int(s.count)-1);
        if(target==s.previous)return nullptr;
        int first=target;
        while(first>0&&first!=s.previous+1&&!(s.offsets[first]&1))--first;
        if(first!=s.previous+1)s.restart();
        for(int i=first;i<=target;++i)s.decode(i,i==target);
        s.previous=target;return &s.image;
    }catch(const std::exception& e){error_=e.what();impl_.reset();return nullptr;}
}
}

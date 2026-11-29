// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vfs.hpp"
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <limits>
#include <optional>
#include <stdexcept>
namespace bf {
// LoadStat::getLoadPercent0x39294c. Unknown totals use the original cycling
// indicator; they are not an estimate of how much native work remains.
struct OriginalLoadStat {
    uint32_t loaded=0,total=0;
    float unknownPercent=0;
    bool finished=false;
    void reset(){loaded=total=0;unknownPercent=0;finished=false;}
    float percent(){
        if(finished)return 100;
        if(!total){unknownPercent+=4;if(unknownPercent>100)unknownPercent=0;return unknownPercent;}
        if(loaded>=total){total=loaded;return 100;}
        const float value=100.f*(float(loaded)/float(total));
        return value>95.f?100.f:value;
    }
};
// loadScreenCallBack0x5c15c0: reentry guard and one redraw per accepted
// callback, at most30Hz. There is no catch-up loop after a long file read.
struct OriginalLoadCallbackClock {
    float next=0;
    bool painting=false;
    bool begin(float now){if(painting||now<next)return false;painting=true;next=now+1.f/30;return true;}
    void end(){painting=false;}
};
// RenderSetup::enableLoadScreen0x5c19a4 reads exactly the first four LE bytes
// from the current game-level path. Trailing bytes are present in actual
// Iwo Jima/Stalingrad data and are not a format error. A truncated native
// statistics file has no usable total; do not use original unwritten bytes.
inline std::optional<uint32_t> decodeOriginalLoadCounter(const Bytes& bytes){
    if(bytes.size()<4)return {};
    return uint32_t(bytes[0])|(uint32_t(bytes[1])<<8)|(uint32_t(bytes[2])<<16)|(uint32_t(bytes[3])<<24);
}
inline std::optional<uint32_t> loadOriginalLoadCounter(Vfs& assets,const std::string& levelPrefix){
    const auto path=originalArchivePath(levelPrefix+"/loadcounter.dat");
    if(!assets.contains(path))return {};
    return decodeOriginalLoadCounter(assets.read(path));
}
// Native presentation policy requested by the user: one fill per load, with
// no unknown-size cycling. Progress advances ONLY with completed VFS reads;
// repaint/cadence does not advance it. A missing total stays0 until finish.
// Known totals preserve the original float division and strict95 threshold.
// Native counters are64-bit so repeated decoded reads cannot wrap at4GiB.
struct NativeLoadProgress {
    uint64_t loadedBytes=0,expectedBytes=0;
    bool finished=false;
    void reset(uint64_t expected=0){loadedBytes=0;expectedBytes=expected;finished=false;}
    void recordRead(uint64_t bytes){
        if(bytes>std::numeric_limits<uint64_t>::max()-loadedBytes)throw std::overflow_error("Native loading byte count overflow");
        loadedBytes+=bytes;
    }
    void finish(){finished=true;}
    float percent() const {
        if(finished)return 100;
        if(!expectedBytes)return 0;
        if(loadedBytes>=expectedBytes)return 100;
        const float value=100.f*(float(loadedBytes)/float(expectedBytes));
        return value>95.f?100.f:value;
    }
};
// App-cache statistics are a native format, separate from unchanged retail
// loadcounter.dat. Caller supplies a scope identity (pipeline version, mod,
// map/mode/settings and content metadata); mismatches never reuse a count.
// Cache failure is nonfatal and cannot turn a successful map load into error.
inline std::optional<uint64_t> readNativeLoadCounter(const std::filesystem::path& path,const std::string& identity){
    std::ifstream in(path,std::ios::binary);std::string magic,stored;unsigned version=0;uint64_t count=0;
    if(!(in>>magic>>version)||magic!="OPENBF42_LOAD_COUNTER"||version!=1||!(in>>std::quoted(stored))||stored!=identity)return {};
    std::string digits;if(!(in>>digits)||digits.empty()||digits.find_first_not_of("0123456789")!=std::string::npos)return {};
    for(char c:digits){const auto digit=uint64_t(c-'0');if(count>(std::numeric_limits<uint64_t>::max()-digit)/10)return {};count=count*10+digit;}
    in>>std::ws;if(!in.eof())return {};return count;
}
inline bool writeNativeLoadCounter(const std::filesystem::path& path,const std::string& identity,uint64_t count){
    std::error_code error;if(!path.parent_path().empty())std::filesystem::create_directories(path.parent_path(),error);if(error)return false;
    auto temporary=path;temporary+=".tmp";
    {std::ofstream out(temporary,std::ios::binary|std::ios::trunc);if(!out)return false;
        out<<"OPENBF42_LOAD_COUNTER 1\n"<<std::quoted(identity)<<'\n'<<count<<'\n';out.close();
        if(!out){std::filesystem::remove(temporary,error);return false;}}
    std::filesystem::rename(temporary,path,error);if(!error)return true;
    std::filesystem::remove(temporary,error);return false;
}
}

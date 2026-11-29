// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <AudioToolbox/AudioToolbox.h>
#include <crt_externs.h>
#include <cstdlib>
#include <cstring>
#include <string_view>

namespace bf {
// Keep the real queue, gain controls and clocks running for playback tests.
// Silencing complete PCM buffers affects this process alone.
inline bool silentTestAudio() {
    static const bool enabled=[] {
        if(const auto* mode=std::getenv("OPENBF42_TEST_SILENT"))
            return std::string_view(mode)=="1";
        const int count=*_NSGetArgc();
        for(int i=1;i<count;++i){
            const std::string_view option=(*_NSGetArgv())[i];
            if(option.substr(0,2)!="--")continue;
            if(option.find("audit")!=option.npos || option.find("check")!=option.npos ||
               option.find("snapshot")!=option.npos || option=="--infantry-encounter-frames")
                return true;
        }
        return false;
    }();
    return enabled;
}
inline OSStatus enqueueOutput(AudioQueueRef queue,AudioQueueBufferRef buffer) {
    if(silentTestAudio())std::memset(buffer->mAudioData,0,buffer->mAudioDataByteSize);
    return AudioQueueEnqueueBuffer(queue,buffer,0,nullptr);
}
}

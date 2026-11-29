// SPDX-License-Identifier: GPL-3.0-or-later
#include "audio_test_output.hpp"
#include <algorithm>
#include <array>
#include <cstdio>

// Capture exactly the PCM buffer that the application would have sent to Core Audio.
static bool silent;
OSStatus AudioQueueEnqueueBuffer(AudioQueueRef,AudioQueueBufferRef buffer,UInt32,
                                const AudioStreamPacketDescription*) {
    const auto* pcm=static_cast<const float*>(buffer->mAudioData);
    const bool valid=std::all_of(pcm,pcm+buffer->mAudioDataByteSize/sizeof(float),
        [](float sample){return sample==(silent?0.f:.75f);});
    return valid?noErr:kAudio_ParamError;
}
int main(int argc,char** argv) {
    silent=argc>1 && std::string_view(argv[1])=="silent";
    std::array<float,8> pcm;pcm.fill(.75f);
    AudioStreamPacketDescription packet{};
    AudioQueueBuffer buffer(pcm.data(),sizeof(pcm),&packet,0);
    buffer.mAudioDataByteSize=sizeof(pcm);
    if(bf::enqueueOutput(nullptr,&buffer)!=noErr)return 1;
    std::puts(silent?"Automated playback muted":"Ordinary playback retained");
    return 0;
}

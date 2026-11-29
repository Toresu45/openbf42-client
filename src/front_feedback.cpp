// SPDX-License-Identifier: GPL-3.0-or-later
#include "audio_test_output.hpp"
#include "front_feedback.hpp"
#include "gameplay_audio.hpp"
#include "binary.hpp"
#include <AudioToolbox/AudioToolbox.h>
#include <atomic>
#include <mutex>

namespace bf {
std::optional<unsigned> frontFeedbackPatch(std::string_view function) {
    // BfMenu::playMenu... passes the following patch indices to performance zero.
    static constexpr std::pair<std::string_view,unsigned> actions[]={
        // SpawnInterface callbacks call BfMenu::playHudSelectKit (0x42eed0)
        // or playMenuOk (0x42e754) on the same menu performance.
        {"Kit/OnKitSelect",4},{"Kit/ChangeKit",4},{"Kit/DoneSpawnInterface",5},
        {"Kit/CloseSpawnInterface",5},{"Suicide/Suicide",5},
        {"Sound/PlayMenuOk",5},{"Sound/PlayMenuCancel",6},{"Sound/PlayMenuCheck",7},
        {"Sound/PlayMenuHighLight",8},{"Sound/PlayMenuInvalid",9},{"Sound/PlayMenuUncheck",10},
        {"Sound/PlayMenuUnCheck",10},{"Sound/PlayMenuStartGame",11},
        {"Sound/PlayLoadMenuOk",5},{"Sound/PlayLoadMenuCancel",6},
        {"Sound/PlayLoadMenuHighLight",8},{"Sound/PlayLoadMenuStartGame",11}};
    for(auto [name,patch]:actions)if(name==function)return patch;
    return {};
}
struct FrontFeedback::Impl {
    static constexpr unsigned rate=44100,frames=256;
    std::mutex mutex;
    std::unique_ptr<GameplaySoundScene> scene;
    AudioQueueRef queue=nullptr;
    std::atomic<bool> stopping{true};
    std::string error;
    static void output(void* owner,AudioQueueRef q,AudioQueueBufferRef buffer){
        auto& self=*static_cast<Impl*>(owner);
        if(self.stopping.load())return;
        try{self.fill(q,buffer);}
        catch(const std::exception& e){
            std::lock_guard<std::mutex> lock(self.mutex);
            self.error=e.what();self.stopping=true;
            AudioQueueStop(q,false);
        }
    }
    void fill(AudioQueueRef q,AudioQueueBufferRef buffer){
        auto* data=static_cast<float*>(buffer->mAudioData);
        std::fill_n(data,2*frames,0.f);
        {
            std::lock_guard<std::mutex> lock(mutex);
            scene->update(float(frames)/rate,matrix_identity_float4x4);
            scene->mix(data,frames,rate);
        }
        buffer->mAudioDataByteSize=2*frames*sizeof(float);
        if(!stopping.load())demand(enqueueOutput(q,buffer)==noErr,"Could not queue menu feedback");
    }
    void stop(){
        stopping=true;
        if(queue){AudioQueueStop(queue,true);AudioQueueDispose(queue,true);queue=nullptr;}
        if(scene)scene->reset();
    }
    ~Impl(){stop();}
    void start(){
        AudioStreamBasicDescription format{};
        format.mSampleRate=rate;format.mFormatID=kAudioFormatLinearPCM;
        format.mFormatFlags=kAudioFormatFlagsNativeFloatPacked;
        format.mChannelsPerFrame=2;format.mFramesPerPacket=1;format.mBitsPerChannel=32;
        format.mBytesPerFrame=format.mBytesPerPacket=2*sizeof(float);
        demand(AudioQueueNewOutput(&format,output,this,nullptr,nullptr,0,&queue)==noErr,"Could not open menu feedback output");
        stopping=false;
        for(unsigned i=0;i<3;++i){
            AudioQueueBufferRef buffer=nullptr;
            demand(AudioQueueAllocateBuffer(queue,frames*format.mBytesPerFrame,&buffer)==noErr,"Could not allocate menu feedback");
            fill(queue,buffer);
        }
        demand(AudioQueueStart(queue,nullptr)==noErr,"Could not start menu feedback");
    }
};
FrontFeedback::FrontFeedback():impl_(std::make_unique<Impl>()){}
FrontFeedback::~FrontFeedback()=default;
bool FrontFeedback::configure(Vfs& v,float masterVolume){
    auto& s=*impl_;s.stop();s.scene.reset();s.error.clear();
    try{
        if(!std::isfinite(masterVolume)||masterVolume<=0)return true;
        GameplaySoundBank bank;
        bank.load(v,"menu/menusound.ssc","");
        SoundVolumeProfile levels;levels.global=std::clamp(masterVolume,0.f,1.f);
        s.scene=std::make_unique<GameplaySoundScene>(std::move(bank),[]{return arc4random_uniform(32768);},levels);
        return true;
    }catch(const std::exception& e){s.error=e.what();return false;}
}
bool FrontFeedback::play(std::string_view function){
    auto& s=*impl_;
    const auto patch=frontFeedbackPatch(function);
    if(!patch||!s.scene)return true;
    try{
        if(s.queue&&s.stopping.load())s.stop();
        {
            std::lock_guard<std::mutex> lock(s.mutex);
            GameplaySoundEvent e;e.performance="menu/menusound.ssc";e.patches={*patch};e.attachToListener=true;
            s.scene->event(e);
        }
        if(!s.queue)s.start();
        return true;
    }catch(const std::exception& e){s.stop();s.error=e.what();return false;}
}
void FrontFeedback::stop(){impl_->stop();}
std::string FrontFeedback::lastError()const{
    std::lock_guard<std::mutex> lock(impl_->mutex);return impl_->error;
}
}

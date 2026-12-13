// SPDX-License-Identifier: GPL-3.0-or-later
#include "network_content_textures132.hpp"
#include "network_effect_resources132.hpp"
#include "binary.hpp"
namespace bf::net {
NetworkContentTextureResources132::NetworkContentTextureResources132()
    :textures_({[this](const std::string& name){
        if(startupFiles_)return startupFiles_->exists(name);
        demand(runtime_!=nullptr,"Texture resources have no current original file manager");return runtime_->fileExists(name);
    },[this](const std::string& name){
        if(startupFiles_)return startupFiles_->open(name);
        demand(runtime_!=nullptr,"Texture resources have no current original file manager");return runtime_->readFile(name);
    }},[this](const NetworkTextureRequest& request,const Bytes& bytes){
        demand(runtime_!=nullptr,"Texture resources have no current checksum owner");
        auto& sums=runtime_->checksums();
        sums.ddsFinalLoadedMip(bytes.data()+request.span.offset,request.span.size);
        if(onDdsChecksumRead&&sums.ddsActive)onDdsChecksumRead(request,sums.ddsValue());
    }){}
void NetworkContentTextureResources132::withStartupFiles(const NetworkTextureFiles& files,const std::function<void()>& run){
    demand(!startupFiles_,"Startup file context already active");
    startupFiles_=&files;
    struct Restore{const NetworkTextureFiles*& current;~Restore(){current=nullptr;}} restore{startupFiles_};
    run();
}
void NetworkContentTextureResources132::bind(NetworkContentRuntime132& runtime){
    demand(runtime_==nullptr||runtime_==&runtime,"A resource owner cannot silently switch to another content runtime");runtime_=&runtime;
}
void NetworkContentTextureResources132::bindIngameMapResources(OriginalMenuTextureCache133* pictures,bool delayed,uint32_t group){
    demand(!pictures||&pictures->textures()==&textures_,"Ingame map must share the actual texture manager and checksum owner");
    ingameMap_=IngameMap{pictures,delayed,group};
}
AiStartupCommandResult NetworkContentTextureResources132::command(NetworkContentRuntime132& runtime,const AiStartupCommand& command){
    bind(runtime);
    const auto result=water_.command(textures_,command);
    if(result.status!=AiStartupCommandStatus::Unsupported)return result;
    return textures_.dispatchSettings(command);
}
bool NetworkContentTextureResources132::phase(NetworkContentRuntime132& runtime,NetworkJoinLoadPhase phase){
    bind(runtime);
    switch(phase){
    case NetworkJoinLoadPhase::ClearObjectTemplates:
        bindOriginalSpriteTextureCommands132(runtime.objects(),textures_);
        runtime.objects().loadFlareTexture=[this](const std::string& requested){
            if(!textures_.loadTexture(requested))return std::string{};
            return textures_.requests().back().file;
        };
        return true;
    case NetworkJoinLoadPhase::BeginLevelInit:textures_.setAlternativePathLocked(false);return true;
    case NetworkJoinLoadPhase::EndLevelInit:textures_.setAlternativePathLocked(true);return true;
    case NetworkJoinLoadPhase::PrecacheFlagTexture:
        // Game54fc80 calls TextureManager+a8 (22cffc): load flags_o and
        // release the caller reference. The cache retains its own reference.
        // A missing texture is not a failed engine phase in the original.
        textures_.loadTexture("texture/flags_o");return true;
    case NetworkJoinLoadPhase::InitializeIngameMap:
        if(!ingameMap_)return false;
        loadOriginalIngameMapResources135(ingameMap_->pictures,runtime.content().level.levelPath,ingameMap_->delayed,ingameMap_->group);return true;
    default:return false;
    }
}
}

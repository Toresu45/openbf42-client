// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network_content_runtime132.hpp"
#include "network_texture_loading132.hpp"
#include "network_startup_resources133.hpp"

namespace bf::net {
// Actual console resource consumers sharing one texture/shader cache. This
// does not certify initial menu cache history or missing geometry producers.
class NetworkContentTextureResources132 {
    NetworkContentRuntime132* runtime_=nullptr;
    NetworkTextureLoading textures_;
    OriginalWaterTextureResources water_;
    const NetworkTextureFiles* startupFiles_=nullptr;
    struct IngameMap {OriginalMenuTextureCache133* pictures;bool delayed;uint32_t group;};
    std::optional<IngameMap> ingameMap_;
public:
    // Bind the actual retained file/checksum owner before preceding menu calls.
    void bind(NetworkContentRuntime132&);
    // Optional offline audit of selected reads while the level DDS checksum is active.
    std::function<void(const NetworkTextureRequest&,uint32_t)> onDdsChecksumRead;
    NetworkContentTextureResources132();
    NetworkContentTextureResources132(const NetworkContentTextureResources132&)=delete;
    NetworkContentTextureResources132& operator=(const NetworkContentTextureResources132&)=delete;
    AiStartupCommandResult command(NetworkContentRuntime132&,const AiStartupCommand&);
    bool phase(NetworkContentRuntime132&,NetworkJoinLoadPhase);
    NetworkTextureLoading& textures(){return textures_;}
    void withStartupFiles(const NetworkTextureFiles&,const std::function<void()>&);
    // Explicit existing menu/context or explicit absent menu. Leaving this
    // unbound preserves the incomplete phase; no empty-cache default is made.
    // The caller retains the picture cache for every subsequent phase call.
    void bindIngameMapResources(OriginalMenuTextureCache133*,bool delayed,uint32_t group);
};
}

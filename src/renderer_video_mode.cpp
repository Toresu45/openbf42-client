// SPDX-License-Identifier: GPL-3.0-or-later
#include "renderer_video_mode.hpp"
#include "binary.hpp"
#include <cstddef>
#include <limits>
#include <utility>

namespace bf {
static_assert(sizeof(RendererVideoMode)==0x14);
static_assert(offsetof(RendererVideoMode,width)==0&&offsetof(RendererVideoMode,height)==4&&
    offsetof(RendererVideoMode,bitDepth)==8&&offsetof(RendererVideoMode,refreshRate)==12&&
    offsetof(RendererVideoMode,windowed)==16);

void RendererVideoModeTable::publishInventory(std::vector<RendererVideoMode> modes){
    demand(modes.size()<=size_t(std::numeric_limits<int32_t>::max()),
        "Renderer mode inventory exceeds the original signed active count");
    modes_=std::move(modes);
}
int32_t RendererVideoModeTable::originalFindVideoModeIndex(const RendererVideoMode& request){
    for(size_t i=0;i<modes_.size();++i){
        auto& mode=modes_[i];
        if(mode.width!=request.width||mode.height!=request.height||mode.bitDepth!=request.bitDepth)continue;
        if(request.refreshRate!=0&&mode.refreshRate!=request.refreshRate)continue;
        mode.windowed=request.windowed;
        return int32_t(i);
    }
    return -1;
}
void RendererVideoModeTable::originalPublishAppliedMode(int32_t index){
    // Retail has already dereferenced this table index while preparing the
    // presentation parameters. Reject that unsafe dependency before mutation.
    demand(index>=0&&size_t(index)<modes_.size(),"Cannot apply an absent original renderer video mode");
    selectedIndex_=index;
}
const RendererVideoMode& RendererVideoModeTable::currentVideoMode()const{
    demand(selectedIndex_>=0&&size_t(selectedIndex_)<modes_.size(),
        "Original renderer video-mode getter reached an absent selected mode");
    return modes_[size_t(selectedIndex_)];
}
std::array<uint32_t,2> RendererVideoModeTable::dimensions()const{
    const auto& mode=currentVideoMode();return {mode.width,mode.height};
}
}

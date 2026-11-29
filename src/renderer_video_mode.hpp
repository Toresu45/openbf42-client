// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace bf {
// A fully supplied mode record. Unlike retail VIDEOMODE's partial constructor,
// this has no default constructor that could fabricate width/height/depth.
struct RendererVideoMode {
    uint32_t width,height,bitDepth,refreshRate;
    uint8_t windowed;
    RendererVideoMode(uint32_t w,uint32_t h,uint32_t depth,uint32_t refresh,uint8_t inWindow)
        :width(w),height(h),bitDepth(depth),refreshRate(refresh),windowed(inWindow){}
};

// PCDX8Renderer's +a4 mode table, +a8 active count, and +ac selected index.
// Inventory must come from the actual ordered platform mode producer. This
// subgroup neither invents a mode nor claims window/device initialization.
class RendererVideoModeTable {
    std::vector<RendererVideoMode> modes_;
    int32_t selectedIndex_=0; // Constructor235e98; not a successful-init flag.
public:
    // Completed enumerateStoreDisplayModes output. Original table replacement
    // does not reset +ac. The platform inventory/conversion remains upstream.
    void publishInventory(std::vector<RendererVideoMode>);
    const auto& modes()const{return modes_;}
    int32_t selectedIndex()const{return selectedIndex_;}

    // 2363b8 (the Safe wrapper236398 adds no fallback): first exact W/H/depth,
    // refresh0 wildcard, write only the matching mode's raw windowed byte.
    // This lookup does NOT publish the selected index.
    int32_t originalFindVideoModeIndex(const RendererVideoMode&);

    // Only the +ac store at236668. Invoke at the applyVideoMode phase AFTER
    // present-parameter preparation and BEFORE depth/device queries. Later
    // failure must not implicitly roll this publication back. No device work
    // is implied by this explicit phase boundary.
    void originalPublishAppliedMode(int32_t index);

    // 236298: actual selected table entry, not the requested mode/window size.
    // Native guards reject the original empty-table/out-of-range dereference.
    const RendererVideoMode& currentVideoMode()const;
    std::array<uint32_t,2> dimensions()const;
};
}

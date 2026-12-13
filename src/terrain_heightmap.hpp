// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>

namespace bf {
struct HeightmapFormat {
    uint32_t side;
    unsigned bits;
};
// HeightMap::checkFileSize, 0x307258..0x3072d0.
inline std::optional<HeightmapFormat> originalHeightmapFormat(size_t bytes) {
    for(uint32_t side=1;side<4096;side*=2){
        const size_t count=size_t(side)*side;
        if(bytes==count)return HeightmapFormat{side,8};
        if(bytes==count*2)return HeightmapFormat{side,16};
    }
    return {};
}
}

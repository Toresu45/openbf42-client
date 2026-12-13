// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vfs.hpp"
#include <array>
#include <cstdint>
#include <vector>

namespace bf {
// CellMap constructor / loadRawFile, 0x64d034 / 0x64d8e0. Dimensions are
// MapPos bit counts supplied by the original AI setup, not terrain sampling.
struct AiCellMapLayout {
    uint32_t level=0, logPixelBits=0, cellBits=0, worldXBits=0, worldZBits=0;
    static AiCellMapLayout local(uint32_t level,uint32_t worldXBits,uint32_t worldZBits);
    static AiCellMapLayout strategicInfo(uint32_t vehicleLevel,uint32_t worldXBits,uint32_t worldZBits);
};

class AiCellMap {
    AiCellMapLayout layout_;
    std::vector<std::vector<uint32_t>> cells_;
    std::vector<uint32_t> references_;
public:
    static AiCellMap constructed(const AiCellMapLayout&);
    static AiCellMap decode(const Bytes&,const AiCellMapLayout&);
    static AiCellMap load(Vfs&,const std::string& path,const AiCellMapLayout&);
    // MapPos x/z, before level downsampling. Original getPixel has no bounds
    // check; this native API rejects invalid coordinates rather than reading OOB.
    uint32_t pixel(uint32_t x,uint32_t z) const;
    const AiCellMapLayout& layout() const {return layout_;}
    size_t cellCount() const {return references_.size();}
    size_t storedCellCount() const {return cells_.size();}
};

struct AiStrategicCell {
    // Only this first word is endian-swapped by StrategicMap::load. The
    // remaining 12 bytes retain the original packed representation.
    uint32_t word=0;
    std::array<uint8_t,12> packed{};
};
struct AiMapPosition {uint32_t x=0,layer=0,z=0;};
class AiStrategicMap {
    uint32_t xBits_=0,zBits_=0;
    std::vector<AiStrategicCell> cells_;
    AiCellMap info_;
public:
    static AiStrategicMap constructed(uint32_t vehicleLevel,uint32_t worldXBits,uint32_t worldZBits);
    static AiStrategicMap decode(const Bytes& cells,const Bytes& info,
        uint32_t vehicleLevel,uint32_t worldXBits,uint32_t worldZBits);
    static AiStrategicMap load(Vfs&,const std::string& pathPrefix,const std::string& name,
        uint32_t vehicleLevel,uint32_t worldXBits,uint32_t worldZBits);
    const AiStrategicCell& cell(uint32_t x,uint32_t z) const;
    // StrategicMap::getStrategicCellInfoCount / getPosition, 0x8e8878 / 0x8e88fc.
    unsigned positionCount(uint32_t x,uint32_t z,bool* cellFlag=nullptr) const;
    AiMapPosition position(uint32_t x,uint32_t z,unsigned index) const;
    const AiCellMap& info() const {return info_;}
    uint32_t width() const {return 1u<<xBits_;}
    uint32_t height() const {return 1u<<zBits_;}
};

// Caller supplies declarations in their original CON execution order. This is
// not an archive scanner and does not execute an alternate AI script dialect.
struct AiLocalMapDefinition {std::string name;uint32_t firstLevel=0,lastLevel=0;};
struct AiSearchTypeDefinition {std::string name;size_t map=0;uint32_t level=0;};
struct AiLocalMap {
    AiLocalMapDefinition definition;
    std::vector<AiCellMap> levels;
    const AiCellMap& level(uint32_t) const;
};
struct AiNavigationMaps {
    std::vector<AiLocalMap> local;
    std::vector<AiStrategicMap> strategic;
    static AiNavigationMaps load(Vfs&,const std::string& levelPrefix,
        uint32_t worldXBits,uint32_t worldZBits,
        const std::vector<AiLocalMapDefinition>&,const std::vector<AiSearchTypeDefinition>&,
        std::string* missingStrategicFile=nullptr);
};
}

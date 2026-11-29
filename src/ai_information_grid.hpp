// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_runtime_lifecycle.hpp"
#include "ai_spawn_selection.hpp"
#include <list>
namespace bf {
struct AiGridFrustum;
struct AiInformationGridProviders {
    const AiInformationHandles& handles;
    std::function<const AiSpawnWorldPosition&(void*)> position;
    std::function<float(void*)> largestRadius; // zero when IPIPhysical absent
    // Information virtual+8 is getInformationSort (return ignored), called
    // only by updatePosition. It is NOT InformationReal::setTime.
    std::function<void(void*)> update;
};
class AiInformationGrid {
    struct Record {uint32_t handle=0;AiSpawnPosition position{};float radius=0;};
    struct Bounds {int x0,x1,z0,z1;bool operator==(const Bounds&)const;};
    int width_,height_;AiSpawnPosition origin_,extent_;
    AiInformationGridProviders providers_;
    std::map<uint32_t,std::unique_ptr<Record>> records_;
    std::vector<std::list<Record*>> cells_;
    Bounds bounds(AiSpawnPosition, AiSpawnPosition)const;
    Bounds bounds(const Record&)const;
    void insertCells(Record&);
    void removeCells(Record&,const Bounds&);
    void moveRecord(Record&,void*);
    void addNew(uint32_t,void*,const AiSpawnWorldPosition&,float);
public:
    using Predicate=std::function<bool(void*)>;
    AiInformationGrid(int width,int height,AiSpawnPosition origin,AiSpawnPosition extent,AiInformationGridProviders);
    void addInfo(uint32_t);
    void updatePosition(uint32_t);
    void addAndUpdatePosition(uint32_t);
    void removeInfo(uint32_t);
    // Recovered safeRemoveInfo(handle,NULL): absent succeeds; present removes.
    // The distinct non-null predicate overload is not admitted here.
    void safeRemoveInfo(uint32_t);
    // Append; never clear the caller's vector. Radius query validates handles
    // but leaves stale records installed; filtered getAll removes stale ones.
    void withinCircle(AiSpawnPosition,float,std::vector<uint32_t>&,const Predicate& include={})const;
    // Original rectangle query uses inclusive bounding-square overlap, in the
    // same cell/list order as the circle query. Does not normalize corners.
    void withinRectangle(AiSpawnPosition low,AiSpawnPosition high,std::vector<uint32_t>&,const Predicate& include={})const;
    void withinFrustum(const AiGridFrustum&,std::vector<uint32_t>&,const Predicate& include={})const;
    void allInformation(std::vector<uint32_t>&,const Predicate& include={},const Predicate& remove={});
    size_t size()const{return records_.size();}
};
// Original BFEnvironment radius adapter: neutral grid first, then side grid;
// duplicates across those two grids are retained. The original area method
// supplies primary-grid=true and a NULL predicate despite its method name.
void originalAiKnownEmptyVehicleQuery(AiInformationGrid& neutralPrimary,AiInformationGrid& sidePrimary,
    AiSpawnPosition areaPosition,float vehicleSearchRadius,std::vector<uint32_t>& output);
}

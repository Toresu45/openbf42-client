// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_graph.hpp"
#include <array>
#include <map>
#include <optional>
#include <set>
namespace bf {
struct AiMobilePortalServices;
struct PortalPassingDefinition {
    // SimpleObjectTemplate constructor0x199e50; ordered CON setters override.
    bool enabled=false;
    simd::float3 coordinate={0,0,0};
    static PortalPassingDefinition fromProperties(const std::map<std::string,std::string>&);
};
struct PortalEvent {
    unsigned type=0; // enter0, leave1
    ObjectNode* object=nullptr;
    ObjectNode* sector=nullptr;
    uint32_t portal=0;
};
using PortalCallback=std::function<void(const PortalEvent&)>;
struct PortalIntersection {
    uint32_t portal=0;
    simd::float3 normal{},position{};
    float order=0; // Original IPortalCollider output, NOT recomputed distance.
};
struct PortalGeometryServices {
    // ObjectManager virtual+44, including PortalObjectsPred (ISector present).
    // Result order/duplicates must be the actual manager's; no generic grid or
    // sorted replacement. Start is the prior point, delta may start after exit.
    std::function<std::vector<ObjectNode*>(simd::float3,simd::float3)> querySectors;
    // Original getPortalMesh + IPortalCollider+0xc. False means the reversed
    // existing-sector trace; true means candidate entry. Nullopt is a real miss.
    std::function<std::optional<PortalIntersection>(ObjectNode&,simd::float3,simd::float3,bool)> firstIntersection;
};
// Owns actual object-generation components. Actor/sector ObjectNodes outlive
// their registrations. Pointer-key sets preserve original identity ordering;
// no object names, team filters, root substitutions or initial sector guesses.
class PortalManager {
    using Callbacks=std::array<std::map<const void*,PortalCallback,std::less<const void*>>,2>;
    struct Passing {simd::float3 coordinate,previous;ObjectNode* sector=nullptr;Callbacks callbacks;};
    struct Sector {std::set<ObjectNode*> objects;Callbacks callbacks;};
    std::map<ObjectNode*,Passing> passing_;
    std::map<ObjectNode*,Sector> sectors_;
    Callbacks global_;
    bool updating_=false;
    void mutableMap()const;
    static void subscribe(Callbacks&,unsigned,const void*,PortalCallback);
    static void unsubscribe(Callbacks&,unsigned,const void*);
    static void broadcast(Callbacks&,const PortalEvent&);
public:
    void registerPassing(ObjectNode&,simd::float3 authoredCoordinate);
    void unregisterPassing(ObjectNode&);
    void registerSector(ObjectNode&);
    void unregisterSector(ObjectNode&);
    bool hasPassing(ObjectNode&)const;
    bool hasSector(ObjectNode&)const;
    ObjectNode* sector(ObjectNode&)const; // Missing Passing and null sector => null.
    simd::float3 coordinate(ObjectNode&)const;
    simd::float3 previousPosition(ObjectNode&)const;
    // Appends in pointer-set order, like Sector::getObjects; never clears out.
    void appendSectorObjects(ObjectNode&,std::vector<ObjectNode*>& out)const;
    size_t passingCount()const{return passing_.size();}
    size_t sectorCount()const{return sectors_.size();}
    void subscribeGlobal(unsigned,const void* callbackIdentity,PortalCallback);
    void unsubscribeGlobal(unsigned,const void* callbackIdentity);
    bool subscribePassing(unsigned,ObjectNode&,const void* callbackIdentity,PortalCallback);
    bool unsubscribePassing(unsigned,ObjectNode&,const void* callbackIdentity);
    bool subscribeSector(unsigned,ObjectNode&,const void* callbackIdentity,PortalCallback);
    bool unsubscribeSector(unsigned,ObjectNode&,const void* callbackIdentity);
    // 0x632a8: dt is not consumed. Missing crossing providers reject BEFORE
    // iteration/state changes. Registration alone never implies no crossings.
    void update(float seconds,const PortalGeometryServices&);
    AiMobilePortalServices mobileServices();
};
}

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_schedule.hpp"
namespace bf {
// ObjectManager's four cullers. Initialization parameters and object/geometry
// construction remain caller-supplied. Flag hooks can drive registration.
class ObjectGridRouting {
public:
    ObjectGridRouting(GridUpdateSchedule& schedule,BinSphereGrid& collisionBinary,
        QuadSphereGrid& collisionQuad,BinSphereGrid& otherBinary,QuadSphereGrid& otherQuad);
    void add(GridUpdateEntry&);
    void update(GridUpdateEntry&);
    void remove(GridUpdateEntry&);
    // Registration only inserts into the original ID maps. It does not insert
    // into a culler or enqueue a refresh. Duplicate IDs keep the first entry.
    void registerObject(GridUpdateEntry&);
    void unregisterObject(GridUpdateEntry&); // Culler removal precedes map erasure.
    // Connect only the node's refresh/addGrid/removeGrid hooks. Caller keeps
    // this router and entry alive and stable; name/update hooks are preserved.
    // Does not register, initialize, enqueue or alter flags by itself.
    void bindFlagRouting(GridUpdateEntry&);
    std::map<uint32_t,GridUpdateEntry*> collisionObjects,otherObjects;
    GridUpdateCalls calls(); // No AI implementation; caller supplies AI callback if needed.
private:
    struct Route {BinSphereGrid* binary;QuadSphereGrid* quad;};
    GridUpdateSchedule& schedule;
    BinSphereGrid& collisionBinary;QuadSphereGrid& collisionQuad;
    BinSphereGrid& otherBinary;QuadSphereGrid& otherQuad;
    Route route(uint32_t flags);
};
}

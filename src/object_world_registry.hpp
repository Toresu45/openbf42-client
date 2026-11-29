// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_identity_registry.hpp"
#include "object_routing.hpp"
namespace bf {
struct ObjectWorldGridParameters {
    simd::float3 center;
    float ignoredFirstScalar,minimumRadius,extent;
    bool square; // Original logs unequal extents but continues initialization.
};
ObjectWorldGridParameters originalObjectWorldGridParameters(simd::float2 minimum,simd::float2 maximum);
uint32_t originalObjectNameHash(const std::string&);
struct ObjectWorldObjectBindings {
    std::function<float()> radius; // Actual derived getBoundingRadius, not AI radius.
    std::function<std::string()> name; // Actual IObject name, not template name.
    uintptr_t aiObject=0; // Actual optional direct AI identity (+0x58).
    std::function<void(float,uint32_t)> update={}; // Recovered handleUpdate for this concrete owner.
};
struct ObjectWorldRegistryServices {
    // Original _stricmp uses the runtime locale table. Required only when
    // comparing a name bucket entry; no guessed canonicalization is supplied.
    std::function<bool(const std::string&,const std::string&)> namesEqual;
    std::function<void(uintptr_t)> updateAI; // Actual AIMain updateAIObject boundary.
};
// Owns the recovered registration maps, per-object culler handles and four
// cullers. Shares the ONE original identity/refresh owner. It does not construct
// IObjects, schedule frames, implement response physics or infer level bounds.
// Bound ObjectNodes/identity records and services outlive this owner. Destruction
// restores prior callbacks, frees native stores, and is not retail world teardown.
class ObjectWorldRegistry {
    struct Impl;std::unique_ptr<Impl> impl;
public:
    ObjectWorldRegistry(ObjectIdentityRegistry&,ObjectWorldGridParameters,ObjectWorldRegistryServices={});
    ~ObjectWorldRegistry();
    ObjectWorldRegistry(const ObjectWorldRegistry&)=delete;
    ObjectWorldRegistry& operator=(const ObjectWorldRegistry&)=delete;
    // Bind after the actual base identity registration, before derived init.
    // Binding itself does not register with grids, queue, names or update maps.
    GridUpdateEntry& bind(ObjectIdentityEntry&,ObjectWorldObjectBindings);
    // Native binding storage cleanup after the original object destructor has
    // removed every manager registration. This does not replace that teardown.
    void unbindAfterObjectDeletion(ObjectNode&);
    GridUpdateEntry& entry(ObjectNode&);
    void drainGrid();
    bool gridInitialized()const;
    const BinSphereGrid& collisionBinary()const;
    QuadSphereGrid& collisionQuad();
    const BinSphereGrid& otherBinary()const;
    QuadSphereGrid& otherQuad();
    const std::map<uint32_t,GridUpdateEntry*>& collisionObjects()const;
    const std::map<uint32_t,GridUpdateEntry*>& otherObjects()const;
    const std::map<uint32_t,ObjectNode*>& updateObjects()const;
    ObjectNode* namedObject(const std::string&)const;
    // ObjectManager::updateObjects advances the ID iterator before each call,
    // filters disabled objects and frequency, then flushes deferred removals.
    void dispatchObjectUpdate(ObjectNode&,float seconds,uint32_t updateFlags);
    void dispatchRegisteredUpdates(uint32_t frequency,float seconds,uint32_t updateFlags);
    void beginUpdateRegistrationPass();
    void finishUpdateRegistrationPass();
    bool updateRegistrationPassActive()const;
    size_t deferredUpdateRemovals()const;
};
}

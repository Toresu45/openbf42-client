// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <functional>
#include <map>
namespace bf {
struct ObjectNode;
class ObjectSimpleOwner136;
class ObjectWorldRegistry;
class ParticleScene;
class RemoteVehicleEffects180 {
    uint64_t tick_=0;
    std::map<uint32_t,uint64_t> active_;
public:
    void update(const ObjectWorldRegistry&,const std::function<ObjectSimpleOwner136*(ObjectNode&)>&,ParticleScene&);
};
}

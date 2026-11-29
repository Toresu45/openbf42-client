// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "simple_object_networkable.hpp"
#include "player_control_networkable.hpp"
#include "engine_networkable150.hpp"
#include "projectile_networkable143.hpp"
#include "soldier_networkable151.hpp"
#include "object_simple_owner136.hpp"
namespace bf {
std::optional<ObjectNetworkableClassInfo> originalClientNetworkClass150(uint32_t id);
// Common engine component factory for ordered precache AND live remote objects.
// Owners and pools are actual level/game owners, never fabricated server IDs.
class ObjectNetworkComponents143 {
    ObjectFreeCameraNetworkServices services_;
    std::function<uint8_t()> framesBeforeSleep_;
    std::function<ObjectSimpleOwner136*(ObjectNode&)> owner_;
    std::map<ObjectNode*,std::unique_ptr<SimpleObjectNetworkable>> simple_;
    std::map<ObjectNode*,std::unique_ptr<VehiclePartNetworkable150>> parts_;
    std::map<ObjectNode*,std::unique_ptr<PlayerControlNetworkable>> positions_;
    std::map<ObjectNode*,std::unique_ptr<ProjectileNetworkable143>> projectiles_;
    std::map<ObjectNode*,std::unique_ptr<SoldierNetworkable151>> soldiers_;
public:
    ObjectNetworkComponents143(ObjectFreeCameraNetworkServices,
        std::function<ObjectSimpleOwner136*(ObjectNode&)>,std::function<uint8_t()> framesBeforeSleep);
    void construct(ObjectNode&);
    void remove(ObjectNode&);
    void advanceProjectileMessages(float);
    void unregisterKitWeapon(ObjectNode&)const;
    bool present(ObjectNode&)const;
    SimpleObjectNetworkable* simple(ObjectNode&)const;
    PlayerControlNetworkable* position(ObjectNode&)const;
    VehiclePartNetworkable150* vehiclePart(ObjectNode&)const;
    ProjectileNetworkable143* projectile(ObjectNode&)const;
    SoldierNetworkable151* soldier(ObjectNode&)const;
};
}

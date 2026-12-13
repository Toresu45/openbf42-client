// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_bot_runtime.hpp"
#include "scene.hpp"
namespace bf {
// The owned slot table inside AICollisionHandler, not its singleton or the
// separate hit/damage dispatch. Projectile objects remain owned by the world.
// Constructor leaves pointer, passed byte, distance and height unwritten.
struct AiBotProjectileSlot {
    std::optional<ObjectNode*> projectile;
    bool active=false;
    std::optional<bool> passed;
    V3 before{},after{},start{},target{};
    std::optional<float> targetDistanceSquared,maximumHeight;
};
class AiBotProjectileSlots {
    std::vector<std::unique_ptr<AiBotProjectileSlot>> slots_;
    std::function<V3(const ObjectNode&)> position_;
    AiBotProjectileSlot& mutableSlot(unsigned);
public:
    // Original settings getter is read once. The position service is the
    // actual IObject absolute-position getter, read twice when adding a shot.
    AiBotProjectileSlots(const std::function<int32_t()>& maximumBots,
        std::function<V3(const ObjectNode&)> absolutePosition);
    ~AiBotProjectileSlots();
    AiBotProjectileSlots(const AiBotProjectileSlots&)=delete;
    AiBotProjectileSlots& operator=(const AiBotProjectileSlots&)=delete;
    size_t size()const{return slots_.size();}
    const AiBotProjectileSlot& slot(unsigned)const;
    void add(unsigned,ObjectNode&,V3 target);
    void update();
    void remove(unsigned);
    void reset(); // Clears two flags, retaining all other fields.
    void removeAll(); // Deletes/reconstructs slots, distinct from reset.
    bool passedPoint(unsigned)const;
    float maximumHeight(unsigned)const;
    // Binds existing BotMain plan feedback without inventing sampled points.
    std::optional<AiPassedProjectile> passedProjectile(unsigned)const;
    // Plan-only read. Retain both possible effects when a fresh record has
    // an unwritten passed byte. The direct collision getter stays strict.
    std::optional<AiPassedProjectile> readForPlan(unsigned,AiBotProjectileMemory&);
};
}

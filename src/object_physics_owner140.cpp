// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_physics_owner140.hpp"
#include "binary.hpp"
namespace bf {
void ObjectPhysicsRegistry140::add(ObjectPhysicsRegistration140& entry){
    demand(bool(entry.mobile),"PhysicsNodeManager requires its actual getIsMobile virtual");
    if(!entry.mobile())return;
    demand(!entry.position&&!entry.registry,"Native guard: repeated mobile PhysicsNode registration");
    // 37660 inserts before the current first node, then saves the new first
    // list-node pointer to IPhysicsNode +4. Manager iteration is newest first.
    nodes_.push_front(&entry);entry.position=nodes_.begin();entry.registry=this;
}
void ObjectPhysicsRegistry140::remove(ObjectPhysicsRegistration140& entry){
    demand(bool(entry.mobile),"PhysicsNodeManager requires its actual getIsMobile virtual");if(!entry.mobile())return;
    demand(entry.registry==this&&entry.position&&**entry.position==&entry,"Native guard: unregistered mobile PhysicsNode removal");
    nodes_.erase(*entry.position);entry.position.reset();entry.registry=nullptr;
}
PointPhysicsConstruction140::PointPhysicsConstruction140(uint8_t frames):sleepiness(frames){registration.mobile=[]{return true;};}

DynamicPhysicsConstruction140::DynamicPhysicsConstruction140(uint8_t frames):sleepiness(frames){registration.mobile=[]{return true;};}
void originalConstructDynamicPhysics140(ObjectNode& object,std::unique_ptr<DynamicPhysicsConstruction140>& slot,const DynamicPhysicsServices140& s){
    demand(!slot&&s.registry&&s.framesBeforeSleep&&s.drag&&s.mass&&s.dragOffset&&s.centerOfMassOffset&&s.inertiaModifier,
        "Dynamic PhysicsNode needs original shared manager and live template properties");
    slot=std::make_unique<DynamicPhysicsConstruction140>(s.framesBeforeSleep());slot->owner=&object;
    ++slot->references; // Composite direct IPhysicsNode component retains factory result.
    object.updateFlags(8);
    slot->drag=s.drag();slot->dragOffset=s.dragOffset();slot->mass=s.mass();
    slot->centerOfMassOffset=s.centerOfMassOffset();slot->inertiaModifier=s.inertiaModifier();
    s.registry->add(slot->registration);
}
void originalRemoveDynamicPhysics140(std::unique_ptr<DynamicPhysicsConstruction140>& slot,ObjectPhysicsRegistry140& registry){
    if(!slot)return;if(slot->registration.position)registry.remove(slot->registration);
    demand(slot->references==2,"Dynamic PhysicsNode direct/factory reference ownership changed");slot->references-=2;slot.reset();
}
void originalConstructPointPhysics143(ObjectNode& object,std::unique_ptr<PointPhysicsConstruction140>& slot,const DynamicPhysicsServices140& s){
    demand(!slot&&s.registry&&s.framesBeforeSleep&&s.drag&&s.mass&&s.dragOffset&&s.inertiaModifier,
        "Point PhysicsNode needs original shared manager and live template properties");
    slot=std::make_unique<PointPhysicsConstruction140>(s.framesBeforeSleep());slot->owner=&object;
    ++slot->references;object.updateFlags(8);
    slot->drag=s.drag();(void)s.dragOffset(); // Point virtual+88 is a no-op.
    slot->mass=s.mass();(void)s.inertiaModifier(); // Point virtual+ac is a no-op.
    // The point branch never calls the center-of-mass-offset setter.
    s.registry->add(slot->registration);
}
void originalRemovePointPhysics143(std::unique_ptr<PointPhysicsConstruction140>& slot,ObjectPhysicsRegistry140& registry){
    if(!slot)return;if(slot->registration.position)registry.remove(slot->registration);
    demand(slot->references==2,"Point PhysicsNode direct/factory reference ownership changed");slot->references-=2;slot.reset();
}
}

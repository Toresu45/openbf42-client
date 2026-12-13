// SPDX-License-Identifier: GPL-3.0-or-later
#include "player_control_networkable.hpp"
#include "object_free_camera_owner.hpp"
#include "networkable_info.hpp"
namespace bf {
PlayerControlNetworkable::PlayerControlNetworkable(FreeCameraNetworkMemory& memory)
    :memory_(memory),allocation_(memory.allocateObject(0x4c)){
    state_.pooledRelease=uint8_t(memory.currentBlockSize()>0x34);
}
PlayerControlNetworkable::~PlayerControlNetworkable(){if(allocation_)memory_.releaseObject(allocation_,state_.pooledRelease!=0);}
void PlayerControlNetworkable::release(){
    demand(references_!=0,"PCO networkable released after deleting destructor");
    if(--references_==0){memory_.releaseObject(allocation_,state_.pooledRelease!=0);allocation_=nullptr;}
}
std::unique_ptr<PlayerControlNetworkable> PlayerControlNetworkable::attach(ObjectNode& node,const std::string& declaration,
    const ObjectFreeCameraNetworkServices& services){
    demand(node.parent&&node.templateClass==playerControlTemplateClass,"Nested PCO network factory requires its actual placed object");
    if(declaration.empty())return {};
    demand(bool(services.infoManager),"Missing NetworkableInfo manager association for PCO initialization");
    if(!services.infoManager())return {};
    demand(bool(services.classInfo),"Missing actual PCO ClassManager lookup");
    auto registered=services.classInfo(classId);
    if(!registered)return {};
    demand(registered->classId==classId&&registered->factoryAddress==0x80bda8,"PCO network class has an unrecognized factory");
    demand(services.memory,"Missing shared NetworkableBase pool for PCO creation");
    std::unique_ptr<PlayerControlNetworkable> value(new PlayerControlNetworkable(*services.memory));
    // Factory IID_INetworkable is supported. init stores the object and the
    // normalized INetworkableObject interface at +3c and +18, without a baseline.
    value->object_=&node;value->state_.objectInterfacePublished=true;
    auto* manager=services.infoManager();demand(manager,"NetworkableInfo manager disappeared during PCO initialization");
    value->state_.info=manager->getInfo(declaration);
    if(!value->state_.info){value->release();return {};}
    value->state_.priority=value->state_.info->priority();
    ++value->references_; // BObject setComponent retains the actual networkable.
    value->release(); // Original factory reference is dropped after attachment.
    return value;
}
}

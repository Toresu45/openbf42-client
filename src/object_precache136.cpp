// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_precache136.hpp"
#include "binary.hpp"
#include "object_template_constructors140.hpp"
namespace bf {
ObjectDestroyQueue136::ObjectDestroyQueue136(Services services):services_(std::move(services)){}
void ObjectDestroyQueue136::removeMessagesTo(ObjectNode& object){
    demand(bool(services_.removeMessages),"Object destruction needs its actual message-queue owner");
    services_.removeMessages(object);
}
void ObjectDestroyQueue136::enqueue(ObjectNode& object){
    demand(bool(services_.removeMessages),"Object destruction needs its actual message-queue owner");
    queues_[active_].push_back(&object);
    services_.removeMessages(object); // 1a4ee4 appends BEFORE removing messages.
}
void ObjectDestroyQueue136::drain(){
    demand(!draining_,"Native guard: external reentry into object destruction drain");
    draining_=true;struct Reset{bool& value;~Reset(){value=false;}} reset{draining_};
    size_t passes=0;
    while(!queues_[active_].empty()){
        demand(++passes<=65536,"Native guard: nonterminating object destruction queue");
        const unsigned processing=active_;active_=(active_+1)&1u;
        auto& queue=queues_[processing];
        for(size_t i=0;i<queue.size();++i){
            auto* object=queue[i];demand(object,"Null original destruction-queue pointer");
            if(object->flags&0x400){
                demand(bool(services_.immediateDestroy),"Missing concrete immediateDestroy owner");
                services_.immediateDestroy(*object);
                demand(bool(services_.managerCamera),"Missing actual manager Camera cache getter");
                if(object==services_.managerCamera()){
                    demand(bool(services_.clearManagerCamera),"Missing actual manager Camera cache clear");
                    services_.clearManagerCamera();
                }
            }
        }
        queue.clear();
    }
}
void originalDestroyRootComposite136(ObjectNode& object,ObjectDestroyQueue136& queue){
    if(object.destroyed)return;
    demand(!object.parent&&!object.firstChild&&!object.lod,
        "Root composite destruction requires its actual hierarchy-removal owner");
    object.relative=matrix_identity_float4x4;
    object.updateFlags(1);
    queue.enqueue(object);
    object.destroyed=true; // Original writes this only after queue/message calls.
}
ObjectTemplatePrecache136::ObjectTemplatePrecache136(ObjectTemplateRegistry& templates,
    ObjectPrecacheServices136 services):templates_(templates),services_(std::move(services)){}
void ObjectTemplatePrecache136::createInitializeDestroy(
    std::shared_ptr<const ObjectTemplateDeclaration> definition,bool emitter){
    demand(bool(services_.create),"Original precache needs its concrete object factory");
    auto created=services_.create(std::move(definition));
    demand(created.object&&created.initialize&&created.destroy,"Incomplete original precache object lifecycle");
    created.initialize();
    if(emitter){
        demand(bool(created.templateClass),"Emitter precache needs the created object's live template class");
        if(created.templateClass()==0x94a0){
            demand(bool(created.removeParticleSystem),"Sprite precache needs its actual particle-system removal flag");
            created.removeParticleSystem();created.object->updateFlags(0x1000);
        }
    }
    created.destroy(); // Virtual +10 is destroy, NOT addRef/release (+0/+4).
}
void ObjectTemplatePrecache136::precache(std::shared_ptr<const ObjectTemplateDeclaration> value,
    ObjectPrecacheVisit136& visit){
    switch(value->templateClass){
    case 0x9474:{
        demand(bool(services_.createSoundObject),"EffectBundle precache needs the original SoundObject factory");
        if(auto sound=services_.createSoundObject()){
            demand(value->sound&&sound->addPerformance&&sound->release,"Invalid precache SoundObject");
            for(const auto& performance:value->sound->performances())sound->addPerformance(performance);
            sound->release();
        }
        return;
    }
    case 0x9475:
        visit.target=value->emittedTemplateName;
        if(!visit.target.empty())if(auto emitted=templates_.find(visit.target))createInitializeDestroy(emitted,true);
        return;
    case 0x947e:case 0x9471:case 0x947d:case 0x94a7:case 0x9472:case 0x948b:case 0x947b:case 0x94a0:
        if(!(value->baseFlags&0x20))createInitializeDestroy(value,false);
        return;
    default:
        if(originalTemplateConstructor140(value->templateClass)){if(!(value->baseFlags&0x20))createInitializeDestroy(value,false);return;}
        throw std::runtime_error("Unrecovered original precache virtual for class "+value->type);
    }
}
void ObjectTemplatePrecache136::run(){
    // Original list iteration observes appends made by a reached callback.
    size_t index=0;
    while(index<templates_.size()){
        demand(index<65536,"Native guard: nonterminating template precache traversal");
        auto value=templates_.declarationAt(index++);
        visits_.push_back({value->name,{},value->templateClass,false,false});
        const auto at=visits_.size()-1;
        if((value->baseFlags&0x40)&&!(value->baseFlags&0x20)){
            visits_[at].selected=true;precache(value,visits_[at]);
        }
        visits_[at].completed=true;
    }
}
void ObjectTemplatePrecache136::precacheTemplate(std::shared_ptr<const ObjectTemplateDeclaration> definition){
    demand(bool(definition),"Missing concrete level-precache template");
    visits_.push_back({definition->name,{},definition->templateClass,true,false});
    const auto index=visits_.size()-1;precache(definition,visits_[index]);visits_[index].completed=true;
}
}

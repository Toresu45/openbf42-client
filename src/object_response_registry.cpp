// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_response_registry.hpp"
#include <utility>

namespace bf {
namespace {
ObjectResponseRegistration* read(const std::optional<ObjectResponseRegistration*>& field){
    demand(field.has_value(),"Original response manager link has not been initialized");
    return *field;
}
}
bool originalPushBackResponseRegistration(ObjectResponseRegistration& response,ObjectResponseList& list){
    if(list.head){
        demand(list.tail!=nullptr,"Invalid original response list tail");
        if(read(list.tail->next)==nullptr){
            list.tail->next=&response;
            response.next=nullptr;
            response.previous=list.tail;
            list.tail=&response;
            return true;
        }
        response.next=nullptr;
        response.previous=nullptr;
        return false;
    }
    list.head=&response;
    list.tail=&response;
    response.next=nullptr;
    response.previous=nullptr;
    return true;
}
bool originalRemoveResponseRegistration(ObjectResponseRegistration& response,ObjectResponseList& list){
    if(list.head==&response){
        if(read(response.previous)==nullptr){
            if(list.tail!=&response){
                auto* next=read(response.next);
                demand(next!=nullptr,"Invalid original response list head successor");
                next->previous=nullptr;
                // Re-read after the prior store, as the PPC does (aliasing is
                // possible; malformed/duplicate insertion is not normalized).
                list.head=read(response.next);
                return true;
            }
            list.head=nullptr;
            list.tail=nullptr;
            return true;
        }
    }else{
        if(list.tail!=&response){
            auto* next=read(response.next);
            if(next){
                auto* previous=read(response.previous);
                if(previous){
                    previous->next=next;
                    previous=read(response.previous);
                    next=read(response.next);
                    demand(next!=nullptr,"Invalid original response list successor after relink");
                    next->previous=previous;
                    return true;
                }
            }
        }
        auto* previous=read(response.previous);
        if(previous&&list.head){
            previous->next=nullptr;
            list.tail=read(response.previous);
            return true;
        }
    }
    return false;
}
ObjectResponseRegistry::ObjectResponseRegistry(DirectResponse directResponse)
:directResponse_(std::move(directResponse)){
    demand(bool(directResponse_),"Missing actual direct response component lookup");
}
void ObjectResponseRegistry::apply(ObjectNode& object,bool add){
    auto* response=directResponse_(object);
    if(!response)return;
    demand(bool(response->classId),"Missing actual response class getter");
    ObjectResponseList* list=nullptr;
    if(response->classId()==dynamicClass)list=&dynamic_;
    else if(response->classId()==pointClass)list=&point_;
    else{
        (void)response->classId();
        return;
    }
    if(add)(void)originalPushBackResponseRegistration(*response,*list);
    else (void)originalRemoveResponseRegistration(*response,*list);
}
void ObjectResponseRegistry::addObject(ObjectNode& object){apply(object,true);}
void ObjectResponseRegistry::removeObject(ObjectNode& object){apply(object,false);}
}

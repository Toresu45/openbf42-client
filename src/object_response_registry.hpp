// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_graph.hpp"

namespace bf {
// Original IResponsePhysics +4/+8 intrusive manager links. These are separate
// from ResponseLink::next, which belongs to collision traversal. Concrete
// components own stable records and provide their actual virtual class getter.
// Constructors which leave these words unwritten retain nullopt until an
// original list operation writes them; StaticResponse never reads them here.
struct ObjectResponseRegistration {
    std::function<uint32_t()> classId;
    std::optional<ObjectResponseRegistration*> previous,next;
    ObjectResponseRegistration()=default;
    ObjectResponseRegistration(const ObjectResponseRegistration&)=delete;
    ObjectResponseRegistration& operator=(const ObjectResponseRegistration&)=delete;
};
struct ObjectResponseList {
    ObjectResponseRegistration* head=nullptr;
    ObjectResponseRegistration* tail=nullptr;
};
bool originalPushBackResponseRegistration(ObjectResponseRegistration&,ObjectResponseList&);
bool originalRemoveResponseRegistration(ObjectResponseRegistration&,ObjectResponseList&);

// Bounded ResponsePhysicsManager registration owner. Does not own or retain
// response components; destruction does not walk or repair their links. Records
// and the direct-field resolver must remain valid while any operation uses them.
// The collision stamp is shared by collision passes in this world.
class ObjectResponseRegistry {
public:
    static constexpr uint32_t dynamicClass=0xc42d,pointClass=0xc42e,staticClass=0xc42f;
    using DirectResponse=std::function<ObjectResponseRegistration*(ObjectNode&)>;
    explicit ObjectResponseRegistry(DirectResponse);
    ObjectResponseRegistry(const ObjectResponseRegistry&)=delete;
    ObjectResponseRegistry& operator=(const ObjectResponseRegistry&)=delete;
    void addObject(ObjectNode&);
    void removeObject(ObjectNode&);
    void resetCollisionCheck(){++collisionCheckedCounter_;}
    uint32_t collisionCheckedCounter()const{return collisionCheckedCounter_;}
    const ObjectResponseList& dynamicResponses() const{return dynamic_;}
    const ObjectResponseList& pointResponses() const{return point_;}
private:
    void apply(ObjectNode&,bool add);
    DirectResponse directResponse_;
    ObjectResponseList dynamic_,point_;
    uint32_t collisionCheckedCounter_=1; // collisionCheckedCounter at 0x8f3240.
};
}

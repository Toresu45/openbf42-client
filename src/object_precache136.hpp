// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_template_registry.hpp"
#include <array>

namespace bf {
// ObjectManager owns two queues. Destroy requests remain registered until the
// original destroyObjects phase; no C++ temporary destructor replaces it.
class ObjectDestroyQueue136 {
    std::array<std::vector<ObjectNode*>,2> queues_;
    unsigned active_=0;
    bool draining_=false;
public:
    struct Services {
        std::function<void(ObjectNode&)> removeMessages,immediateDestroy;
        std::function<ObjectNode*()> managerCamera;
        std::function<void()> clearManagerCamera;
    };
private:
    Services services_;
public:
    explicit ObjectDestroyQueue136(Services);
    void removeMessagesTo(ObjectNode&);
    void enqueue(ObjectNode&);
    void drain();
    size_t pending()const{return queues_[0].size()+queues_[1].size();}
};
// Recovered initial-root composite destroy. Hierarchy detachment is a separate
// owner; this branch rejects attached/child-bearing objects before mutation.
void originalDestroyRootComposite136(ObjectNode&,ObjectDestroyQueue136&);

struct ObjectPrecacheInstance136 {
    ObjectNode* object=nullptr;
    std::function<void()> initialize,destroy;
    std::function<uint32_t()> templateClass;
    std::function<void()> removeParticleSystem;
};
struct ObjectPrecacheServices136 {
    // Actual template factory, not a resource-only mesh/name traversal.
    std::function<ObjectPrecacheInstance136(std::shared_ptr<const ObjectTemplateDeclaration>)> create;
    // ISoundObject::create, add every performance, release the temporary.
    // A null factory result follows the original allocation-failure branch.
    using CreateSoundObject=std::function<std::shared_ptr<ObjectConstructionSoundObject>()>;
    CreateSoundObject createSoundObject;
};
struct ObjectPrecacheVisit136 {
    std::string name,target;
    uint32_t classId=0;
    bool selected=false,completed=false;
};
// Executes the live template-list order and reached precache virtuals. A
// missing concrete factory throws at that call, retaining the exact prefix.
class ObjectTemplatePrecache136 {
    ObjectTemplateRegistry& templates_;
    ObjectPrecacheServices136 services_;
    std::vector<ObjectPrecacheVisit136> visits_;
    void createInitializeDestroy(std::shared_ptr<const ObjectTemplateDeclaration>,bool emitter);
    void precache(std::shared_ptr<const ObjectTemplateDeclaration>,ObjectPrecacheVisit136&);
public:
    ObjectTemplatePrecache136(ObjectTemplateRegistry&,ObjectPrecacheServices136);
    void run();
    void precacheTemplate(std::shared_ptr<const ObjectTemplateDeclaration>);
    const std::vector<ObjectPrecacheVisit136>& visits()const{return visits_;}
};
}

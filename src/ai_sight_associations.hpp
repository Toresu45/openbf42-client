// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_template_registry.hpp"
#include "object_graph.hpp"
#include <map>
namespace bf {
struct AiSightMetadata;
// Native bridge for already-established IObject +0x58 / AIObject associations.
// It does not create AI objects, infer them from names/roots, or stand in for
// the original primary/secondary ownership and destruction scheduler.
class AiSightAssociations {
    struct Binding {
        const void* identity=nullptr;
        const void* primary=nullptr;
        // Missing = not recovered; engaged null = established absence of Cover.
        std::optional<std::shared_ptr<const AiTemplatePlugin>> cover;
    };
    std::map<ObjectNode*,Binding> objects_;
    std::map<const void*,ObjectNode*> identities_;
    const Binding& identity(const void*) const;
public:
    AiSightAssociations()=default;
    AiSightAssociations(const AiSightAssociations&)=delete;
    AiSightAssociations& operator=(const AiSightAssociations&)=delete;
    // Call only after the actual object's AI pointer is known to be null.
    void bindNoAi(ObjectNode&);
    // Actual identity and actual getPrimaryObject result are required inputs.
    // Cover declaration stays shared so original late setter edits remain live.
    void bindAi(ObjectNode&,const void* identity,const void* primary,
        std::optional<std::shared_ptr<const AiTemplatePlugin>> cover);
    void erase(ObjectNode&);
    // Returned lazy callbacks borrow this adapter; it must outlive the query.
    AiSightMetadata metadata() const;
};
}

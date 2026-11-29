// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_collision_mesh.hpp"
#include <unordered_set>
namespace bf {
uint32_t originalLodSelectorClass(const std::string& type){
    if(type=="compareselector")return compareLodSelectorClass;
    if(type=="distcompareselector")return distanceCompareLodSelectorClass;
    if(type=="distcompareselector2")return distanceCompare2LodSelectorClass;
    if(type=="distanceselector")return distanceLodSelectorClass;
    return 0;
}
ObjectNode* ObjectLod::child(const ObjectNode& owner,const CollisionTraversalContext& context) const {
    uint32_t index=0;
    if(!context.forceHighestLod) {
        demand(bool(relativeLevel),"Missing original relative LOD selector");
        index=relativeLevel(owner);
    }
    demand(index<children.size(),"LOD child index outside supplied array");
    return children[index];
}
ObjectLod* findCollisionLod(ObjectNode* owner,const CollisionTraversalContext& context) {
    if(!owner)return nullptr;
    std::unordered_set<ObjectNode*> seen;
    std::function<ObjectNode*(ObjectNode*,unsigned)> search=[&](ObjectNode* node,unsigned depth)->ObjectNode* {
        if(!node)return nullptr;
        demand(depth<256&&seen.insert(node).second,"Invalid collision LOD hierarchy");
        if(node->templateClass==playerControlTemplateClass)return nullptr;
        if(node->templateClass==lodObjectTemplateClass&&node->lod&&
            node->lod->selectorClass==distanceCompareLodSelectorClass)return node;
        if(!node->lod||!node->lod->childrenHaveNoLodObjects){
            if(auto found=search(node->child(context),depth+1))return found;
        }
        return search(node->sibling,depth+1);
    };
    auto found=search(owner->child(context),0);
    return found?found->lod:nullptr;
}
static GeometryBinding* forcedGeometry(ObjectLod& lod,ObjectNode& owner,CollisionTraversalContext& context) {
    context.forceHighestLod=true;
    GeometryBinding* result=nullptr;
    try {
        auto child=lod.child(owner,context);
        demand(child!=nullptr,"LOD selected a null geometry owner");
        result=child->geometry; // IObject::getGeometry, not queryComponent.
    } catch(...) {context.forceHighestLod=false;throw;}
    context.forceHighestLod=false; // Deliberately does not restore the prior flag.
    return result;
}
ObjectCollisionMesh originalObjectCollisionMesh(ObjectNode& o,CollisionTraversalContext& context){
    auto from=[](GeometryBinding* g){return ObjectCollisionMesh{g?g->vertices:nullptr,g};};
    auto direct=from(o.geometry);
    if(!o.geometry&&o.registeredGeometry)direct={o.registeredGeometry->vertices,o.registeredGeometry->geometry};
    if(direct.mesh)return direct;
    if(!o.child(context))return {};
    auto* first=o.child(context);demand(first,"Collision-mesh child disappeared");
    if(first->lod){
        auto child=from(forcedGeometry(*first->lod,*first,context));
        if(child.mesh)return child;
    }
    if(auto* lod=findCollisionLod(&o,context))return from(forcedGeometry(*lod,o,context));
    return {};
}
CollisionFaceInterface* ObjectCollisionMesh::vectorCollider()const{
    if(!mesh)return nullptr;
    demand(geometry&&geometry->vertices==mesh,"Unresolved ICollisionMesh vector interface");
    return geometry->faces;
}
GeometryBinding* objectQueryGeometry(ObjectNode& owner,CollisionTraversalContext& context) {
    if(owner.geometry)return owner.geometry;
    if(!(owner.flags&0x01000000))return nullptr;
    auto first=owner.child(context);
    demand(first!=nullptr,"Composite line lookup has no child");
    if(first->lod)if(auto g=forcedGeometry(*first->lod,*first,context))return g;
    if(auto lod=findCollisionLod(&owner,context))return forcedGeometry(*lod,owner,context);
    return nullptr;
}
CollisionVertexInterface* CollisionGeometryCache::getVertices(uint32_t request,CollisionTraversalContext& context) {
    demand(owner!=nullptr,"Collision geometry has no owner");
    if(vertexDirty) {
        vertices=owner->geometry?owner->geometry->vertices:
            (owner->registeredGeometry?owner->registeredGeometry->vertices:nullptr);
        if(!vertices) {
            // The original calls getChild twice: first a null check, then the
            // ILodObject query. Preserve observable selector calls and order.
            if(owner->child(context)) {
                auto first=owner->child(context);
                demand(first!=nullptr,"Collision child disappeared during lookup");
                if(first->lod) {
                    if(auto g=forcedGeometry(*first->lod,*first,context))vertices=g->vertices;
                }
                if(!vertices) {
                    if(auto lod=findCollisionLod(owner,context)) {
                        if(auto g=forcedGeometry(*lod,*owner,context))vertices=g->vertices;
                    }
                }
            }
        }
        vertexDirty=false; // Null misses are cached too.
    }
    if(vertices) {
        demand(bool(vertices->lodCount),"Missing collision LOD count");
        uint32_t count=vertices->lodCount()&0xff,selected=request&0xff;
        if(count) {
            demand(bool(vertices->setLod),"Missing collision LOD setter");
            vertices->setLod(selected<count?selected:0);
        }
    }
    return vertices;
}
CollisionFaceInterface* CollisionGeometryCache::getFaces(uint32_t request,CollisionTraversalContext& context) {
    getVertices(request,context); // Even when the face cache is clean or null.
    if(faceDirty) {
        auto geometry=owner->geometry?owner->geometry:
            (owner->registeredGeometry?owner->registeredGeometry->geometry:nullptr);
        if(geometry)faces=geometry->faces; // Missing interface does NOT trigger fallback.
        else {
            if(owner->flags&0x01000000) {
                auto first=owner->child(context);
                demand(first!=nullptr,"Composite face lookup has no child");
                if(first->lod)geometry=forcedGeometry(*first->lod,*first,context);
                if(!geometry) {
                    if(auto lod=findCollisionLod(owner,context))geometry=forcedGeometry(*lod,*owner,context);
                }
            }
            faces=geometry?geometry->faces:nullptr;
        }
        faceDirty=false;
    }
    return faces;
}
CollisionEligibilityCalls CollisionGeometryCache::eligibilityCalls(CollisionTraversalContext& context) {
    CollisionEligibilityCalls calls;
    calls.selectVertices=[this,&context](uint8_t request)->std::function<uint32_t()> {
        auto source=getVertices(request,context);
        if(!source)return {};
        demand(bool(source->vertexCount),"Missing collision vertex count");
        return source->vertexCount;
    };
    calls.selectFaces=[this,&context](uint8_t request){return getFaces(request,context)!=nullptr;};
    return calls;
}
MeshCollisionBinding::MeshCollisionBinding(const std::vector<CollisionMeshData>& meshes,uint32_t& selection,Kind kind) {
    vertices.lodCount=[&meshes]{return uint32_t(meshes.size());};
    vertices.setLod=[&selection](uint32_t index){selection=index;};
    vertices.vertexCount=[&meshes,&selection]{auto m=selectedCollisionMesh(meshes,selection);return m?uint32_t(m->vertices.size()):0;};
    vertices.selectedVertices=[&meshes,&selection]() ->const std::vector<CollisionVertex>*{
        auto* mesh=selectedCollisionMesh(meshes,selection);return mesh?&mesh->vertices:nullptr;
    };
    faces.query=[this,&meshes,&selection,kind](const simd::float4x4& world,simd::float3 start,simd::float3 direction,uint32_t filter) {
        auto m=selectedCollisionMesh(meshes,selection);
        if(!m)return std::optional<CollisionMeshHit>{};
        if(kind==Kind::Tree) {
            demand(treeWorld.has_value(),"Tree collision cache is not established");
            return queryCollisionMeshWorld(*m,*treeWorld,start,direction,filter);
        }
        return queryCollisionMeshWorld(*m,world,start,direction,filter,standardScale);
    };
    geometry={&vertices,&faces};
}
}

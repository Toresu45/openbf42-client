// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_grid.hpp"
#include "binary.hpp"
#include <cmath>
#include <unordered_map>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
float squared(simd::float3 d){float y=d.y*d.y;return std::fma(d.z,d.z,std::fma(d.x,d.x,y));}
}
struct BinSphereGrid::Entry : BinSphereNode {
    Entry* parent=nullptr;
    uint16_t cachedWeight=0,cachedDepth=0;
    Entry(){radius=-1.0f;}
    Entry* child(unsigned i) const {return static_cast<Entry*>(const_cast<BinSphereNode*>(children[i]));}
    bool leaf() const {return !children[0];}
    uint16_t weight() const {return leaf()?1:cachedWeight;}
    uint16_t depth() const {return leaf()?1:cachedDepth;}
    void metadata() {
        if(leaf())return;
        cachedWeight=uint16_t(uint32_t(child(0)->weight())+child(1)->weight());
        uint16_t a=child(0)->depth(),b=child(1)->depth();
        cachedDepth=uint16_t(uint32_t(a>=b?a:b)+1);
    }
};
struct BinSphereGrid::Impl {
    Entry* root=nullptr;
    std::unordered_map<Entry*,std::unique_ptr<Entry>> nodes; // Ownership only; never visitation order.
    Entry* allocate() {
        demand(nodes.size()<1048576,"Binary grid exceeds native allocation guard");
        auto owned=std::make_unique<Entry>();auto* p=owned.get();nodes.emplace(p,std::move(owned));return p;
    }
    Entry* checked(Handle h) const {
        auto found=nodes.find(h);
        demand(found!=nodes.end()&&found->second->leaf(),"Invalid binary grid leaf handle");return h;
    }
    // 0x19d88c: stop when the merged sphere is exactly unchanged, not when a
    // tolerance is met. The tiny-center branch uses the retail float 2^-46.
    void bounds(Entry* n) {
        for(;n;n=n->parent) {
            auto* a=n->child(0);auto* b=n->child(1);
            auto delta=b->center-a->center;float d2=squared(delta),dr=b->radius-a->radius;
            auto oldCenter=n->center;float oldRadius=n->radius;
            if(!(dr*dr<=d2)) {
                auto* containing=!(dr>=0)?a:b;n->center=containing->center;n->radius=containing->radius;
            } else if(!(d2>=0x1p-46f)) {
                n->center=a->center;n->radius=b->radius>=a->radius?b->radius:a->radius;
            } else {
                float d=static_cast<float>(std::sqrt(static_cast<double>(d2))),ratio=dr/d;
                auto scaled=delta*ratio,sum=b->center+a->center;
                n->center=.5f*(sum+scaled);
                float rightSum=d+b->radius,total=a->radius+rightSum;n->radius=.5f*total;
            }
            if(oldRadius==n->radius&&oldCenter.x==n->center.x&&oldCenter.y==n->center.y&&oldCenter.z==n->center.z)break;
        }
    }
    void replace(Entry* parent,Entry* previous,Entry* replacement) {
        if(parent)parent->children[parent->child(0)==previous?0:1]=replacement;
        else root=replacement;
        replacement->parent=parent;
    }
    // 0x19da88: compare center distance only; an ordered tie chooses child 1.
    // Both ordinary insertion and balancing insert an entire detached subtree.
    void insertUnder(Entry* at,Entry* added) {
        while(!at->leaf()) {
            float left=squared(added->center-at->child(0)->center);
            float right=squared(added->center-at->child(1)->center);
            at=at->child(left>=right?1:0);
        }
        auto* branch=allocate();replace(at->parent,at,branch);
        branch->children[0]=at;branch->children[1]=added;at->parent=added->parent=branch;
        bounds(branch); // Cached weight/depth intentionally remain zero until optimization.
    }
    void insert(Entry* n) {
        if(!root){root=n;n->parent=nullptr;return;}
        insertUnder(root,n);
    }
    // 0x19ddf0: detach n without freeing it; only the redundant parent is freed.
    void remove(Entry* n) {
        if(n==root){root=nullptr;n->parent=nullptr;return;}
        auto* parent=n->parent;auto* grandparent=parent->parent;
        auto* sibling=parent->child(parent->child(0)==n?1:0);
        replace(grandparent,parent,sibling);
        if(grandparent)bounds(grandparent);
        nodes.erase(parent);n->parent=nullptr;
    }
    void weights(Entry* n,unsigned depth) {
        demand(depth<256,"Binary grid exceeds native optimization depth guard");
        if(n->leaf())return;
        weights(n->child(0),depth+1);weights(n->child(1),depth+1);n->metadata();
    }
    void balance(Entry* current,unsigned depth) {
        demand(depth<256,"Binary grid exceeds native optimization depth guard");
        if(current->leaf())return;
        Entry* left=nullptr;
        for(uint32_t iteration=0;;++iteration) {
            left=current->child(0);
            if(iteration>current->weight())break;
            auto* right=current->child(1);
            uint32_t lw=left->weight(),rw=right->weight();
            Entry* moved;Entry* heavy;
            // Retail ANDC at 0x19ea8c / 0x19eb20. This is a bitwise rule,
            // NOT subtraction or a conventional two-to-one weight ratio.
            if((rw&~lw)>lw){moved=left;heavy=right;}
            else if((lw&~rw)>rw){moved=right;heavy=left;}
            else break;
            demand(!heavy->leaf(),"Invalid binary grid optimizer metadata");
            remove(moved);insertUnder(heavy,moved);moved->metadata();
            for(auto* n=moved->parent;n;n=n->parent)n->metadata();
            current=heavy;
        }
        balance(left,depth+1);
        // The first recursion may have replaced the other child; read it now.
        balance(current->child(1),depth+1);
    }
};
BinSphereGrid::BinSphereGrid():impl(std::make_unique<Impl>()){}
BinSphereGrid::~BinSphereGrid()=default;
BinSphereGrid::Handle BinSphereGrid::create(GridObject& object,simd::float3 position,float radius) {
    if(mutationsDisabled)return nullptr;
    demand(object.owner,"Binary grid needs an object owner");
    auto* n=impl->allocate();n->center=position;n->radius=radius;n->object=&object;
    impl->insert(n);return n;
}
void BinSphereGrid::destroy(Handle h) {
    if(mutationsDisabled||!h)return;
    impl->remove(impl->checked(h));impl->nodes.erase(h);
}
BinSphereGrid::Handle BinSphereGrid::update(Handle h,simd::float3 position,float radius) {
    if(mutationsDisabled)return nullptr;
    auto* n=impl->checked(h);impl->remove(n);n->center=position;n->radius=radius;impl->insert(n);return n;
}
void BinSphereGrid::optimize() {
    if(impl->root){impl->weights(impl->root,0);impl->balance(impl->root,0);}
}
void BinSphereGrid::clear(){impl->nodes.clear();impl->root=nullptr;}
const BinSphereNode* BinSphereGrid::root() const{return impl->root;}
size_t BinSphereGrid::nodeCount() const{return impl->nodes.size();}
}

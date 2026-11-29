// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_sense_candidates.hpp"
#include "binary.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
template<class F,class... A>decltype(auto) call(const F& f,A&&... a){demand(bool(f),"Missing original AI sense-candidate provider");return f(std::forward<A>(a)...);}
float squared(simd::float3 p){const float y=p.y*p.y;return std::fma(float(p.z),float(p.z),std::fma(float(p.x),float(p.x),y));}
void append(const AiSenseObject& object,std::vector<AiSenseCandidate>& output,const AiSenseCandidateExpansionServices& s){
    const uint32_t information=call(object.information,call(s.botSide));
    const auto& observer=call(s.observerPosition);
    const auto& position=call(object.position);
    output.push_back({squared(observer-position),information});
}
void exposed(const AiSenseObject& object,std::vector<AiSenseCandidate>& output,const AiSenseCandidateExpansionServices& s){
    if(!(call(object.pluginFlags)&8u))return;
    const auto* unit=call(object.unit);demand(unit,"Native sense guard: set Unit bit has no original plugin");
    if(!call(unit->hasExposedSoldier)||!call(unit->isOccupied))return;
    const auto* occupier=call(unit->occupier);demand(occupier,"Native sense guard: occupied exposed Unit has no AI occupier");
    append(*occupier,output,s);
}
// Metrowerks pair<float,uint32_t> sort0x8e3708/8e5418/8e5508.
// The independently recovered ObjectManager instantiation has the same
// finite-key branch structure. Keep its shuffle state distinct and shared by
// this original template instantiation; host std::sort changes equal-key order.
void sort132(AiSenseCandidate& a,AiSenseCandidate& b,AiSenseCandidate& c){
    const bool first=!(c.distanceSquared<a.distanceSquared),second=!(b.distanceSquared<c.distanceSquared);
    if(first&&second)return;
    if(!first&&!second){std::swap(a,b);return;}
    if(!(b.distanceSquared>=a.distanceSquared))std::swap(a,b);
    if(first)std::swap(b,c);else std::swap(a,c);
}
void candidateSort(std::vector<AiSenseCandidate>& v,ptrdiff_t first,ptrdiff_t last,AiSenseCandidateSortState& state){
    for(;;){
        const ptrdiff_t count=last-first;if(count<=1)return;
        if(count<=20){
            for(auto i=first;i<last-1;++i){auto minimum=i;
                for(auto j=i+1;j<last;++j)if(!(v[j].distanceSquared>=v[minimum].distanceSquared))minimum=j;
                if(minimum!=i)std::swap(v[i],v[minimum]);
            }return;
        }
        auto offset=[&]{const int32_t value=state.shuffle%5;if(++state.shuffle>=5)state.shuffle=-4;return value;};
        const auto a=first+count/4+offset(),b=first+3*count/4+offset(),pivot=last-1;
        sort132(v[a],v[b],v[pivot]);auto i=first,j=pivot;
        while(v[i].distanceSquared<v[pivot].distanceSquared)++i;
        do{--j;if(i==j)break;}while(!(v[j].distanceSquared<v[pivot].distanceSquared));
        if(i<j){
            std::swap(v[i],v[j]);++i;
            for(;;){
                while(v[i].distanceSquared<v[pivot].distanceSquared)++i;
                do{--j;}while(!(v[j].distanceSquared<v[pivot].distanceSquared));
                if(!(i<j))break;std::swap(v[i],v[j]);++i;
            }
        }
        if(i==first){
            std::swap(v[i],v[pivot]);++i;j=pivot;
            if(!(v[first].distanceSquared<v[pivot].distanceSquared)){
                while(i!=last&&v[first].distanceSquared>=v[i].distanceSquared)++i;
                if(i<j)std::swap(v[i],v[j]);
            }
            if(i<j)for(;;){
                while(!(v[first].distanceSquared<v[i].distanceSquared))++i;
                do{--j;}while(v[first].distanceSquared<v[j].distanceSquared);
                if(!(i<j))break;std::swap(v[i],v[j]);++i;
            }
            first=i;
        }else if(i-first<last-i){candidateSort(v,first,i,state);first=i;}
        else{candidateSort(v,i,last,state);last=i;}
    }
}
}
bool originalAiAcceptSenseObject(const AiSenseObject& object,int side,simd::float3 observer,float limit){
    const int objectSide=call(object.side);
    if(objectSide==0){if(!(call(object.pluginFlags)&8u))return false;}
    else if(objectSide==side)return false;
    return squared(call(object.position)-observer)<limit;
}
void originalAiWorldFrustumObjects(const BinSphereNode* binary,QuadSphereGrid& quad,
    const GridFrustumPlanes& planes,const GridQuadFrustum& flat,int side,
    simd::float3 observer,float limit,const AiSenseWorldQueryServices& services,
    std::vector<const AiSenseObject*>& output){
    GridResults full,partial;
    GridPredicate predicate=[&](GridObject& object){
        call(services.readTemplateName,object);
        const auto* ai=call(services.aiObject,object);
        return ai&&originalAiAcceptSenseObject(*ai,side,observer,limit);
    };
    quad.queryFrustum(flat,full,partial,predicate);
    queryBinFrustum(binary,planes,full,partial,predicate);
    for(auto* object:partial){
        const auto position=call(services.absolutePosition,*object);
        const float radius=call(object->radius);
        if(originalGridFrustumContainsSphere(planes,position,radius))full.push_back(object);
    }
    output.reserve(output.size()+full.size());
    for(auto* object:full){const auto* ai=call(services.aiObject,*object);if(ai)output.push_back(ai);}
}
void originalAiExpandSenseCandidates(const std::vector<const AiSenseObject*>& objects,
    std::vector<AiSenseCandidate>& output,const AiSenseCandidateExpansionServices& services){
    output.clear();
    for(const auto* object:objects){
        demand(object,"Native sense guard: world-frustum result contains no AI object");
        append(*object,output,services);exposed(*object,output,services);
        uint32_t cursor=0;const auto* child=call(object->firstChild,cursor);
        while(child){exposed(*child,output,services);child=call(object->nextChild,cursor);}
    }
}
void originalAiSortSenseCandidates(std::vector<AiSenseCandidate>& values,AiSenseCandidateSortState& state){
    demand(state.shuffle>=-4&&state.shuffle<=4,"Native sense guard: invalid original sort shuffle state");
    // Original partition scans assume usable finite positions. Refuse corrupt
    // coordinates rather than allowing an unbounded native scan.
    for(const auto& value:values)demand(std::isfinite(value.distanceSquared),"Native sense guard: nonfinite candidate sort key");
    candidateSort(values,0,ptrdiff_t(values.size()),state);
}
}

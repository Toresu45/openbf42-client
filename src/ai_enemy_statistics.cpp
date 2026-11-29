// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_enemy_statistics.hpp"
#include <cmath>
#include <cstring>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
template<class S,size_t N> void sample(S& state,const std::array<float,N>& values,const std::array<int32_t,N>& counts){
    const float denominator=float(state.count)+state.weight;
    for(size_t i=0;i<N;++i){
        // Preserve intermediate stores and subsequent input read, including
        // the original alias case where values is this object's values array.
        state.values[i]*=float(float(state.count)/denominator);
        state.values[i]=std::fma(float(state.weight/denominator),values[i],state.values[i]);
        state.counts[i]*=float(float(state.count)/denominator);
        state.counts[i]=std::fma(float(state.weight/denominator),float(counts[i]),state.counts[i]);
    }
}
template<class S> void add(S& state,const S& other){
    for(size_t i=0;i<state.values.size();++i){state.values[i]+=other.values[i];state.counts[i]+=other.counts[i];}
    const uint32_t word=uint32_t(state.count)+uint32_t(other.count);
    std::memcpy(&state.count,&word,sizeof(word));
}
template<class S> void clear(S& state){state.values.fill(0);state.counts.fill(0);state.count=0;}
}
void AiEnemyStatistics::sample(const std::array<float,6>& v,const std::array<int32_t,6>& c){bf::sample(*this,v,c);}
void AiEnemyStatistics::add(const AiEnemyStatistics& other){bf::add(*this,other);}
void AiEnemyStatistics::clear(){bf::clear(*this);}
}

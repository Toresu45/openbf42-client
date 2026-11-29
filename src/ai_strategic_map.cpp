// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_strategic_map.hpp"
#include "ai_environment_runtime.hpp"
#include "binary.hpp"
#include <climits>
#pragma STDC FP_CONTRACT OFF

namespace bf {
namespace {
constexpr AiStrategicSideMap::SquareTree resetTree{0,0,0,0,0,1,1,1,1,1};

void clearStates(AiStrategyValues& states){
    states.fill(0);
    states.fastAttackDefined=true;
    states[13]=1;
    states[47]=1;
}

// PPC converts uint64 frequency to double, then single, multiplies in single
// precision and truncates back to unsigned 64. The runtime clamps overflow.
uint64_t budgetTicks(float seconds,uint64_t frequency){
    const float ticks=seconds*float(double(frequency));
    if(std::signbit(ticks)||ticks<1.f)return 0;
    if(!(ticks<0x1p64f))return UINT64_MAX;
    return uint64_t(ticks);
}

// ScalarMap::smooth 6146dc. Interior rows are interruptible. A separate -1
// cursor means only the four edges and corners remain; those have no clock
// polls. Both calls of each source -> scratch -> destination pair use this.
bool smooth(const float* source,float* target,int width,int height,int32_t& cursor,
            const std::function<uint64_t()>& count,uint64_t deadline){
    if(width*height==1)return true;
    demand(width>=2&&height>=2,"Native guard: retail scalar-map smoothing reads absent neighbors");
    auto write=[&](int x,int y){
        const int x0=std::max(x-1,0),x1=std::min(x+1,width-1);
        const int y0=std::max(y-1,0),y1=std::min(y+1,height-1);
        // PPC starts with the first source value, and rounds each following
        // addition to single. It accumulates down columns before moving right.
        float sum=source[y0*width+x0];
        for(int i=x0;i<=x1;++i)
            for(int j=(i==x0?y0+1:y0);j<=y1;++j)sum+=source[j*width+i];
        const int terms=(x1-x0+1)*(y1-y0+1);
        const float factor=terms==9?1.f/9.f:(terms==6?1.f/6.f:.25f);
        target[y*width+x]=sum*factor;
    };
    if(cursor>=0){
        for(int y=std::max(1,cursor);y<height-1;++y){
            if(count()>=deadline){cursor=y;return false;}
            for(int x=1;x<width-1;++x)write(x,y);
        }
        cursor=-1;
        if(count()>=deadline)return false;
    }
    for(int x=1;x<width-1;++x)write(x,0);
    for(int x=1;x<width-1;++x)write(x,height-1);
    for(int y=1;y<height-1;++y)write(0,y);
    for(int y=1;y<height-1;++y)write(width-1,y);
    write(0,0);write(width-1,0);write(0,height-1);write(width-1,height-1);
    return true;
}

int updatedStatus(int previous,float influence,bool first,bool second){
    switch(previous){
    case 0:
        if(!first&&!second)return influence<.001f?2:0;
        return influence<0&&!first?1:0;
    case 1:
        if(!first&&!second)return influence>-.001f?2:1;
        return influence>0&&!second?0:1;
    case 2:
        if(influence>0&&!second)return 0;
        if(influence<0&&!first)return 1;
        return 2;
    default:
        throw std::runtime_error("SAIMap reached undefined prior status");
    }
}
}

const AiTemperatureTreeModifiers& originalAiDefaultTemperatureTreeModifiers(){
    static const AiTemperatureTreeModifiers modifiers;
    return modifiers;
}

AiStrategicSideMap::AiStrategicSideMap(int team,int width,int height,Point minimum,Point maximum,
                                     const AiTemperatureTreeModifiers* modifiers)
    :team_(team),width_(width),height_(height),minimum_(minimum),maximum_(maximum),modifiers_(modifiers){
    demand(width>=0&&height>=0&&uint64_t(width)*uint64_t(height)<=uint64_t(INT_MAX)/sizeof(SquareTree),
           "Native guard: invalid strategic map allocation dimensions");
    cells_=size_t(width)*size_t(height);
    // ScalarMap/StatusMap allocate uninitialized words. Only buffer zero is
    // seeded at 615f48. The inactive planes are written by the update phases.
    for(size_t plane=0;plane<5;++plane)
        for(auto& buffer:buffers_)buffer.scalar[plane].reset(new float[cells_]);
    smoothingScratch_.reset(new float[cells_]);
    for(auto& buffer:buffers_)buffer.status.reset(new int[cells_]);
    for(auto& buffer:buffers_){
        buffer.squares.reset(new SquareTree[cells_]);
        std::fill_n(buffer.squares.get(),cells_,resetTree);
    }
    for(auto& buffer:buffers_)buffer.scalar[5].reset(new float[cells_]);
    cellSize_={(maximum[0]-minimum[0])/float(width),(maximum[1]-minimum[1])/float(height)};
    const float halfX=.5f*cellSize_[0],halfY=.5f*cellSize_[1];
    radius_=float(std::sqrt(double(std::fma(halfX,halfX,halfY*halfY))));
    for(auto& buffer:buffers_){clearStates(buffer.friendly);clearStates(buffer.enemy);}
    auto& active=buffers_[0];
    for(size_t plane=0;plane<active.scalar.size();++plane)
        std::fill_n(active.scalar[plane].get(),cells_,plane==5?1.f:0.f);
    std::fill_n(active.status.get(),cells_,2);
    if(!modifiers_)modifiers_=&originalAiDefaultTemperatureTreeModifiers();
}

int AiStrategicSideMap::statusAt(size_t cell)const{
    demand(cell<cells_,"SAIMap status cell out of range");
    return buffers_[active_].status[cell];
}
const AiStrategicSideMap::SquareTree& AiStrategicSideMap::squareAt(size_t cell)const{
    demand(cell<cells_,"SAIMap square cell out of range");
    return buffers_[active_].squares[cell];
}

bool AiStrategicSideMap::update(float seconds,const AiStrategicMapUpdateSources& sources){
    demand(!interrupted_,"Interrupted SAIMap update cannot be replayed");
    try{return advance(seconds,sources);}
    catch(...){interrupted_=true;throw;}
}

// SAIMap::updateInformation 0x617830. The jump table at 0x95bfa0 dispatches
// on authored Information type bits; the four captured plug-in pointers are
// represented by the corresponding published Information plug-in flags.
void AiStrategicSideMap::updateInformation(void* item,Buffer& next,const AiStrategicMapUpdateSources& p){
    demand(bool(p.position),"SAIMap requires an Information position");
    const auto pos=p.position(item);
    // fctiwz truncates toward zero; a point just before the minimum can map to cell 0.
    auto cell=[](float coordinate,float lo,float hi,int size){
        const float value=float(size)*((coordinate-lo)/(hi-lo));
        return value>=float(INT_MIN) && double(value)<2147483648. ? int(value) : INT_MIN;
    };
    const int x=cell(pos[0],minimum_[0],maximum_[0],width_);
    const int z=cell(pos[2],minimum_[1],maximum_[1],height_);
    if(x<0 || x>=width_ || z<0 || z>=height_)return;
    const size_t square=size_t(x)+size_t(z)*size_t(height_),scalar=size_t(x)+size_t(z)*size_t(width_);
    demand(square<cells_,"Original map tree stride exceeds its allocation");
    auto& tree=next.squares[square];
    demand(bool(p.information),"SAIMap requires the actual Information plug-ins");
    const auto info=p.information(item);
    const bool unit=info.flags&8u,mobile=info.flags&4u;
    demand(info.side && p.friendly && p.enemy,"Missing original SAI side relations");
    bool friendly=p.friendly(info.side()),enemy=p.enemy(info.side());
    const bool neutral=!friendly && !enemy;
    float factor=.75f;
    if(neutral){
        const int previous=buffers_[active_].status[scalar];
        friendly=previous==0;enemy=previous==1 || previous==2;
    }else if(unit){
        demand(bool(info.occupied),"SAIMap requires the Unit object's occupied state");
        if(info.occupied())factor=1.f;
    }
    std::array<float,6> battle{};
    float total=0;
    if(unit){
        demand(p.battleStrengthCount && info.battleStrength,"Missing original Unit battle strengths");
        for(size_t i=0;i<battle.size();++i){
            const float raw=int(i)<p.battleStrengthCount()? info.battleStrength()[i] : 0.f;
            battle[i]=0.f>=raw ? 0.f : raw;
            total+=battle[i];
        }
        if(total<0)return;
    }
    const float originalRoot=tree[0];
    auto& states=friendly?next.friendly:next.enemy;
    if(!neutral){
        if(unit)++occupancy_[friendly?0:1][scalar];
        next.scalar[friendly?3:4][scalar]+=total;
        states[13]*=float(p.security(item));
        if(unit){
            demand(info.strategicStrength && p.strategicStrengthCount,"Missing original Unit strategic strengths");
            float sum=0;
            for(int i=0;i<p.strategicStrengthCount();++i){
                demand(i<2,"Strategic channel exceeds Unit storage");
                sum+=info.strategicStrength()[size_t(i)];
            }
            states[14]+=sum/float(p.strategicStrengthCount());
            states[15]+=info.strategicStrength()[0];
            states[16]+=info.strategicStrength()[1];
        }
    }
    // TemperatureTree::propagateToParents 0x6189b0. Each step rounds the
    // parent contribution separately from the fused write to a square node.
    constexpr int parent[]={-1,0,0,1,1,2,2,3,4,3,4,7,7,3,8,4,8,11,11,12,12,13,13,14,14,16,16,15,15,5,5,5,5,6,6,6,6,6,6,38,38};
    auto add=[&](int node,float value,float security){
        demand(modifiers_,"SAIMap requires the active temperature tree modifiers");
        while(node>=0){
            const float modifier=modifiers_->values[size_t(node)];
            if(node<5){
                tree[size_t(node)]=std::fma(value,modifier,tree[size_t(node)]);
                tree[size_t(node+5)]*=security;
            }
            value*=modifier;
            node=parent[node];
        }
    };
    for(int type=0;type<30;++type){
        if(!(p.informationTypes(item)&(1u<<type)))continue;
        const float security=float(p.security(item));
        auto addScalar=[&](int node){
            demand(bool(p.basicTemperature),"SAIMap requires Information's basic temperature");
            add(node,p.basicTemperature(item)*factor,security);
        };
        auto addBattle=[&](int node){
            demand(unit && modifiers_,"Original battle temperature needs the six initialized Unit lanes");
            float value=0;
            for(size_t i=0;i<battle.size();++i)
                value=std::fma(battle[i],modifiers_->values[41+6*size_t(node)+i],value);
            add(node,value*factor,security);
        };
        switch(type){
        case 0:addBattle(34);break;
        case 1:addScalar(40);break;
        case 2:addScalar(39);break;
        case 4:case 5:case 6:{
            if(!friendly && !enemy)break;
            const int base=type==4?21:type==5?17:19;
            addBattle(base+(friendly?0:6)+(mobile?1:0));
            if(neutral)break;
            if(type==4){
                next.scalar[0][scalar]+=friendly?1.f:-1.f;
                states[4]+=battle[2];states[7]+=total;states[6]+=battle[5];states[10]+=battle[2];
            }else if(type==5){
                states[6]+=battle[5];states[10]+=battle[2];next.scalar[0][scalar]+=friendly?2.f:-2.f;
                demand(info.physicalStrengthType && (info.flags&1u),"Ground Information lacks its Physical strength type");
                if(info.physicalStrengthType()==2)states[11]+=battle[2];
                if(mobile){
                    demand(bool(p.mobileMaxSpeed),"Ground Information lacks its Mobile template maximum speed");
                    const float speed=p.mobileMaxSpeed(item);
                    if(fastThreshold_){
                        if(speed>=*fastThreshold_)states[12]+=total;
                    }else if(!std::isnan(speed) && total!=0.f){
                        states.fastAttackDefined=false;
                        states[12]=std::numeric_limits<float>::quiet_NaN();
                    }
                }
            }else{
                demand(info.physicalStrengthType && (info.flags&1u),"Naval Information lacks its Physical strength type");
                if(info.physicalStrengthType()==3)states[1]+=battle[3];
                states[3]+=total;states[6]+=battle[5];next.scalar[0][scalar]+=friendly?4.f:-4.f;
            }
            break;
        }
        case 7:
            demand((info.flags&2u) && p.queryControlPointPhysical,"Controlpoint branch requires its original object plug-in access");
            p.queryControlPointPhysical(item);addBattle(37);break;
        case 8:addScalar(35);break;
        case 9:
            if(mobile && (p.informationTypes(item)&(1u<<6)) && !neutral)states[0]+=1.f;
            addScalar(33);break;
        case 10:
            if(mobile && (p.informationTypes(item)&(1u<<6)) && !neutral)states[2]+=1.f;
            break;
        case 11:
            if(friendly || enemy){
                addBattle(friendly?9:10);
                if(!neutral)states[9]+=total;
            }
            break;
        case 15:addScalar(31);break;
        case 22:if(!neutral)states[8]+=total;break;
        case 29:addScalar(friendly?3:4);break;
        default:break; // remaining original jump-table targets go to the loop increment
        }
    }
    demand(bool(p.setTemperature),"SAIMap requires the actual Information temperature destination");
    p.setTemperature(item,tree[0]-originalRoot);
}

bool AiStrategicSideMap::advance(float seconds,const AiStrategicMapUpdateSources& sources){
    const auto& clock=sources.performance;
    demand(clock.frequency&&clock.counter,"SAIMap requires an actual performance counter");
    const uint64_t allowance=budgetTicks(seconds,clock.frequency());
    const uint64_t deadline=clock.counter()+allowance;
    auto expired=[&]{return clock.counter()>=deadline;};
    auto& next=buffers_[1-active_];
    const auto& previous=buffers_[active_];
    auto rows=[&](auto visit){
        for(size_t y=resume_;y<size_t(height_);++y){
            if(expired()){resume_=y;return false;}
            for(size_t x=0;x<size_t(width_);++x)visit(x,y);
        }
        return true;
    };
    auto grid=[&](int team,bool primary)->AiInformationGrid&{
        demand(bool(sources.environment),"SAIMap requires the published environment");
        auto* env=sources.environment();
        demand(env,"SAIMap reached an absent environment");
        return env->grids().grid(team,primary);
    };
    auto squareIndex=[&](size_t x,size_t y){
        // 616428/616b74 use Y dimension as the tree stride. Scalar planes
        // separately index by X dimension. Preserve safe rectangular aliases.
        const size_t index=x+y*size_t(height_);
        demand(index<cells_,"Native guard: retail SAIMap square stride exceeds allocation");
        return index;
    };
    if(phase_==0){resume_=0;phase_=1;}
    for(;;){
        switch(phase_){
        case 1:
            if(!rows([&](size_t x,size_t y){
                next.squares[squareIndex(x,y)]=resetTree;
                next.scalar[0][x+y*size_t(width_)]=0;
            }))return false;
            clearStates(next.friendly);
            clearStates(next.enemy);
            break;
        case 2:
            if(!rows([&](size_t x,size_t y){
                const size_t i=x+y*size_t(width_);
                next.scalar[3][i]=next.scalar[4][i]=0;
            }))return false;
            break;
        case 3:
            grid(0,true).allInformation(information_);
            grid(0,false).allInformation(information_);
            break;
        case 4:{
            // SecurityPredicate is the remove predicate (r6); r5 is null.
            auto lowSecurity=[&](void* info){
                demand(bool(sources.security),"SAIMap requires Information security");
                return sources.security(info)<double(.1f);
            };
            grid(team_,true).allInformation(information_,{},lowSecurity);
            grid(team_,false).allInformation(information_,{},lowSecurity);
            break;
        }
        case 5:case 6:
            occupancy_[phase_-5]=std::make_unique<uint8_t[]>(cells_);
            break;
        case 7:
            for(size_t index=resume_;index<information_.size();++index){
                if(expired()){resume_=index;return false;}
                demand(sources.handles,"SAIMap requires the current Information manager");
                auto* info=sources.handles->lookup(information_[index]);
                if(!info)continue;
                demand(bool(sources.informationTypes),"SAIMap requires Information type bits");
                if(sources.informationTypes(info)&0x1000000u)continue;
                demand(bool(sources.security),"SAIMap requires Information security");
                if(sources.security(info)==0)continue;
                updateInformation(info,next,sources);
                demand(bool(sources.information),"SAIMap requires the actual secondary-object iterator");
                int cursor=0;
                auto view=sources.information(info);
                demand(bool(view.firstSecondary),"SAIMap requires AIObject::getFirstSecondary");
                uint32_t child=view.firstSecondary(cursor,team_);
                while(auto* childInfo=sources.handles->lookup(child)){
                    if(!(sources.informationTypes(childInfo)&0x1000000u) && !(sources.security(childInfo)<=0))
                        updateInformation(childInfo,next,sources);
                    view=sources.information(childInfo);
                    demand(bool(view.nextSecondary),"SAIMap requires the current child's getNextSecondary");
                    child=view.nextSecondary(cursor,team_);
                }
            }
            information_.clear();
            break;
        case 8:
            if(!rows([&](size_t x,size_t y){
                const auto& tree=next.squares[squareIndex(x,y)];
                const size_t i=x+y*size_t(width_);
                next.scalar[1][i]=tree[0]; next.scalar[2][i]=tree[2];
            }))return false;
            break;
        case 9:case 10:case 11:case 12:case 13:case 14:
        case 17:case 18:case 19:case 20:case 21:case 22:{
            // Original scalar plane offsets: 4c,54,44 then 80,5c,64.
            constexpr unsigned planes[]={1,2,0,5,3,4};
            const unsigned pair=phase_<15?(phase_-9)/2:3+(phase_-17)/2;
            auto* plane=next.scalar[planes[pair]].get();
            auto* scratch=smoothingScratch_.get();
            const bool writeScratch=phase_%2==1;
            if(!smooth(writeScratch?plane:scratch,writeScratch?scratch:plane,
                       width_,height_,resume_,clock.counter,deadline))return false;
            break;
        }
        case 15:
            if(!rows([&](size_t x,size_t y){
                size_t i=x+y*size_t(width_);
                next.status[i]=updatedStatus(previous.status[i],next.scalar[0][i],
                                             occupancy_[0][i],occupancy_[1][i]);
            }))return false;
            break;
        case 16:
            if(!rows([&](size_t x,size_t y){
                next.scalar[5][x+y*size_t(width_)]=next.squares[squareIndex(x,y)][5];
            }))return false;
            break;
        case 23:
            demand(bool(sources.updateStates),"SAIMap requires its side's actual strategy-state update");
            sources.updateStates(next.friendly,next.enemy);
            break;
        case 24:
            occupancy_[0].reset();occupancy_[1].reset();
            phase_=0;active_=1-active_;
            return true;
        default:
            throw std::runtime_error("SAIMap invalid update phase");
        }
        ++phase_;
        resume_=0;
        if(expired())return false;
    }
}
}

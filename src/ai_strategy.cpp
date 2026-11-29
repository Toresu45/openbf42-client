// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_strategy.hpp"
#include "ai_strategic_map.hpp"
#include "ai_strategic_area_registry.hpp"
#include "binary.hpp"
#include <cmath>
#include <cstring>
#pragma STDC FP_CONTRACT OFF
namespace bf {
float AiStrategyCondition::compare(float a,float b)const{
    if(comparison<0||comparison>8||form<0||form>2)return 0;
    const bool quotient=comparison>=3&&comparison<=5;
    const int operation=comparison%3;
    float result=0;
    if(form==0){
        if(quotient&&b==0)return operation==1?1.f:-1.f;
        const float value=quotient?a/b:a-b;
        const bool yes=operation==0?value==target:operation==1?value>=target:value<=target;
        return yes?1.f:-1.f;
    }
    if(quotient&&b==0)result=operation==1?1000.f:-1000.f;
    else {
        const float value=(quotient?a/b:a-b)-target;
        result=operation==0?-std::fabs(value):operation==1?value:-value;
    }
    if(form==2){const float sign=result>0?1.f:result<0?-1.f:0.f;const float squared=result*result;result=sign*squared;}
    return result;
}
float AiStrategyValues::conditionalValue(size_t index)const{
    demand(index!=12 || fastAttackDefined,"FastAttack condition requires an established strategic map fast threshold");
    return at(index);
}
float AiStrategyCondition::evaluate(const AiStrategyValues& friendly,const AiStrategyValues& enemy)const{
    demand(conditional>=0&&size_t(conditional)<friendly.size(),"Native guard: invalid original strategy conditional index");
    if(kind==Constant)return compare((side==0?friendly:enemy).conditionalValue(size_t(conditional)),constant);
    if(side<0||side>2)return 0;
    const auto& first=side==1?enemy:friendly;const auto& second=side==0?friendly:enemy;
    const int right=kind==Homogeneous?conditional:otherConditional;
    demand(right>=0&&size_t(right)<second.size(),"Native guard: invalid second strategy conditional index");
    return compare(first.conditionalValue(size_t(conditional)),second.conditionalValue(size_t(right)));
}
float AiStrategyPrerequisite::evaluate(const AiStrategyValues& friendly,const AiStrategyValues& enemy,bool active)const{
    float total=0;
    for(const auto& item:conditions){
        demand(bool(item.first),"Missing original strategy condition");const auto& condition=*item.first;
        if(!active&&condition.abort)continue;
        float value=condition.evaluate(friendly,enemy)*item.second;
        switch(condition.strength){
        case 0:case 1:if(value<0)return 0;break;
        case 2:if(value>0)return 0;break;
        case 4:if(value<0)value=0;break;
        case 5:if(value>0)value=0;break;
        default:break;
        }
        total+=value;
    }return total;
}
AiStrategy::AiStrategy():tree(std::make_shared<AiTemperatureTreeModifiers>()){
    for(auto& row:objectModifiers)row.fill(1.f);
}
float AiStrategy::objectModifier(int id)const{
    return id>=0 && size_t(id)<specificObjectModifiers.size() ? float(specificObjectModifiers[size_t(id)]) : 1.f;
}
float AiStrategy::calculate(const AiStrategyValues& friendly,const AiStrategyValues& enemy,const AiStrategy* previous)const{
    if(!requiredPrevious.empty()&&!requiredPrevious.count(previous))return 0;
    if(prohibitedPrevious.count(previous))return 0;
    demand(bool(prerequisite),"Missing original strategy prerequisite");
    return prerequisiteWeight*prerequisite->evaluate(friendly,enemy,previous==this);
}
namespace {
int named(const std::string& value,const std::vector<std::string>& names){for(size_t i=0;i<names.size();++i)if(value==names[i])return int(i);return int(names.size());}
int conditional(const std::string& value){
    static const std::vector<std::string> names={"Carrier","HeavyNaval","LCVP","Naval","Bomber","Fighter","AntiAir","Air","Infantry","Artillery","AntiTank","HeavyAttack","FastAttack","Security","AverageStrategicStrength","AttackStrategicStrength","DefenceStrategicStrength","Ticket","ControlPoint","Time","StartTime","Attacks","Defences","NumberOfFriendlyAreas","NumberOfNeutralAreas","NumberOfHostileAreas","Flank","Base","Close","Centre","Remote","Route","Bridge","North","West","South","East","FrontFlank","FrontBase","FrontClose","FrontCentre","FrontRemote","FrontNeutral","Front","Safe","EnemyObject","UnReachable","UnitConstant"};
    return value=="Infantery"?8:named(value,names);
}
int comparison(const std::string& value){
    const int op=named(value,{"Equal","EqualGreater","EqualSmaller","Quotient","QuotientGreater","QuotientSmaller","Difference","DifferenceGreater","DifferenceSmaller"});
    return op<9?op:named(value,{"=",">=","<=","/",">/","</","-",">-","<-"});
}
float number(const std::string& s){size_t used=0;const float n=std::stof(s,&used);demand(used==s.size(),"Invalid strategy float argument");return n;}
}
const AiStrategy* AiStrategyRegistry::forcedStrategy(int side)const{
    demand(side==1 || side==2,"SAI forced strategy outside team slots");
    return forced_[size_t(side-1)].get();
}
void AiStrategyRegistry::forceStrategy(const std::string& name,int side){
    if(side==1 || side==2)forced_[size_t(side-1)]=strategy(name);
}
std::shared_ptr<AiStrategy> AiStrategyRegistry::strategy(const std::string& name)const{auto i=strategies_.find(name);return i==strategies_.end()?nullptr:i->second;}
std::shared_ptr<AiStrategyCondition> AiStrategyRegistry::condition(const std::string& name)const{auto i=conditions_.find(name);return i==conditions_.end()?nullptr:i->second;}
AiStartupCommandResult AiStrategyRegistry::dispatch(const AiStartupCommand& c){
    const auto cmd=canonical(c.name);const auto& a=c.args;
    const bool makeConstant=cmd=="aistrategy.createconstantcondition",makeHomogeneous=cmd=="aistrategy.createhomogenouscondition",makeHeterogeneous=cmd=="aistrategy.createheterogeneouscondition";
    const bool create=makeConstant||makeHomogeneous||makeHeterogeneous;
    const bool modifier=cmd=="aistrategy.setstrategicobjectsmodifier",aggression=cmd=="aistrategy.aggression";
    const bool attacks=cmd=="aistrategy.numberofattacks",defences=cmd=="aistrategy.numberofdefences";
    if(!create&&!modifier&&!aggression&&!attacks&&!defences&&cmd!="aistrategy.setconditionstrength"&&cmd!="aistrategy.setisabortcondition"&&cmd!="aistrategy.createprerequisite"&&cmd!="aistrategy.addcondition"&&cmd!="aistrategy.createstrategy"&&cmd!="aistrategy.setprerequisite"&&cmd!="aistrategy.timelimit")return {};
    try{
        if(modifier){
            demand(strategy_ && (a.size()==2 || a.size()==3),"Missing strategy or invalid strategic modifier arguments");
            const int type=originalAiStrategicObjectType(a[0]);
            demand(type>=0 && type<27,"Strategic object modifier type outside original table");
            const float value=number(a[1]);
            if(a.size()==3){
                const int status=named(a[2],{"Owned","Hostile","Neutral"});
                demand(status<3,"Strategic object status outside original modifier table");
                strategy_->objectModifiers[size_t(status)][size_t(type)]=value;
            }else{
                for(auto& row:strategy_->objectModifiers)row[size_t(type)]=value;
            }
        }else if(aggression||attacks||defences){
            demand(strategy_ && a.size()==1,"Missing strategy or strategy setting value");
            if(aggression)strategy_->aggression=number(a[0]);
            else{
                size_t used=0;
                const long long raw=std::stoll(a[0],&used,10);
                demand(used==a[0].size() && raw>=-int64_t(UINT32_MAX) && raw<=UINT32_MAX,
                    "Strategy count outside original unsigned word");
                (attacks ? strategy_->numberOfAttacks : strategy_->numberOfDefences)=uint32_t(raw);
            }
        }else if(create){
            demand(a.size()==(makeHomogeneous?4u:6u),"Incorrect original condition declaration arguments");
            if(conditions_.count(a[0])){condition_.reset();return {AiStartupCommandStatus::Rejected,"Original strategy condition already exists"};}
            auto v=std::make_shared<AiStrategyCondition>();v->kind=makeConstant?AiStrategyCondition::Constant:makeHomogeneous?AiStrategyCondition::Homogeneous:AiStrategyCondition::Heterogeneous;
            v->form=named(a[1],{"Crisp","Fuzzy","FuzzySqr"});v->comparison=comparison(a[2]);v->side=makeHomogeneous?2:named(a[3],{"Friendly","Enemy","Both"});v->conditional=conditional(a[makeHomogeneous?3:4]);
            demand(v->conditional<48,"Unsupported original strategy conditional");
            if(makeConstant)v->constant=number(a[5]);else if(makeHeterogeneous){v->otherConditional=conditional(a[5]);demand(v->otherConditional<48,"Unsupported second strategy conditional");}
            conditions_.emplace(a[0],v);condition_=v;
        }else if(cmd=="aistrategy.createprerequisite"){
            demand(a.size()==1,"Incorrect prerequisite declaration arguments");demand(!prerequisites_.count(a[0]),"Duplicate strategy prerequisite requires original manager failure path");prerequisite_=std::make_shared<AiStrategyPrerequisite>();prerequisites_.emplace(a[0],prerequisite_);
        }else if(cmd=="aistrategy.addcondition"){
            demand(a.size()==2&&bool(prerequisite_),"Missing active prerequisite or condition arguments");auto value=condition(a[0]);demand(bool(value),"Unknown original strategy condition");prerequisite_->conditions.emplace_back(value,number(a[1]));
        }else if(cmd=="aistrategy.createstrategy"){
            demand(a.size()==1&&!strategies_.count(a[0]),"Invalid/duplicate strategy declaration");strategy_=std::make_shared<AiStrategy>();strategy_->name=a[0];strategies_.emplace(a[0],strategy_);
        }else if(cmd=="aistrategy.setprerequisite"||cmd=="aistrategy.timelimit"){
            demand(a.size()==1&&bool(strategy_),"Missing active strategy or argument");
            if(cmd=="aistrategy.setprerequisite"){auto i=prerequisites_.find(a[0]);demand(i!=prerequisites_.end(),"Unknown original prerequisite");strategy_->prerequisite=i->second;}
            else strategy_->timeLimit=number(a[0]);
        }else {
            demand(a.size()==1&&bool(condition_),"Missing active original condition or argument");
            if(cmd=="aistrategy.setconditionstrength")condition_->strength=named(a[0],{"Required","RequiredPositive","RequiredNegative","Advisory","AdvisoryPositive","AdvisoryNegative"});
            else condition_->abort=number(a[0])!=0;
        }
        return {AiStartupCommandStatus::Applied,{}};
    }catch(const std::exception& e){return {AiStartupCommandStatus::Rejected,e.what()};}
}
void AiStrategyChoice::add(std::shared_ptr<AiStrategy> value){demand(bool(value),"Missing original strategy");entries_.push_back({std::move(value),0,0,0,1});current_=0;}
const AiStrategy& AiStrategyChoice::current()const{demand(!entries_.empty(),"Native guard: no registered SAI strategy");return *entries_[current_].strategy;}
bool AiStrategyChoice::change(size_t i,const AiStrategyChoiceServices& p){
    if(i==current_)return false;
    current_=i;
    demand(bool(p.changeAssignments),"Missing original changeStrategy assignment effects");
    p.changeAssignments(*entries_[i].strategy);
    demand(bool(p.time),"Missing original changeStrategy timer");
    const float now=float(p.time());
    entries_[current_].started=now;
    entries_[current_].repeats=1;
    return true;
}
bool AiStrategyChoice::choose(const AiStrategyValues& friendly,const AiStrategyValues& enemy,const AiStrategyChoiceServices& p,const AiStrategy* forced){
    const AiStrategy* old=&current();
    if(forced){forced->calculate(friendly,enemy,old);bool changed=false;for(size_t i=0;i<entries_.size();++i)if(entries_[i].strategy.get()==forced)changed=change(i,p)||changed;return changed;}
    bool changed=false;
    for(auto& item:entries_){
        item.nextWeight=item.strategy->calculate(friendly,enemy,old);if(item.nextWeight<0)item.nextWeight=0;
        const float ratio=item.nextWeight==0?(item.weight==0?1.f:0.f):item.weight/item.nextWeight;
        if(double(ratio)<=.83||double(ratio)>=1.2)changed=true;
    }
    auto& active=entries_[current_];
    if(!changed){
        demand(bool(p.time),"Missing original SAI strategy timer");
        const float power=float(std::pow(.5,double(active.repeats)));const float fraction=(.5f-power)/.5f;
        const float threshold=active.strategy->timeLimit*(1.f+fraction);const float elapsed=float(p.time()-double(active.started));
        if(!(threshold<=elapsed))return false;
        uint32_t bits;std::memcpy(&bits,&active.repeats,4);++bits;std::memcpy(&active.repeats,&bits,4);
    }
    float total=0;for(auto& item:entries_){item.weight=item.nextWeight;total+=item.nextWeight>0?item.nextWeight:0.f;}
    demand(bool(p.sharedUniform),"Missing original shared strategy random stream");
    float remaining=total*p.sharedUniform();size_t i=0;
    for(;i<entries_.size();++i){remaining-=entries_[i].weight>0?entries_[i].weight:0.f;if(remaining<=0)break;}
    if(i==entries_.size())--i;
    return change(i,p);
}
}

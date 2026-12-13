// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_bot_morale.hpp"
#include "binary.hpp"
#include <cmath>
#include <cctype>
namespace bf {
const AiMoralMode& AiMoralBand::select(const std::function<float()>& random){
    demand(bool(random),"Original moral selection requires the shared DICE random stream");
    demand(!modes.empty()&&modes.size()<=65535,"Native moral mode allocation guard");
    const float value=random();float sum=0;size_t i=0;
    for(;i<modes.size();++i){sum=float(sum+modes[i].probability);if(sum>value)break;}
    selected=uint16_t(i);
    // Retail stores count then indexes beyond its arrays when the cumulative
    // probability never exceeds the draw. Do not normalize, clamp or redraw.
    demand(i<modes.size(),"Original moral probability selection fell outside its modes");
    return modes[i];
}
std::shared_ptr<AiMoralAdmin> AiMoralRegistry::find(const std::string& name){
    auto& value=named_[name];if(value||name!="default")return value;
    demand(bool(behaviorCount_),"Original moral default requires registered behavior count");
    const int count=behaviorCount_();demand(count>=0&&count<=255,"Native moral behavior allocation guard");
    auto band=std::make_shared<AiMoralBand>();
    band->modes.push_back({1,std::make_shared<const std::vector<float>>(size_t(count),1),true});
    value=std::make_shared<AiMoralAdmin>();value->thresholds={0,1};value->bands.push_back(std::move(band));return value;
}
std::shared_ptr<AiMoralAdmin> AiMoralRegistry::standard(int side)const{auto i=standard_.find(side);return i==standard_.end()?nullptr:i->second;}
AiStartupCommandResult AiMoralRegistry::dispatch(const AiStartupCommand& c){
    std::string name=c.name;for(char& x:name)x=char(std::tolower(static_cast<unsigned char>(x)));
    if(name!="aisettings.setstandardmoraladmin")return {};
    try{
        demand(c.args.size()==2,"setStandardMoralAdmin arguments");size_t used=0;const long side=std::stol(c.args[1],&used);
        demand(used==c.args[1].size()&&side>=0&&side<=2,"Native standard moral side guard");
        if(auto admin=find(c.args[0]))standard_[int(side)]=std::move(admin);
        return {AiStartupCommandStatus::Applied,{}};
    }catch(const std::exception& e){return {AiStartupCommandStatus::Rejected,e.what()};}
}
float AiBotWeightArray::get(size_t i)const{demand(known_.at(i),"Original computed weight is unwritten");return values_.at(i);}
void AiBotWeightArray::set(size_t i,float v){values_.at(i)=v;known_.at(i)=true;}
const std::vector<float>& AiBotWeightArray::values()const{
    demand(std::all_of(known_.begin(),known_.end(),[](bool x){return x;}),"Original computed weight array contains unwritten values");return values_;
}
AiBotMorale::AiBotMorale(std::shared_ptr<const std::vector<float>> basic,
    std::shared_ptr<const std::vector<float>> personality,std::shared_ptr<AiMoralAdmin> admin,
    std::function<float()> random,float initial,float sensitivity):basic_(std::move(basic)),
    personality_(std::move(personality)),admin_(std::move(admin)),random_(std::move(random)),
    ownedWeights_(std::make_unique<AiBotWeightArray>()),ownedState_(std::make_unique<AiBotMoralState>()),
    weights_(*ownedWeights_),state_(*ownedState_){
    demand(basic_&&personality_&&basic_->size()==personality_->size()&&basic_->size()<=255,"Original moral basic/personality arrays unavailable");
    state_.morale=initial;state_.sensitivity=sensitivity;
    state_.orders=std::make_shared<const std::vector<float>>(basic_->size(),1);weights_.resize(basic_->size());
}
AiBotMorale::AiBotMorale(std::shared_ptr<const std::vector<float>> basic,
    std::shared_ptr<const std::vector<float>> personality,std::shared_ptr<AiMoralAdmin> admin,
    std::function<float()> random,AiBotWeightArray& weights,AiBotMoralState& state,
    std::function<uint8_t()> count):basic_(std::move(basic)),personality_(std::move(personality)),
    admin_(std::move(admin)),random_(std::move(random)),weights_(weights),state_(state),count_(std::move(count)){
    demand(bool(count_),"Assigned BotMain morale requires its actual static behavior-byte producer");
}
bool AiBotMorale::evaluate(){
    demand(admin_&&!admin_->bands.empty()&&admin_->bands.size()<=255&&admin_->thresholds.size()==admin_->bands.size()+1,"Original moral admin unavailable or outside native allocation");
    size_t band=0;
    if(!(state_.morale<admin_->thresholds[0])){
        for(band=0;band<admin_->bands.size();++band)if(state_.morale<admin_->thresholds[band+1])break;
        if(band==admin_->bands.size()){
            state_.morale=admin_->thresholds.back(); // Original setMoral precedes unsafe index use.
            demand(false,"Original moral upper-bound path leaves its band index uninitialized; not admitted");
        }
    }
    if(band==state_.mode)return false;
    demand(bool(admin_->bands[band]),"Original moral band missing");
    const auto& selected=admin_->bands[band]->select(random_);
    state_.modifiers=selected.modifiers;state_.takingOrders=selected.takingOrders;
    calculate();state_.mode=uint8_t(band);return true;
}
bool AiBotMorale::update(float delta){state_.morale=std::fma(state_.sensitivity,delta,state_.morale);return evaluate();}
void AiBotMorale::calculate(){
    // calculateMods reads the published byte once, before any array access.
    const size_t count=count_?size_t(count_()):weights_.size();
    for(size_t i=0;i<count;++i){
        demand(basic_&&personality_&&state_.modifiers&&i<basic_->size()&&i<personality_->size()&&
            i<state_.modifiers->size()&&i<weights_.size(),"Original moral modifier read/write outside established allocation");
        float combined;
        if(state_.takingOrders){
            demand(!state_.ordersExpired,"Original order modifier pointer expired");
            float order;
            if(state_.temporaryOrders)order=state_.temporaryOrders->get(i);
            else{demand(state_.orders&&i<state_.orders->size(),"Original order modifier pointer unavailable");order=(*state_.orders)[i];}
            combined=float((*state_.modifiers)[i]*float((*personality_)[i]*order));
        }else combined=float((*personality_)[i]*(*state_.modifiers)[i]);
        weights_.set(i,float((*basic_)[i]*combined));
    }
}
bool AiBotMorale::receiveOrderWeights(std::shared_ptr<const std::vector<float>> orders){
    demand(bool(state_.modifiers),"Original moral initialization must precede orders");
    if(!state_.takingOrders)return false;
    demand(bool(orders),"Original order modifiers unavailable");
    state_.orders=std::move(orders);state_.ordersExpired=false;state_.temporaryOrders=nullptr;calculate();return true;
}
bool AiBotMorale::receiveOrderWeightsAndTargets(std::shared_ptr<const std::vector<float>> orders,const std::function<void()>& targets){
    demand(bool(state_.modifiers),"Original moral initialization must precede orders");
    if(!state_.takingOrders)return false;
    demand(orders&&bool(targets),"Original full order modifiers/targets unavailable");
    state_.orders=std::move(orders);state_.ordersExpired=false;state_.temporaryOrders=nullptr;targets();calculate();return true;
}
const std::vector<float>& AiBotMorale::weights()const{demand(bool(state_.modifiers),"Original moral weights not initialized");return weights_.values();}
}

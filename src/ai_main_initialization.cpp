// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_main_initialization.hpp"
#include "ai_environment_runtime.hpp"
#include "ai_render_resources.hpp"
#include "binary.hpp"
namespace bf {
AiMainInitialization::AiMainInitialization()=default;
AiMainInitialization::~AiMainInitialization(){
    // Native host-lifetime cleanup, not the retail Main destructor. Keep old
    // environments alive throughout repeated successful initialize calls.
    for(auto& environment:allocations_)environment.reset();
}
std::string AiMainInitialization::initialize(int value,AiEnvironmentGlobals& globals,
    const AiEnvironmentGridSources& settings,const AiInformationGridProviders& information,
    AiRenderUtil& render){
    return initialize(value,&globals,settings,&information,&render);
}
std::string AiMainInitialization::initialize(int,AiEnvironmentGlobals* globals,
    const AiEnvironmentGridSources& settings,const AiInformationGridProviders* information,
    AiRenderUtil* render){
    demand(!failed_,"Interrupted Main initialization cannot be replayed");
    completed_=false;
    try{
        std::string result="AIMain initiated."; //Hidden returned-string object, before +7c.
        initialized_=1;
        demand(globals&&information,"Main init requires actual environment publication and Information providers");
        auto environment=std::make_unique<AiEnvironmentRuntime>(*globals,settings,*information);
        auto* created=environment.get();
        allocations_.push_back(std::move(environment));
        environment_=created; //Main+84 is written only after the constructor returns.
        demand(render,"Main init reached absent actual render utility");
        (void)render->initialize(); //Original does not test the constant return value.
        completed_=true;
        return result;
    }catch(...){failed_=true;throw;}
}
}

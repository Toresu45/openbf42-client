// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_vehicle_control.hpp"

namespace bf {
struct AiVehicleControl::Impl {
    VehicleCollisionGraph& graph;
    VehiclePosition position;
    std::shared_ptr<AiControlTemplateState> shared;
    std::function<int()> activeCameraIndex;
    struct Record {AiLiveInformationWorld& world;const AiLiveInformation& identity;};
    std::map<uint32_t,Record> records;
    bool initialized=false;

    Impl(VehicleCollisionGraph& g,const VehiclePosition& p,std::shared_ptr<AiControlTemplateState> s,std::function<int()> index)
        :graph(g),position(p),shared(std::move(s)),activeCameraIndex(std::move(index)){
        demand(g.model.nodes.at(p.owner).type=="playercontrolobject" && shared && shared->declaration && !shared->declaration->retired,
            "Vehicle ControlInfo requires an actual PCO and live declaration");
        for(auto node:p.cameras)demand(g.model.nodes.at(node).type=="camera","PCO camera entry is not a camera");
    }
    M4 body()const{return graph.nodes[position.owner]->object.worldTransform();}
    M4 camera(size_t node)const{return graph.nodes[node]->object.worldTransform();}
    void initialize(){
        std::optional<std::function<M4()>> firstCamera;
        if(!position.cameras.empty())firstCamera=[this]{return camera(position.cameras.front());};
        shared->initialize([this]{return body();},firstCamera);
        initialized=true;
    }
    void require(uint32_t h)const{
        const auto i=records.find(h);
        demand(i!=records.end() && i->second.world.lookup(h)==&i->second.identity,"Vehicle ControlInfo generation expired");
    }
    M4 activeCamera()const{
        const auto& cameras=position.cameras;
        if(cameras.empty())return body();
        if(cameras.size()==1)return camera(cameras.front());
        demand(bool(activeCameraIndex),"Multiple PCO cameras require the actual selected index");
        const int index=activeCameraIndex();
        if(index<0 || size_t(index)>=cameras.size())return body();
        return camera(cameras[size_t(index)]);
    }
    M4 base()const{return originalMatrixMultiply(shared->relative,body());}
};
AiVehicleControl::AiVehicleControl(VehicleCollisionGraph& graph,const VehiclePosition& position,
        std::shared_ptr<AiControlTemplateState> shared,std::function<int()> index)
    :impl_(std::make_shared<Impl>(graph,position,std::move(shared),std::move(index))){}
AiLiveObjectPlugin AiVehicleControl::livePlugin(AiLiveInformationWorld& world){
    auto src=impl_;
    AiLiveObjectPlugin out;
    out.initialize=[src]{src->initialize();};
    out.positionChanged=[]{}; // inherited empty AIObjectPlugIn handler
    out.createInformation=[src,&world](uint32_t h)->std::optional<AiLiveInformationPlugin>{
        auto* info=world.lookup(h);
        demand(src->initialized && info && info->object==&src->graph.nodes[src->position.owner]->object,
            "Vehicle ControlInfo factory reached a different PCO generation");
        demand(src->records.try_emplace(h,Impl::Record{world,*info}).second,"Duplicate vehicle ControlInfo generation");
        AiLiveInformationPlugin result;
        result.slot=5;result.update=[](float){}; // IPIControlInfo::setTime 8dbbec
        auto key=std::make_shared<uint32_t>(h);
        result.destroy=[src,key]{demand(src->records.erase(*key)==1,"Vehicle ControlInfo destroyed twice");};
        result.rebindHandle=[src,key](uint32_t destination){auto node=src->records.extract(*key);demand(!node.empty(),"Control migration lost retained record");node.key()=destination;demand(src->records.insert(std::move(node)).inserted,"Control destination collision");*key=destination;};
        return result;
    };
    return out;
}
const AiControlProperty& AiVehicleControl::property(uint32_t h)const{impl_->require(h);return impl_->shared->values;}
bool AiVehicleControl::hasInformation(const AiLiveInformation& info)const{
    const auto i=impl_->records.find(info.handle);
    return i!=impl_->records.end() && &i->second.identity==&info && i->second.world.lookup(info.handle)==&info;
}
M4 AiVehicleControl::cameraTransformation(uint32_t h)const{impl_->require(h);return impl_->activeCamera();}
M4 AiVehicleControl::cameraBaseTransformation(uint32_t h)const{impl_->require(h);return impl_->base();}
V3 AiVehicleControl::cameraBasePosition(uint32_t h)const{impl_->require(h);return originalAiCameraBasePosition(impl_->shared->relative,impl_->body());}
V3 AiVehicleControl::cameraRelativeRotation(uint32_t h)const{
    impl_->require(h);demand(impl_->shared->reverseProduct.has_value(),"ControlInfo lacks the first camera transformation");
    (void)originalMatrixMultiply(impl_->body(),*impl_->shared->reverseProduct);
    const auto base=impl_->base();return originalAiCameraRelativeRotation(base,impl_->activeCamera());
}
bool AiVehicleControl::validateDirection(uint32_t h,V3 direction,bool yaw,bool pitch)const{
    impl_->require(h);return originalAiValidateCameraDirection(impl_->shared->values,impl_->base(),direction,yaw,pitch);
}
bool AiVehicleControl::validateObjectDirection(V3 direction)const{
    demand(impl_->initialized,"AI camera direction requires the initialized object ControlInfo");
    return originalAiValidateCameraDirection(impl_->shared->values,impl_->base(),direction,true,true);
}
bool AiVehicleControl::validatePosition(uint32_t h,V3 position)const{
    impl_->require(h);return originalAiValidateCameraPosition(impl_->shared->values,impl_->base(),position);
}
AiCameraBasis AiVehicleControl::cameraBasis(uint32_t h)const{
    const auto matrix=cameraTransformation(h);AiCameraBasis result;
    for(unsigned i=0;i<3;++i){result.right[i]=matrix.columns[0][i];result.up[i]=matrix.columns[1][i];result.forward[i]=matrix.columns[2][i];}
    return result;
}
}

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "remote_actor_world143.hpp"
#include "object_initialization.hpp"
#include "object_rotational149.hpp"
#include <deque>

namespace bf {
// A gunner's PCO can have input-driven camera parents with no network
// component. The descriptor cannot supply those axes when it rewinds the
// station. Retain the state immediately before each locally sampled action.
class RemoteStationPrediction182 {
    struct Pose {ObjectRotationalConstruction149 state;M4 relative;};
    struct Frame {uint32_t sequence;std::vector<Pose> poses;};
    ObjectNode* station_=nullptr;
    std::vector<ObjectNode*> axes_;
    std::deque<Frame> frames_;
public:
    void clear(){station_=nullptr;axes_.clear();frames_.clear();}
    void beforeInput(RemoteActorWorld143& actors,ObjectNode& station,uint32_t sequence){
        if(station_!=&station){
            clear();station_=&station;
            if(auto* pco=actors.directPlayerControl(station))
                for(auto* node:pco->inputObjects)if(node->templateClass==0x947d&&!actors.vehiclePart(*node))axes_.push_back(node);
        }
        if(axes_.empty()||(!frames_.empty()&&frames_.back().sequence==sequence))return;
        auto& frame=frames_.emplace_back();frame.sequence=sequence;frame.poses.reserve(axes_.size());
        for(auto* node:axes_)frame.poses.push_back({*actors.owner(*node)->rotational(),node->relativeTransform()});
    }
    std::optional<uint32_t> acknowledge(ObjectNode& station,uint32_t sequence){
        if(station_!=&station)return {};
        while(!frames_.empty()&&int32_t(frames_.front().sequence-sequence)<=0)frames_.pop_front();
        return frames_.empty()?std::nullopt:std::optional<uint32_t>(frames_.front().sequence);
    }
    void rewind(RemoteActorWorld143& actors){
        const auto& poses=frames_.front().poses;
        for(size_t i=0;i<axes_.size();++i){
            *actors.owner(*axes_[i])->rotational()=poses[i].state;
            originalSetObjectRelativeTransformation(*axes_[i],poses[i].relative);
        }
        frames_.clear();
    }
};
}

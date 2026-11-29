// SPDX-License-Identifier: GPL-3.0-or-later
#include "soldier_skeleton_collision.hpp"
#include "collision_transform.hpp"
#include <algorithm>
#include <climits>
#include <set>
#include <sstream>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
float dot(V3 a,V3 b){return std::fma(a.z,b.z,std::fma(a.x,b.x,a.y*b.y));}
std::string unquote(std::string s){if(s.size()>1&&s.front()=='"'&&s.back()=='"')return s.substr(1,s.size()-2);return s;}
}
float soldierSegmentDistanceSquared(V3 a,V3 b,V3 c,V3 d) {
    // checkCapsuleCollision0x323b90. Region branches and float evaluation
    // follow PPC assembly; the decompiler could not recover this function.
    const V3 u=b-a,v=d-c,w=a-c;
    const float A=dot(u,u),B=-dot(u,v),C=dot(v,v),D=dot(w,u),E=-dot(w,v),F=dot(w,w);
    const float det=std::abs(std::fma(A,C,-(B*B)));
    auto bottomEnd=[&]{return F+std::fma(2.f,D,A);};
    auto leftEnd=[&]{return F+std::fma(2.f,E,C);};
    auto bottomInterior=[&]{return std::fma(D,-D/A,F);};
    auto leftInterior=[&]{return std::fma(E,-E/C,F);};
    auto bottom=[&]{return D>=0?F:(-D>=A?bottomEnd():bottomInterior());};
    auto left=[&]{return E>=0?F:(-E>=C?leftEnd():leftInterior());};
    const float g=B+D,h=B+E;
    auto topInterior=[&]{return F+std::fma(2.f,E,std::fma(g,-g/A,C));};
    auto topEnd=[&]{return std::fma(2.f,E+g,F+(A+C));};
    auto top=[&]{return g>=0?leftEnd():(-g>=A?topEnd():topInterior());};
    auto right=[&]{
        if(h>=0)return bottomEnd();
        if(-h>=C)return std::fma(2.f,D+h,F+(A+C));
        return F+std::fma(2.f,D,std::fma(h,-h/C,A));
    };
    float result;
    if(det>=9.999999747378752e-6f) {
        const float s=std::fma(B,E,-(C*D)),t=std::fma(B,D,-(A*E));
        if(s>=0) {
            if(s<=det) {
                if(t<0)result=bottom();
                else if(t>det)result=top();
                else {
                    const float inverse=1.f/det,ss=s*inverse,tt=t*inverse;
                    float q=std::fma(B,ss,C*tt),p=std::fma(A,ss,B*tt);
                    q=std::fma(2.f,E,q);p=std::fma(2.f,D,p);
                    result=F+std::fma(ss,p,tt*q);
                }
            }else if(t<0)result=-D<A?(D>=0?F:bottomInterior()):right();
            else if(t<=det)result=right();
            else result=-g<=A?(g>=0?leftEnd():topInterior()):right();
        }else if(t<0)result=D<0?(-D>=A?bottomEnd():bottomInterior()):left();
        else if(t<=det)result=left();
        else result=g<0?(-g>=A?topEnd():topInterior()):left();
    }else if(B>0) {
        if(D>=0)result=F;
        else if(-D<=A)result=bottomInterior();
        else {
            const float q=-(A+D);
            if(q>=B)result=std::fma(2.f,E+(B+D),F+(A+C));
            else {
                const float t=q/B,base=F+std::fma(2.f,D,A);
                result=std::fma(t,std::fma(C,t,2.f*(B+E)),base);
            }
        }
    }else {
        if(-D>=A)result=bottomEnd();
        else if(D<=0)result=bottomInterior();
        else if(D>=-B)result=leftEnd();
        else {const float t=-D/B;result=std::fma(t,std::fma(2.f,E,C*t),F);}
    }
    return std::abs(result); // fabs/frsp0x3242dc, no square root.
}
std::vector<SoldierCollisionBone> loadSoldierCollisionBones(
    const std::function<std::string(const std::string&)>& read,
    const std::string& source,const std::string& name) {
    std::vector<SoldierCollisionBone> out;std::set<std::string> stack;
    std::string active;bool skeleton=false;const auto requested=canonical(name);
    std::function<void(const std::string&)> visit;
    visit=[&](const std::string& path) {
        demand(stack.size()<32&&stack.insert(path).second,("Recursive collision-bone include: "+path).c_str());
        std::istringstream input(read(path));std::string line;size_t lineNumber=0;bool comment=false;
        while(std::getline(input,line)) {
            ++lineNumber;std::istringstream words(line);std::string key;words>>key;key=canonical(key);
            if(key=="beginrem"){comment=true;continue;}if(key=="endrem"){comment=false;continue;}
            if(comment||key.empty()||key=="rem")continue;
            try {
                if(key=="run"||key=="include") {
                    std::string child,extra;words>>child;demand(!child.empty()&&!(words>>extra),"Unresolved collision-bone include");
                    auto next=(std::filesystem::path(path).parent_path()/unquote(child)).lexically_normal();
                    if(!next.has_extension())next+=".con";visit(canonical(next.generic_string()));
                }else if(key=="objecttemplate.create"){std::string type;words>>type>>active;active=canonical(active);}
                else if(key=="objecttemplate.active"){words>>active;active=canonical(active);}
                else if(active==requested&&key=="objecttemplate.createskeleton") {
                    demand(!skeleton,"Repeated collision skeleton creation is unresolved");skeleton=true;
                }else if(active==requested&&key=="objecttemplate.setskeletoncollisionbone"&&skeleton) {
                    SoldierCollisionBone bone;std::string extra;
                    demand(bool(words>>bone.name>>bone.threshold>>bone.shift>>bone.material)&&!(words>>extra),
                        "Invalid collision bone declaration");
                    demand(std::isfinite(bone.threshold)&&std::isfinite(bone.shift),"Nonfinite collision bone");
                    std::replace(bone.name.begin(),bone.name.end(),'_',' ');out.push_back(std::move(bone));
                }
            }catch(const std::exception& e){throw std::runtime_error(path+":"+std::to_string(lineNumber)+": "+e.what());}
        }
        demand(!comment,("Unclosed collision-bone comment: "+path).c_str());stack.erase(path);
    };visit(source);return out;
}
SoldierSkeletonCollision::SoldierSkeletonCollision(Vfs& v,const SoldierVisualDefinition& d):
    SoldierSkeletonCollision(v,decodeSkeleton(v.read(d.skeleton)),d.characterHeight,
        loadSoldierCollisionBones([&](const std::string& path){return v.text(path);},d.source,d.name)) {}
SoldierSkeletonCollision::SoldierSkeletonCollision(Vfs& v,SkeletalPose skeleton,float characterHeight,
    const std::vector<SoldierCollisionBone>& declarations):assets(&v),pose(std::move(skeleton)),height(characterHeight) {
    bones.resize(pose.bones.size());for(const auto& declaration:declarations)setBone(declaration);
}
void SoldierSkeletonCollision::setBone(SoldierCollisionBone declaration) {
    SoldierCollisionBoneTable::set(pose,std::move(declaration));
}
void SoldierCollisionBoneTable::set(const SkeletalPose& pose,SoldierCollisionBone declaration){
    const int index=pose.find(declaration.name);
    if(index<0||pose.bones[size_t(index)].parent<0)return;
    bones[size_t(index)]=std::move(declaration);sequence.push_back(unsigned(index));
}
bool SoldierSkeletonCollision::update(const Update& input,const AnimationStates& states,
    const AnimationInstance& lower,const AnimationInstance& upper,const SkeletalPose& visual,const AnimationRandom& random) {
    return updatePose(timer,pose,height,input,states,lower,upper,visual,random,[&](const std::string& path)->const BoneAnimation&{
        auto found=clips.find(path);
        if(found==clips.end())found=clips.emplace(path,decodeBoneAnimation(assets->read(path))).first;
        return found->second;
    });
}
bool SoldierSkeletonCollision::updatePose(float& timer,SkeletalPose& pose,float height,const Update& input,
    const AnimationStates& states,const AnimationInstance& lower,const AnimationInstance& upper,const SkeletalPose& visual,
    const AnimationRandom& random,const std::function<const BoneAnimation&(const std::string&)>& loadClip) {
    if(input.disabled||!input.hasPhysics)return false;
    demand(std::isfinite(input.seconds)&&input.seconds>=0,"Invalid collision skeleton update time");
    timer=timer-input.seconds;if(timer>0)return false;
    demand(std::isfinite(input.simulationFps)&&input.simulationFps>=1&&input.simulationFps<float(INT_MAX),
        "Invalid collision skeleton simulation FPS");
    demand(bool(random),"Collision skeleton requires shared original random stream");
    const auto draw=random();demand(draw<=uint32_t(INT_MAX),"Collision skeleton random outside signed rand range");
    const auto remainder=int(draw)%int(input.simulationFps);
    timer=float(remainder)/input.simulationFps+.5f;
    if(input.authoritative){demand(bool(input.refreshVisualAtFullDetail),"Authoritative hit skeleton requires original visual refresh");
        input.refreshVisualAtFullDetail();}
    if(input.firstPerson) {
        // forceUpdateAnimations 0x3a8aa8 samples the current state's third-person
        // clip regardless of the visual player's active clip or blend.
        for(const auto* instance:{&lower,&upper}){
            if(instance->current<0||size_t(instance->current)>=states.states.size())continue;
            const auto& clips=states.states[size_t(instance->current)].clips;
            if(clips.empty()||!clips[0].present)continue;
            const auto& clip=clips[0];loadClip(clip.path).apply(pose,instance->phase,1,clip.loop,0x1000a);
        }
        auto root=soldierSkeletonBasis();root.columns[3].y=height;pose.transform(root,-1);
    }else {
        demand(visual.world.size()==pose.bones.size(),"Collision/visual skeleton size mismatch");
        pose.world=visual.world;
    }
    return true;
}
std::optional<CollisionMeshHit> SoldierSkeletonCollision::query(const M4& world,V3 start,V3 delta) {
    auto hit=SoldierCollisionBoneTable::query(pose,world,start,delta);
    if(hit){lastBoneIndex=int(hit->face);lastWorldDelta=delta;}
    return hit;
}
std::optional<CollisionMeshHit> SoldierCollisionBoneTable::query(const SkeletalPose& pose,const M4& world,V3 start,V3 delta)const{
    const auto inverse=originalRigidInverse(world);
    const V3 localStart=originalTransformDirection(inverse,start-world.columns[3].xyz);
    const V3 localEnd=localStart+originalTransformDirection(inverse,delta);
    demand(pose.world.size()==pose.bones.size(),"Collision skeleton absolute pose unavailable");
    for(const auto index:sequence) {
        const auto& bone=pose.bones[index];const auto& spec=bones[index];
        const auto& matrix=pose.world[index];
        const V3 position=matrix.columns[3].xyz;
        V3 end=position,begin=pose.world.at(size_t(bone.parent)).columns[3].xyz;
        if(spec.shift!=0){const V3 offset=(end-begin)*spec.shift;begin=begin+offset;end=end+offset;}
        if(soldierSegmentDistanceSquared(begin,end,localStart,localEnd)<spec.threshold) {
            return CollisionMeshHit{originalTransformPoint(world,position),matrix.columns[0].xyz,-.1f,-.1f,spec.material,index};
        }
    }
    return {};
}
}

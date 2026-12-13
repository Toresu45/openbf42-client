// SPDX-License-Identifier: GPL-3.0-or-later
#include "animated_bundle_model.hpp"
#include "soldier_kit_geometry.hpp"
#include "binary.hpp"
#include "vehicle_model.hpp"
#include "collision_transform.hpp"
#include <sstream>
#include <algorithm>
#include <set>
namespace bf {
M4 animatedBundleBoneBasis() {
    // 0xca448..0xca464 initializes98c910, distinct from the soldier SKE basis.
    M4 out=matrix_identity_float4x4;out.columns[0].x=-1;out.columns[2].z=-1;return out;
}
M4 animatedBundleMainRoot(const M4& bone0,const M4& bone1) {
    // 0xc6cb0..0xc7a18: root-local * main-local * fixed mesh-axis conversion.
    return originalMatrixMultiply(animatedBundleBoneBasis(),originalMatrixMultiply(bone1,bone0));
}
namespace {
struct Command {std::string key,args;size_t line;};
std::vector<Command> commands(const std::string& text) {
    std::istringstream in(text);std::string line;size_t n=0;bool block=false;std::vector<Command> out;
    while(std::getline(in,line)) {
        ++n;std::istringstream words(line);std::string key,args;words>>key;key=canonical(key);
        if(key=="beginrem"){block=true;continue;}if(key=="endrem"){block=false;continue;}if(block||key.empty()||key=="rem")continue;
        std::getline(words,args);auto first=args.find_first_not_of(" \t\r");args=first==std::string::npos?"":args.substr(first,args.find_last_not_of(" \t\r")-first+1);
        out.push_back({key,args,n});
    }
    demand(!block,"Unclosed AnimatedBundle comment");return out;
}
std::vector<std::string> words(const std::string& text){std::istringstream in(text);std::string word;std::vector<std::string> out;while(in>>word)out.push_back(word);return out;}
}
SoldierVisualPart resolveSoldierChildVisual(Vfs& assets,SoldierVisualPart out) {
    std::string source;auto requested=canonical(out.name);
    // A soldier's ordered declaration file can redefine a shared head name.
    // Prefer that actual source; unrelated archetypes are not a global merge.
    auto declares=[&](const std::string& path) {
        for(const auto& c:commands(assets.text(path)))if(c.key=="objecttemplate.create") {
            const auto w=words(c.args);if(w.size()==2&&canonical(w[1])==requested)return true;
        }
        return false;
    };
    if(!out.source.empty()&&assets.contains(out.source)&&declares(out.source))source=out.source;
    if(source.empty())for(const auto& path:assets.names())if(path.rfind("objects/",0)==0&&std::filesystem::path(path).filename()=="objects.con")
        for(const auto& command:commands(assets.text(path)))if(command.key=="objecttemplate.create") {
            auto w=words(command.args);if(w.size()!=2||canonical(w[1])!=requested)continue;
            demand(source.empty(),"Ambiguous AnimatedBundle declaration");source=path;
        }
    demand(!source.empty(),"Missing AnimatedBundle declaration");std::string active,geometry;
    for(const auto& command:commands(assets.text(source))) {
        auto w=words(command.args);if(command.key=="objecttemplate.create"){demand(w.size()==2,"Invalid object declaration");active=canonical(w[1]);if(active==requested)out.type=canonical(w[0]);continue;}
        if(active!=requested)continue;
        if(command.key=="objecttemplate.geometry")geometry=canonical(command.args);
        else if(command.key=="objecttemplate.createskeleton")out.skeleton=canonical(command.args);
        else demand(command.key=="objecttemplate.name"||command.key=="objecttemplate.hasdynamicshadow","Unsupported resolved AnimatedBundle command");
    }
    demand(!geometry.empty(),"Soldier child lacks geometry");
    demand(out.type=="simpleobject"||(out.type=="animatedbundle"&&!out.skeleton.empty()),"Unsupported soldier visual child class or skeleton");
    out.source=source;active.clear();bool found=false;
    auto path=canonical((std::filesystem::path(source).parent_path()/"geometries.con").generic_string());
    for(const auto& command:commands(assets.text(path))) {
        auto w=words(command.args);if(command.key=="geometrytemplate.create"){
            demand(w.size()==2,"Invalid geometry declaration");active=canonical(w[1]);if(active==geometry){demand(!found&&canonical(w[0])=="animatedmesh","Unsupported AnimatedBundle geometry");found=true;}continue;}
        if(active!=geometry)continue;
        if(command.key=="geometrytemplate.file"&&!command.args.empty())out.mesh=canonical(command.args);
        else if(command.key=="geometrytemplate.setskin")out.skin=canonical(command.args);
        else demand(command.key=="geometrytemplate.setlodrange"||command.key=="geometrytemplate.setlodpercent"||
            command.key=="geometrytemplate.hasdynamicshadow","Unsupported AnimatedBundle geometry property");
    }
    if(!found){
        const auto catalog=SoldierKitGeometryCatalog::load(assets);
        const auto shared=catalog->definitions.find(geometry);
        demand(shared!=catalog->definitions.end()&&shared->second.type=="animatedmesh",("Unresolved AnimatedBundle geometry: "+geometry).c_str());
        out.mesh=shared->second.file;out.skin=shared->second.skin;out.scale=shared->second.scale;
    }
    demand(!out.mesh.empty()&&!out.skin.empty(),"AnimatedBundle lacks authored mesh/skin");
    if(out.mesh.rfind("standardmesh/",0)!=0)out.mesh="standardmesh/"+out.mesh;
    if(std::filesystem::path(out.mesh).extension()!=".sm")out.mesh+=".sm";
    return out;
}
AnimatedBundleModel::AnimatedBundleModel(Vfs& v,SoldierVisualPart part):assets(&v),
    bindPose(decodeSkeleton(v.read(part.skeleton))),pose(bindPose),definition(std::move(part)),
    geometry(definition.mesh.empty()?SkinnedMesh{}:
        SkinnedMesh(loadVehicleMesh(v,definition.mesh),decodeTrackSkin(v.read(definition.skin)),pose)) {
    demand(definition.type=="animatedbundle"&&definition.randomVariants==0,"Unresolved animated bundle variant");
}
const BoneAnimation& AnimatedBundleModel::animation(const AnimationClip& clip){
    auto path=canonical(clip.path);if(std::filesystem::path(path).extension()!=".baf")path+=".baf";
    auto it=clips.find(path);if(it==clips.end())it=clips.emplace(path,decodeBoneAnimation(assets->read(path))).first;return it->second;
}
void AnimatedBundleModel::reset(){pose=bindPose;geometry.update(pose);}
void AnimatedBundleModel::replaceGeometry(const Mesh& mesh,TrackSkin skin){geometry=SkinnedMesh(mesh,std::move(skin),pose);geometry.update(pose);}
void AnimatedBundleModel::restoreLocalBindPose(){
    for(size_t n=0;n<pose.bones.size();++n)pose.bones[n].local=bindPose.bones[n].local;
}
void AnimatedBundleModel::setRelativeBoneTransform(size_t bone,const M4& value){pose.bones.at(bone).local=value;}
void AnimatedBundleModel::setPostAbsoluteBoneTransform(size_t bone,const M4& value){pose.bones.at(bone).postAbsolute=value;}
void bindAnimatedBundleSoldierBones(SkeletalPose& pose,const SkeletalPose& parent,size_t first,unsigned count) {
    demand(count&&count<=pose.bones.size()&&first+count<=parent.bones.size()&&parent.world.size()==parent.bones.size(),
        "Unresolved soldier child skeleton binding");
    for(unsigned n=0;n<count;++n) {
        pose.bones[n].local=n?parent.bones[first+n].local:parent.world[first];
        if(n&&parent.bones[first+n].postAbsolute)pose.bones[n].postAbsolute=parent.bones[first+n].postAbsolute;
    }
}
void AnimatedBundleModel::bindSoldierBones(const SkeletalPose& parent,size_t first,unsigned count) {
    bindAnimatedBundleSoldierBones(pose,parent,first,count);
}
void AnimatedBundleModel::update(const AnimationInstance& state) {update(&state);}
void AnimatedBundleModel::update(const AnimationInstance* state) {
    // AnimatedBundle::updateAnimations 0xc6a88..0xc6aa0 passes clip0/depth-1;
    // 0xc7a34..0xc7a40 transforms with null root. BFSoldier's axis conversion
    // belongs to that class and must not be applied to this independent SKE.
    if(state&&state->canSample(0)) {
        if(auto previous=state->previousAnimationClip())animation(*previous).apply(pose,state->previousPhase,1-state->blend,previous->loop);
        if(auto current=state->activeClip())animation(*current).apply(pose,state->phase,state->blend,current->loop);
    }
    pose.transform();geometry.update(pose);
}
}

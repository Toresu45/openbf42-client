// SPDX-License-Identifier: GPL-3.0-or-later
#include "online_movement_log.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <thread>
#include <unistd.h>


namespace bf {
namespace {
using Clock=std::chrono::steady_clock;
std::string label(const std::string& value){
    std::string out;
    for(unsigned char ch:value){
        if(out.size()==96)break;
        out+=((ch>='A'&&ch<='Z')||(ch>='a'&&ch<='z')||(ch>='0'&&ch<='9')||ch=='_'||ch=='-'||ch=='.'||ch==' ')?char(ch):'_';
    }
    return out;
}
struct Window {
    unsigned packets{},polls{},frames{},ticks{},unfocused{},batches{},corrections{},markers{};
    double maxPacketMs{},maxPollMs{},maxFrameMs{},maxQueueMs{},maxGhostGapMs{};
    uint32_t lastServerFrame{},maxServerStep{};
    int maxTicks{};
    PeerMovementStep peer;
    MovementCorrection position,aim;
    int64_t positionAt{},aimAt{},markerAt{},peerAt{};
};
void writeVelocity(FILE* file,const char* key,const std::optional<std::array<float,3>>& velocity){
    std::fprintf(file,",\"%s\":",key);
    if(velocity&&std::all_of(velocity->begin(),velocity->end(),[](float v){return std::isfinite(v);}))
        std::fprintf(file,"[%.5f,%.5f,%.5f]",(*velocity)[0],(*velocity)[1],(*velocity)[2]);
    else std::fputs("null",file);
}
void writeCorrection(FILE* file,const char* key,const MovementCorrection& c,int64_t at,bool includeVelocity){
    std::fprintf(file,",\"%s\":{\"at_ms\":%lld,\"server_frame\":%u,\"ack\":%u,\"same_ack\":%d,\"first_control\":%d,\"id\":%u,"
        "\"station\":\"%s\",\"path\":\"%s\",\"alive\":%d,\"prediction\":%d,\"pending\":%u,\"replayed\":%u,"
        "\"jump_m\":%.5f,\"aim_deg\":%.5f,\"ack_error_m\":%.5f,\"root\":\"%s\",\"xyz\":[%.3f,%.3f,%.3f],"
        "\"shift_xyz\":[%.5f,%.5f,%.5f],\"speed_mps\":%.3f,\"immersion\":%.3f,\"soldier_state\":%d",key,(long long)at,c.frame,c.ack,
        c.repeatedAck,c.firstControl,c.id,label(c.station).c_str(),c.path,c.alive,c.prediction,c.pending,c.replayed,
        c.displacement,c.aimDegrees,c.authorityError,label(c.vehicle).c_str(),c.position[0],c.position[1],c.position[2],
        c.shift[0],c.shift[1],c.shift[2],c.speed,c.immersion,c.soldierState);
    if(includeVelocity){
        writeVelocity(file,"predicted_ack_velocity_mps",c.predictedAckVelocity);
        writeVelocity(file,"server_ack_velocity_mps",c.serverAckVelocity);
    }
    std::fputc('}',file);
}
}
int64_t OnlineMovementLog::nowUs() noexcept{
    return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now().time_since_epoch()).count();
}
struct OnlineMovementLog::Impl {
    FILE* file=nullptr;
    std::mutex mutex;
    std::condition_variable wake;
    std::thread writer;
    bool stopping=false;
    std::atomic<bool> healthy{true};
    const int64_t start=nowUs();
    int64_t lastPacket{},lastPoll{},lastPong{},lastGhost{};
    uint32_t previousServerFrame{};
    bool previousFrameKnown=false;
    uint32_t rxGaps{},txLost{},stalls{},rtt{};
    Window window;

    int64_t elapsed()const{return (nowUs()-start)/1000;}
    void run(){
        int64_t begin=0;
        std::unique_lock lock(mutex);
        for(;;){
            wake.wait_for(lock,std::chrono::seconds(1),[this]{return stopping;});
            auto w=std::move(window);window={};
            const auto end=elapsed();
            const auto gaps=rxGaps,lost=txLost,stalled=stalls,ping=rtt;
            const auto sincePacket=lastPacket?(nowUs()-lastPacket)/1000:-1;
            const auto sincePong=lastPong?(nowUs()-lastPong)/1000:-1;
            const bool finish=stopping;
            lock.unlock();
            std::fprintf(file,"{\"type\":\"window\",\"from_ms\":%lld,\"to_ms\":%lld,\"packets\":%u,\"polls\":%u,"
                "\"rx_max_gap_ms\":%.2f,\"since_rx_ms\":%lld,\"poll_max_ms\":%.2f,\"rtt_ms\":%lld,\"rtt_age_ms\":%lld,"
                "\"rx_sequence_gaps_total\":%u,\"tx_lost_total\":%u,\"send_stalls_total\":%u,"
                "\"draws\":%u,\"unfocused_draws\":%u,\"frame_max_ms\":%.2f,\"ticks\":%u,\"ticks_max_per_draw\":%d,"
                "\"batches\":%u,\"last_server_frame\":%u,\"queue_max_ms\":%.2f,\"ghost_gap_ms\":%.2f,\"max_server_step\":%u,\"corrections\":%u,"
                "\"marks\":%u,\"mark_ms\":%lld",
                (long long)begin,(long long)end,w.packets,w.polls,w.maxPacketMs,(long long)sincePacket,w.maxPollMs,
                sincePong<0?-1LL:(long long)ping,(long long)sincePong,gaps,lost,stalled,w.frames,w.unfocused,w.maxFrameMs,
                w.ticks,w.maxTicks,w.batches,w.lastServerFrame,w.maxQueueMs,w.maxGhostGapMs,w.maxServerStep,w.corrections,w.markers,(long long)w.markerAt);
            if(w.corrections){writeCorrection(file,"position_peak",w.position,w.positionAt,true);writeCorrection(file,"aim_peak",w.aim,w.aimAt,false);}
            if(w.peer.metres>0)std::fprintf(file,",\"peer_step\":{\"at_ms\":%lld,\"id\":%u,\"kind\":\"%s\","
                "\"object\":\"%s\",\"step_m\":%.5f,\"sample_age_ms\":%.2f,\"interp_ms\":%u,\"extrap_ms\":%u}",(long long)w.peerAt,w.peer.id,w.peer.soldier?"soldier":"vehicle",label(w.peer.object).c_str(),w.peer.metres,w.peer.sampleAgeMs,w.peer.interpolationMs,w.peer.extrapolationMs);
            std::fputs("}\n",file);
            if(finish)std::fputs("{\"type\":\"end\"}\n",file);
            if(std::fflush(file)!=0||std::ferror(file)){healthy=false;break;}
            if(finish)break;
            begin=end;lock.lock();
        }
    }
    ~Impl(){
        if(writer.joinable()){
            {std::lock_guard lock(mutex);stopping=true;}
            wake.notify_one();writer.join();
        }
        if(file)std::fclose(file);
    }
};
OnlineMovementLog::OnlineMovementLog(std::unique_ptr<Impl> p):impl_(std::move(p)){}
OnlineMovementLog::~OnlineMovementLog()=default;
std::shared_ptr<OnlineMovementLog> OnlineMovementLog::open(const std::filesystem::path& dir,uint32_t build,
        const std::string& mod,const std::string& map) noexcept{
    try{
        if(dir.empty())return {};
        std::filesystem::create_directories(dir);
        const auto wall=std::time(nullptr);std::tm utc{};gmtime_r(&wall,&utc);
        char date[32]{};std::strftime(date,sizeof date,"%Y%m%dT%H%M%SZ",&utc);
        auto name=(dir/(std::string("movement-")+date+"-XXXXXX.jsonl")).string();
        auto p=std::make_unique<Impl>();
        const int fd=mkstemps(name.data(),6);if(fd<0)return {};
        p->file=fdopen(fd,"w");if(!p->file){close(fd);return {};}
        std::fprintf(p->file,"{\"type\":\"session\",\"schema\":1,\"utc\":\"%s\",\"build\":%u,\"mod\":\"%s\",\"map\":\"%s\"}\n",
            date,build,label(mod).c_str(),label(map).c_str());
        if(std::fflush(p->file)!=0)return {};
        p->writer=std::thread([raw=p.get()]{raw->run();});
        return std::shared_ptr<OnlineMovementLog>(new OnlineMovementLog(std::move(p)));
    }catch(...){return {};}
}
void OnlineMovementLog::finish(){
    auto& s=*impl_;
    {std::lock_guard lock(s.mutex);s.stopping=true;s.healthy=false;}
    s.wake.notify_one();
}
bool OnlineMovementLog::recording()const noexcept{return impl_->healthy;}
void OnlineMovementLog::datagram(int64_t now){
    auto& s=*impl_;std::lock_guard lock(s.mutex);
    if(s.lastPacket)s.window.maxPacketMs=std::max(s.window.maxPacketMs,(now-s.lastPacket)/1000.);
    s.lastPacket=now;++s.window.packets;
}
void OnlineMovementLog::transport(uint32_t gaps,uint32_t lost,uint32_t stalls){
    auto& s=*impl_;const auto now=nowUs();std::lock_guard lock(s.mutex);
    if(s.lastPoll)s.window.maxPollMs=std::max(s.window.maxPollMs,(now-s.lastPoll)/1000.);
    s.lastPoll=now;++s.window.polls;s.rxGaps=gaps;s.txLost=lost;s.stalls=stalls;
}
void OnlineMovementLog::pong(uint32_t ms){
    auto& s=*impl_;std::lock_guard lock(s.mutex);s.rtt=ms;s.lastPong=nowUs();
}
void OnlineMovementLog::batch(uint32_t frame,int64_t received){
    auto& s=*impl_;std::lock_guard lock(s.mutex);++s.window.batches;s.window.lastServerFrame=frame;
    if(received){
        s.window.maxQueueMs=std::max(s.window.maxQueueMs,(nowUs()-received)/1000.);
        if(s.lastGhost)s.window.maxGhostGapMs=std::max(s.window.maxGhostGapMs,(received-s.lastGhost)/1000.);
        s.lastGhost=received;
    }
    if(s.previousFrameKnown&&int32_t(frame-s.previousServerFrame)>0)
        s.window.maxServerStep=std::max(s.window.maxServerStep,frame-s.previousServerFrame);
    s.previousFrameKnown=true;s.previousServerFrame=frame;
}
void OnlineMovementLog::correction(const MovementCorrection& c){
    auto& s=*impl_;std::lock_guard lock(s.mutex);auto& w=s.window;
    if(!w.corrections||c.displacement>w.position.displacement){w.position=c;w.positionAt=s.elapsed();}
    if(!w.corrections||c.aimDegrees>w.aim.aimDegrees){w.aim=c;w.aimAt=s.elapsed();}
    ++w.corrections;
}
void OnlineMovementLog::peerStep(const PeerMovementStep& step){
    auto& s=*impl_;std::lock_guard lock(s.mutex);
    if(step.metres>s.window.peer.metres){s.window.peer=step;s.window.peerAt=s.elapsed();}
}
void OnlineMovementLog::draw(double seconds,int ticks,bool focused){
    auto& s=*impl_;std::lock_guard lock(s.mutex);auto& w=s.window;
    ++w.frames;w.unfocused+=!focused;w.ticks+=ticks;w.maxTicks=std::max(w.maxTicks,ticks);
    if(std::isfinite(seconds))w.maxFrameMs=std::max(w.maxFrameMs,1000.*seconds);
}
void OnlineMovementLog::mark(){
    auto& s=*impl_;std::lock_guard lock(s.mutex);++s.window.markers;s.window.markerAt=s.elapsed();
}
}

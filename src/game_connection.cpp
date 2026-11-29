// SPDX-License-Identifier: GPL-3.0-or-later
#include "game_connection.hpp"
#include "game_datagram.hpp"
#include "network_delivery.hpp"
#include <algorithm>
#include <stdexcept>

namespace bf::net {
namespace {
void put32(uint8_t* p, uint32_t n) {
    for (unsigned i=0;i<4;++i) p[i]=uint8_t(n>>(i*8));
}
uint32_t get32(const uint8_t* p) {
    return uint32_t(p[0]) | uint32_t(p[1])<<8 | uint32_t(p[2])<<16 | uint32_t(p[3])<<24;
}
void header(uint8_t* p,uint8_t id,uint8_t type) { p[0]=id; p[2]=uint8_t(type<<4); }
void checkText(std::string_view text,const char* name) {
    if(text.find('\0')!=std::string_view::npos) throw std::invalid_argument(std::string(name)+" contains a NUL byte");
}
}

void waitForRestartedGameServer(const Endpoint& endpoint,const std::atomic_bool* cancelled){
    using namespace std::chrono;
    DiscoveryOptions limits;limits.cancelled=cancelled;detail::Deadline resolution(limits);
    resolution.check();
    GameSocketDiagnostics diagnostics;detail::GameDatagram socket(diagnostics);
    socket.setPeer(detail::resolve(endpoint,resolution));
    const auto begin=detail::Clock::now();
    const auto timeout=begin+seconds(180);
    auto nextQuery=begin+seconds(16);
    std::array<uint8_t,0x5c0> input{};
    std::array<uint8_t,8> request{};request[2]=0x90;
    for(;;){
        if(cancelled&&cancelled->load(std::memory_order_relaxed))detail::fail("cancelled");
        const auto received=socket.receive(input.data(),input.size());
        if(received>=7&&(input[2]>>4)==10)return;
        const auto now=detail::Clock::now();
        if(now>=timeout)throw std::runtime_error("Timed out waiting for the server to restart its map");
        if(now>=nextQuery){socket.send(request.data(),request.size());nextQuery=now+seconds(3);}
        const auto left=duration_cast<milliseconds>(std::min(timeout,nextQuery)-now);
        pollfd descriptor{socket.fd(),POLLIN,0};
        if(::poll(&descriptor,1,int(std::clamp<int64_t>(left.count(),1,50)))<0&&errno!=EINTR)
            throw std::system_error(errno,std::generic_category(),"Server restart readiness wait failed");
    }
}

std::array<uint8_t,84> encodeConnectRequest(uint32_t version,std::string_view password,std::string_view reconnect) {
    // NetClient::_connect0x2764b4 rejects passwords longer than31 bytes;
    // sendConnectRequest0x277b08 writes protocol0x1002 and sends exactly84.
    checkText(password,"Server password");checkText(reconnect,"Reconnect token");
    if(password.size()>31)throw std::invalid_argument("Server password exceeds the original 31-byte limit");
    std::array<uint8_t,84> out{};header(out.data(),1,1);
    put32(out.data()+8,0x1002);put32(out.data()+12,version);
    std::copy(password.begin(),password.end(),out.begin()+16);
    std::copy_n(reconnect.begin(),std::min<size_t>(reconnect.size(),4),out.begin()+80);
    return out;
}
std::array<uint8_t,8> encodeConnectAcceptAck(uint8_t id) {
    std::array<uint8_t,8> out{};header(out.data(),id,4);return out;
}
std::array<uint8_t,524> encodeDisconnect(uint8_t id,uint32_t reason) {
    std::array<uint8_t,524> out{};header(out.data(),id,5);put32(out.data()+8,reason);return out;
}
ConnectionReply decodeConnectionReply(const uint8_t* p,size_t size) {
    // The original reads several fields before checking sizes. Native bounds
    // checks preserve the wire contract without reproducing out-of-bounds reads.
    if(!p||size<7||size>1472)throw std::runtime_error("Invalid Battlefield connection packet size");
    ConnectionReply reply;
    // NetClient::update routes PunkBuster before interpreting the game header.
    // Do not mistake its ff byte for a received gameplay packet (type15).
    const uint8_t punkBuster[]{255,255,255,255,'P','B','_'};
    if(std::equal(std::begin(punkBuster),std::end(punkBuster),p))return reply;
    switch(p[2]>>4) {
    case 2:
        if(size!=13)throw std::runtime_error("Invalid Battlefield connection acceptance length");
        reply.kind=ConnectionReply::Kind::Accept;reply.connectionId=p[8];reply.serverTime=get32(p+9);break;
    case 3:
        if(size!=16)throw std::runtime_error("Invalid Battlefield connection rejection length");
        reply.kind=ConnectionReply::Kind::Reject;reply.reason=get32(p+8);break;
    case 5:
        if(size<12||size>524)throw std::runtime_error("Invalid Battlefield disconnect length");
        reply.kind=ConnectionReply::Kind::Disconnect;reply.reason=get32(p+8);
        // Both original clients force receive byte523 to NUL before copying
        // the server text (Mac0x277344; Windows0x610727). Preserve that final
        // terminator without reading stale storage from a shorter datagram.
        for(size_t i=12;i<std::min(size,size_t(523))&&p[i];++i) {
            if(p[i]>=32 && p[i]!=127)reply.text.push_back(char(p[i]));
        }
        break;
    case 7:
        if(size!=13)throw std::runtime_error("Invalid Battlefield ping request length");
        break;
    case 8:
        if(size!=17)throw std::runtime_error("Invalid Battlefield ping response length");
        break;
    case 15:reply.kind=ConnectionReply::Kind::Gameplay;break;
    default:break;
    }
    return reply;
}
std::string connectionRejectionText(uint32_t reason) {
    switch(reason) {
    case 2:return "The server is full";
    case 0x11:return "The server password was rejected";
    case 0x13:return "The server could not validate the CD key";
    case 0x14:return "The server rejected the CD key as invalid";
    case 0x16:return "The server rejected this address";
    case 0x17:return "The server requires a newer protocol or game version";
    case 0x18:return "The server requires an older protocol or game version";
    case 0x1b:return "The server rejected the original game executable checksum";
    case 0x1e:return "The server requires a reserved-slot password";
    default:return "The server rejected the connection (code "+std::to_string(reason)+")";
    }
}

std::string serverDisconnectText(const ConnectionReply& reply){
    std::string message;
    switch(reply.reason){
    case 0x19:
        // GameServer::gameStatusEndGame closes clients after announcing the next round.
        message="The server ended the round to change maps (code 25)";
        break;
    case 0x13:case 0x14:case 0x1b:
        message=connectionRejectionText(reply.reason);
        break;
    default:
        message="Server disconnected (code "+std::to_string(reply.reason)+")";
    }
    if(!reply.text.empty())message+=": "+reply.text;
    return message;
}

namespace {
void sendDatagram(detail::GameDatagram& socket,const uint8_t* bytes,size_t size,const detail::Deadline& deadline) {
    deadline.check();socket.send(bytes,size);
}
struct DisconnectOnExit {
    detail::GameDatagram& socket; bool accepted{}; uint8_t id{};
    ~DisconnectOnExit() {
        if(!accepted)return;
        const auto bytes=encodeDisconnect(id);
        // GameClient::disconnect passes PRDisconnect13; closeConnection sends
        // three times. Cleanup must also run after cancellation or parse failure.
        for(unsigned i=0;i<3;++i)socket.sendCleanup(bytes.data(),bytes.size());
    }
};
}

GameConnectionResult probeGameConnection(const Endpoint& endpoint,const GameConnectionOptions& options) {
    if(options.observationTime.count()<0||options.observationTime.count()>1000)
        throw std::invalid_argument("Connection probe observation must be between 0 and 1000 milliseconds");
    const auto request=encodeConnectRequest(options.gameVersion,options.password,options.reconnectToken);
    DiscoveryOptions limits;limits.timeout=options.timeout;limits.cancelled=options.cancelled;
    detail::Deadline deadline(limits);
    const auto address=detail::resolve(endpoint,deadline);
    GameConnectionResult result;detail::GameDatagram socket(result.socketDiagnostics);
    deadline.check();socket.setPeer(address);
    DisconnectOnExit cleanup{socket};
    const auto began=detail::Clock::now();
    const auto interval=std::max(std::chrono::milliseconds(1),options.timeout/3);
    auto nextRequest=began;
    unsigned requests=0;
    std::array<uint8_t,1473> bytes{}; // One extra byte detects oversized datagrams.
    while(!result.accepted) {
        deadline.check();
        const auto now=detail::Clock::now();
        if(requests<3&&now>=nextRequest) {
            sendDatagram(socket,request.data(),request.size(),deadline);
            ++requests;nextRequest=now+interval;
        }
        pollfd poll{socket.fd(),POLLIN,0};
        const int ready=::poll(&poll,1,deadline.pollMilliseconds());
        if(ready<0) {const int error=errno;if(error==EINTR)continue;throw std::system_error(error,std::generic_category(),"Connection receive wait failed");}
        if(!ready)continue;
        const ssize_t size=socket.receive(bytes.data(),bytes.size(),true);
        if(!size)continue;
        const auto reply=decodeConnectionReply(bytes.data(),size_t(size));
        if(reply.kind==ConnectionReply::Kind::Reject) {
            result.rejectionCode=reply.reason;result.message=connectionRejectionText(reply.reason);return result;
        }
        if(reply.kind!=ConnectionReply::Kind::Accept)continue;
        socket.acceptReceivedPeer();
        cleanup.accepted=true;cleanup.id=reply.connectionId;
        const auto ack=encodeConnectAcceptAck(reply.connectionId);
        sendDatagram(socket,ack.data(),ack.size(),deadline);
        result.accepted=true;result.connectionId=reply.connectionId;result.serverTime=reply.serverTime;
    }
    // A bounded diagnostic boundary: no player identity or remote world yet.
    // Startup inspection retains and decodes server events before acknowledging
    // them. Legacy transport-only callers leave their ACK mask empty.
    NetworkDelivery delivery(result.connectionId);
    NetworkStartupReceiver startupReceiver;
    const auto acceptedAt=detail::Clock::now();
    deadline.end=acceptedAt+options.observationTime;
    auto nextPing=acceptedAt+std::chrono::milliseconds(200);
    while(detail::Clock::now()<deadline.end) {
        deadline.check();
        const auto now=detail::Clock::now();
        const uint32_t localTime=uint32_t(std::chrono::duration_cast<std::chrono::milliseconds>(now-began).count());
        const uint32_t correctedTime=result.serverTime+uint32_t(std::chrono::duration_cast<std::chrono::milliseconds>(now-acceptedAt).count());
        if(now>=nextPing) {
            // Original initial ping interval200ms. Inspection acknowledges only
            // messages retained by the delivery queue; transport-only stays0.
            const auto ping=delivery.pingRequest(localTime);
            sendDatagram(socket,ping.data(),ping.size(),deadline);
            nextPing=now+std::chrono::milliseconds(200);
            if(options.inspectStartup&&result.startup.challenge)break;
        }
        pollfd poll{socket.fd(),POLLIN,0};
        const auto left=std::chrono::duration_cast<std::chrono::milliseconds>(deadline.end-detail::Clock::now()).count();
        if(left<=0)break;
        const int ready=::poll(&poll,1,int(std::min<int64_t>(50,left)));
        if(ready<0) {const int error=errno;if(error==EINTR)continue;throw std::system_error(error,std::generic_category(),"Accepted connection receive wait failed");}
        if(!ready)continue;
        const ssize_t size=socket.receive(bytes.data(),bytes.size());
        if(!size)continue;
        const auto reply=decodeConnectionReply(bytes.data(),size_t(size));
        if(reply.kind==ConnectionReply::Kind::Accept) {
            if(reply.connectionId!=result.connectionId)throw std::runtime_error("Server changed the accepted connection identifier");
            const auto ack=encodeConnectAcceptAck(result.connectionId);sendDatagram(socket,ack.data(),ack.size(),deadline);
        }else if(reply.kind==ConnectionReply::Kind::Disconnect) {
            cleanup.accepted=false;result.rejectionCode=reply.reason;
            result.message=serverDisconnectText(reply);
            return result;
        }else if(reply.kind==ConnectionReply::Kind::Gameplay) {
            ++result.receivedGameplayPackets;
            if(result.firstGameplayPacket.empty())result.firstGameplayPacket.assign(bytes.begin(),bytes.begin()+size);
            if(!options.inspectStartup)break;
            const auto received=delivery.receiveData(bytes.data(),size_t(size));
            if(!received.acknowledgementsValid)throw std::runtime_error("Server acknowledged unsent multiplayer data");
            while(auto packet=delivery.popReceived()) {
                if(packet->resultCode)throw std::runtime_error("Multiplayer receive queue error "+std::to_string(packet->resultCode));
                result.startup.apply(startupReceiver.receiveMessage(packet->payload.data(),packet->payload.size()));
            }
        }else if((bytes[2]>>4)==7||(bytes[2]>>4)==8) {
            if(options.inspectStartup&&!delivery.receivePing(bytes.data(),size_t(size)))
                throw std::runtime_error("Server acknowledged unsent multiplayer data");
            if((bytes[2]>>4)==7) {
                const auto pong=delivery.pingResponse(get32(bytes.data()+8),correctedTime);
                sendDatagram(socket,pong.data(),pong.size(),deadline);
                if(options.inspectStartup&&result.startup.challenge)break;
            }
        }
    }
    if(options.inspectStartup&&result.startup.challenge) {
        auto display=[](std::string value){for(auto& c:value)if(uint8_t(c)<32||uint8_t(c)==127)c=' ';return value;};
        result.message="Connected";
        if(result.startup.server)result.message+=" to "+display(result.startup.server->name);
        if(result.startup.content)result.message+=" (mod: "+display(result.startup.content->modId)+")";
        result.message+=". Authentication is not implemented yet. Disconnected.";
    } else result.message="Server accepted the transport connection; multiplayer world loading is not implemented yet. Disconnected.";
    return result;
}

} // namespace bf::net

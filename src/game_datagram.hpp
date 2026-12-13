// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game_connection.hpp"
#include "network_transport.hpp"
#include <system_error>

namespace bf::net::detail {
// Retail UDPSocket::connect creates/binds and stores an address; it never
// calls the kernel connect(). Sends use sendto, and receive errors end the
// current drain without manufacturing a Battlefield disconnect event.
class GameDatagram {
    Socket socket_{SOCK_DGRAM};
    sockaddr_in peer_{};
    sockaddr_in receivedPeer_{};
    bool receivedPeerValid_=false;
    bool configured_=false;
    GameSocketDiagnostics& diagnostics_;
    static bool localFailure(int error){
        return error==EBADF||error==ENOTSOCK||error==EFAULT||error==EINVAL||
            error==EDESTADDRREQ||error==EAFNOSUPPORT||error==EMSGSIZE||error==EACCES||error==EPERM;
    }
    static bool normalRetry(int error){return error==EINTR||error==EAGAIN||error==EWOULDBLOCK;}
public:
    explicit GameDatagram(GameSocketDiagnostics& diagnostics):diagnostics_(diagnostics){}
    int fd()const{return socket_.fd;}
    void setPeer(const sockaddr_in& address){
        if(configured_)throw std::logic_error("Gameplay datagram peer is already configured");
        sockaddr_in local{};local.sin_family=AF_INET;
        if(::bind(fd(),reinterpret_cast<const sockaddr*>(&local),sizeof(local))<0)
            throw std::system_error(errno,std::generic_category(),"Cannot bind gameplay datagram socket");
        peer_=address;configured_=true;
    }
    // Positive lengths are selected-peer datagrams. Zero ends this update's
    // drain, including empty datagrams and original nonblocking/error results.
    ssize_t receive(uint8_t* bytes,size_t capacity,bool handshake=false){
        if(!configured_)throw std::logic_error("Gameplay datagram has no selected peer");
        receivedPeerValid_=false;
        sockaddr_in source{};socklen_t length=sizeof(source);
        const auto count=::recvfrom(fd(),bytes,capacity,0,reinterpret_cast<sockaddr*>(&source),&length);
        if(count<0){
            const int error=errno;
            if(!normalRetry(error)){++diagnostics_.receiveErrorCount;diagnostics_.lastReceiveError=error;}
            if(localFailure(error))throw std::system_error(error,std::generic_category(),"Gameplay datagram receive failed");
            return 0;
        }
        // Native selected-peer validation replaces the previous kernel filter.
        // Unrelated datagrams must not refresh the original receive timeout.
        if(length<sizeof(sockaddr_in)||source.sin_family!=AF_INET||(!handshake&&source.sin_port!=peer_.sin_port)||source.sin_addr.s_addr!=peer_.sin_addr.s_addr){
            ++diagnostics_.ignoredPeerDatagrams;return 0;
        }
        receivedPeer_=source;receivedPeerValid_=true;
        return count;
    }
    // NetClient::_connect uses receiveFrom and copies the acceptance source
    // before sending its ACK. Admit the selected host's alternate port, but
    // do not let an ignored/malformed handshake packet redirect future sends.
    void acceptReceivedPeer(){
        if(!receivedPeerValid_)throw std::logic_error("No received gameplay peer to accept");
        peer_=receivedPeer_;diagnostics_.acceptedPeerPort=ntohs(peer_.sin_port);
    }
    void send(const uint8_t* bytes,size_t size){
        if(!configured_)throw std::logic_error("Gameplay datagram has no selected peer");
        const auto count=::sendto(fd(),bytes,size,0,reinterpret_cast<const sockaddr*>(&peer_),sizeof(peer_));
        if(count==ssize_t(size))return;
        if(count<0){
            const int error=errno;
            if(!normalRetry(error)){++diagnostics_.sendErrorCount;diagnostics_.lastSendError=error;}
            if(localFailure(error))throw std::system_error(error,std::generic_category(),"Gameplay datagram send failed");
            // Original send returns success even after an OS network error.
            // Reliable event delivery/keepalive handles that lost datagram.
            return;
        }
        throw std::system_error(EIO,std::generic_category(),"Incomplete gameplay datagram send");
    }
    void sendCleanup(const uint8_t* bytes,size_t size)noexcept{
        if(configured_)::sendto(fd(),bytes,size,0,reinterpret_cast<const sockaddr*>(&peer_),sizeof(peer_));
    }
};
}

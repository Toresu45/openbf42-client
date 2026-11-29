// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "server_discovery.hpp"
#include "network_startup.hpp"
#include <array>

namespace bf::net {

// This is the recovered NetClient transport handshake, not a joined player or
// a replacement for GameClient's subsequent event/ghost/loading phases.
struct GameConnectionOptions {
    std::chrono::milliseconds timeout{6000};
    std::chrono::milliseconds observationTime{1000};
    const std::atomic_bool* cancelled{};
    std::string password;
    std::string reconnectToken;
    uint32_t gameVersion{1600}; // BFGameVersionNumber in the retained Mac binary.
    bool inspectStartup{}; // Decode/retain initial events, stopping at authentication.
};
// GameStatus 5 followed by loss of the old connection. WaitServer uses its
// own socket, the selected endpoint, and the original type-9/type-10 exchange.
void waitForRestartedGameServer(const Endpoint&,const std::atomic_bool* cancelled);
struct GameSocketDiagnostics {
    uint64_t receiveErrorCount{},sendErrorCount{},ignoredPeerDatagrams{};
    int lastReceiveError{},lastSendError{};
    uint16_t acceptedPeerPort{};
};
struct GameDeliveryDiagnostics {
    enum class LevelReceipt {None,Queued,Sent,Delivered};
    LevelReceipt levelReceipt=LevelReceipt::None;
    uint32_t packetsSent{},packetReports{},packetsLost{},sendWindowStalls{};
    uint64_t pingsSent{},pingsReceived{};
    uint32_t authenticationEventsQueued{},authenticationEventsSent{},authenticationEventsAcknowledged{};
    uint32_t firstAuthenticationSendMilliseconds{},lastReceiveMilliseconds{};
    size_t pendingEvents{},pendingPackets{};
    // Header categories only, after acceptance and excluding PunkBuster.
    // Count ignored original control types too; never retain their payloads.
    std::array<uint64_t,16> receivedPacketTypes{};
};
struct GameConnectionResult {
    bool accepted{};
    uint32_t rejectionCode{};
    uint8_t connectionId{};
    uint32_t serverTime{};
    size_t receivedGameplayPackets{};
    // Bounded diagnostic capture. Startup inspection may ACK retained content;
    // transport-only callers never ACK the payload. No world data is applied.
    std::vector<uint8_t> firstGameplayPacket;
    ServerStartupState startup;
    std::string message;
    GameSocketDiagnostics socketDiagnostics;
    GameDeliveryDiagnostics deliveryDiagnostics;
};

// Worker-thread operation. Completes the original request/accept/ack exchange,
// By default observes the first gameplay datagram without ACKing it. With
// inspectStartup, retains original delivery/event ordering and ACKs retained
// messages, stopping once the authentication challenge arrives. Never claims
// player authentication/world loading, and always disconnects on completion.
GameConnectionResult probeGameConnection(const Endpoint& endpoint,
                                         const GameConnectionOptions& options = {});

// Byte-level helpers: deliberately independent of host structure layout.
// Zero-fill only bytes that retail left unwritten; never transmit stack memory.
std::array<uint8_t,84> encodeConnectRequest(uint32_t gameVersion,
                                           std::string_view password = {},
                                           std::string_view reconnectToken = {});
std::array<uint8_t,8> encodeConnectAcceptAck(uint8_t connectionId);
std::array<uint8_t,524> encodeDisconnect(uint8_t connectionId, uint32_t reason = 13);
struct ConnectionReply {
    enum class Kind {Other, Accept, Reject, Disconnect, Gameplay};
    Kind kind{Kind::Other};
    uint8_t connectionId{};
    uint32_t serverTime{};
    uint32_t reason{};
    std::string text;
};
// Throws on a truncated/oversized known packet. Unknown packet types remain
// Other; they never become a successful handshake or a world update.
ConnectionReply decodeConnectionReply(const uint8_t* bytes, size_t size);
std::string connectionRejectionText(uint32_t reason);
std::string serverDisconnectText(const ConnectionReply&);

} // namespace bf::net

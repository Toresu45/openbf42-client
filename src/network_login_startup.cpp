// SPDX-License-Identifier: GPL-3.0-or-later
#include "network_login_startup.hpp"
#include "network_bitstream.hpp"
#include <algorithm>
#include <array>
#include <stdexcept>

namespace bf::net {
EncodedLoginStartupEvent serializeConnectionTypeEvent(uint8_t type) {
    if(type>6)throw std::invalid_argument("Connection type exceeds the original event range");
    NetworkBitWriter writer(2);
    // Mac4148a4/getType89412c, Linux811e5a0: type7 then ranged[0,6].
    writer.writeUnsigned(0x0f,7);writer.writeUnsigned(type,3);
    return {writer.bytes(),writer.bitSize()};
}
EncodedLoginStartupEvent serializeCreatePlayerRequest(std::string_view name,uint8_t team) {
    if(team>7)throw std::invalid_argument("Player request team exceeds its original three-bit field");
    if(name.find('\0')!=std::string_view::npos)
        throw std::invalid_argument("Player request name contains an embedded terminator");
    std::array<uint8_t,32> encodedName{};
    std::copy_n(name.begin(),std::min<size_t>(31,name.size()),encodedName.begin());
    NetworkBitWriter writer(43);
    // GameEventManager::createPlayerRequest3dd720 initializes these request
    // fields; CreatePlayerEvent::serialize4122a8 provides their wire order.
    writer.writeUnsigned(0x08,7);
    writer.writeUnsigned(team,3);
    writer.writeUnsigned(0,4); // Original request leaves spawn nibble unwritten.
    writer.writeBool(false); // remote
    writer.writeUnsigned(0,8); // player ID is assigned by the server later
    for(unsigned i=0;i<4;++i)writer.writeUnsigned(0,16); // four object IDs
    writer.writeBool(false); // Original request leaves AI byte+0x38 unwritten.
    writer.writeBits(encodedName.data(),encodedName.size()*8);
    return {writer.bytes(),writer.bitSize()};
}
} // namespace bf::net

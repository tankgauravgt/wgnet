#include "wgnet/agent/OutboundHandlers.hpp"

#include <string>

#include "wgnet/agent/DataPlane.hpp"
#include "wgnet/core/Logger.hpp"

namespace wgnet::agent
{

namespace asio = boost::asio;

asio::awaitable<void> DirectShimLink::forward (DataPlane& plane,
                                               const PeerEntry& peer,
                                               std::span<const std::uint8_t> packet)
{
    if (peer.isDirectFresh())
    {
        if (const auto destination = peer.directDestination(); destination.has_value() && plane.sendPublicPacket (packet, *destination))
            co_return;
    }

    co_await forwardNext (plane, peer, packet);
}

asio::awaitable<void> RelayUdpLink::forward (DataPlane& plane,
                                             const PeerEntry& peer,
                                             std::span<const std::uint8_t> packet)
{
    const auto relay = plane.relayForPeer (peer);

    if (relay != nullptr && plane.relayMode() != "tcp" && relay->isUdpAvailable())
    {
        if (const auto address = relay->udpAddress())
        {
            co_await plane.sendRelayPacket (plane.encodeDataFrame (peer.id(), packet), *address);
            co_return;
        }
    }

    co_await forwardNext (plane, peer, packet);
}

asio::awaitable<void> RelayWebSocketLink::forward (DataPlane& plane,
                                                   const PeerEntry& peer,
                                                   std::span<const std::uint8_t> packet)
{
    const auto relay = plane.relayForPeer (peer);

    if (relay == nullptr)
        co_return;

    const auto stream = relay->webSocket();

    if (stream == nullptr || ! stream->isOpen())
        co_return;

    try
    {
        co_await stream->writeBinary (plane.encodeDataFrame (peer.id(), packet));
    }
    catch (const boost::system::system_error& error)
    {
        Logger::debug ("wgnet::agent::outbound", std::string ("relay websocket send failed: ") + error.what());
    }
}

} // namespace wgnet::agent

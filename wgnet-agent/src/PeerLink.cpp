#include "wgnet/agent/PeerLink.hpp"

#include <utility>

#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/ip/address_v4.hpp>
#include <boost/asio/redirect_error.hpp>
#include <boost/asio/use_awaitable.hpp>

#include "wgnet/agent/DataPlane.hpp"

namespace wgnet::agent
{

namespace asio = boost::asio;

PeerLink::PeerLink (PeerConfig config, asio::any_io_executor executor, std::uint16_t wgPort)
    : peerEntry (std::move (config)),
      socket (std::move (executor)),
      wireGuardEndpoint (asio::ip::address_v4::loopback(), wgPort)
{
    const asio::ip::udp::endpoint loopback (asio::ip::address_v4::loopback(), 0);
    socket.open (asio::ip::udp::v4());
    socket.bind (loopback);
    localPort = socket.local_endpoint().port();
}

void PeerLink::start (DataPlane& plane)
{
    if (started)
        return;

    started = true;
    auto self = shared_from_this();
    asio::co_spawn (socket.get_executor(),
                    [self, &plane]() -> asio::awaitable<void> { co_await self->runReceiveLoop (plane); },
                    asio::detached);
}

PeerEntry& PeerLink::entry() noexcept
{
    return peerEntry;
}

const PeerEntry& PeerLink::entry() const noexcept
{
    return peerEntry;
}

std::uint16_t PeerLink::loopbackPort() const noexcept
{
    return localPort;
}

void PeerLink::sendToWireGuard (std::span<const std::uint8_t> payload)
{
    boost::system::error_code ignored;
    (void) socket.send_to (asio::buffer (payload.data(), payload.size()), wireGuardEndpoint, 0, ignored);
}

asio::awaitable<void> PeerLink::runReceiveLoop (DataPlane& plane)
{
    for (;;)
    {
        asio::ip::udp::endpoint sender;
        boost::system::error_code error;
        const auto received = co_await socket.async_receive_from (asio::buffer (receiveBuffer), sender,
                                                                  asio::redirect_error (asio::use_awaitable, error));

        if (error)
            break;

        if (received > 0)
            co_await plane.forwardFromPeer (shared_from_this(), std::span<const std::uint8_t> (receiveBuffer.data(), received));
    }
}

} // namespace wgnet::agent

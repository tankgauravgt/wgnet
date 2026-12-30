#include "wgnet/agent/OutboundLink.hpp"

#include <utility>

namespace wgnet::agent
{

void OutboundLink::setNext (std::shared_ptr<OutboundLink> nextHandler)
{
    next = std::move (nextHandler);
}

boost::asio::awaitable<void> OutboundLink::forwardNext (DataPlane& plane,
                                                        const PeerEntry& peer,
                                                        std::span<const std::uint8_t> packet)
{
    if (next != nullptr)
        co_await next->forward (plane, peer, packet);
}

} // namespace wgnet::agent

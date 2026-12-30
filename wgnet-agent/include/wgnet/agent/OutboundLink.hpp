#pragma once

#include <cstdint>
#include <memory>
#include <span>

#include <boost/asio/awaitable.hpp>

namespace wgnet::agent
{

class DataPlane;
class PeerEntry;

/**
 * @brief Handler of the outbound forwarding Chain of Responsibility.
 *
 * Encrypted WireGuard packets from the kernel loopback socket traverse the chain
 * Direct shim path -> relay UDP path -> relay WebSocket path; the first handler that
 * can deliver the packet consumes it, otherwise the request passes to the next link.
 */
class OutboundLink
{
public:
    virtual ~OutboundLink() = default;

    /// @brief Appends the next handler to the chain.
    /// @param nextHandler Handler called when this link cannot deliver the packet.
    void setNext (std::shared_ptr<OutboundLink> nextHandler);

    /// @brief Attempts to forward one packet towards a peer.
    /// @param plane Data plane providing transport operations.
    /// @param peer Target peer.
    /// @param packet Encrypted WireGuard packet.
    /// @return Coroutine completing when the packet was sent, dropped or passed on.
    virtual boost::asio::awaitable<void> forward (DataPlane& plane,
                                                  const PeerEntry& peer,
                                                  std::span<const std::uint8_t> packet) = 0;

protected:
    /// @brief Passes the packet to the next handler when present.
    /// @param plane Data plane providing transport operations.
    /// @param peer Target peer.
    /// @param packet Encrypted WireGuard packet.
    /// @return Coroutine completing after the successor handled the packet.
    boost::asio::awaitable<void> forwardNext (DataPlane& plane,
                                              const PeerEntry& peer,
                                              std::span<const std::uint8_t> packet);

private:
    std::shared_ptr<OutboundLink> next; ///< Successor in the chain.
};

} // namespace wgnet::agent

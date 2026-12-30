#pragma once

#include "wgnet/agent/OutboundLink.hpp"

namespace wgnet::agent
{

/**
 * @brief Direct-handler of the outbound chain: sends through the shim's public UDP socket
 *        when a fresh direct PONG path exists.
 */
class DirectShimLink final : public OutboundLink
{
public:
    /// @brief Sends directly when the peer's shim path is fresh, otherwise passes on.
    /// @param plane Data plane providing the public UDP socket.
    /// @param peer Target peer.
    /// @param packet Encrypted WireGuard packet.
    /// @return Coroutine completing after the attempt.
    boost::asio::awaitable<void> forward (DataPlane& plane,
                                          const PeerEntry& peer,
                                          std::span<const std::uint8_t> packet) override;
};

/**
 * @brief Relay-UDP handler: wraps the packet in a WGNP data frame and sends it to the
 *        selected relay when its UDP registration is healthy.
 */
class RelayUdpLink final : public OutboundLink
{
public:
    /// @brief Sends through the relay UDP endpoint when available, otherwise passes on.
    /// @param plane Data plane providing relay state and the relay UDP socket.
    /// @param peer Target peer.
    /// @param packet Encrypted WireGuard packet.
    /// @return Coroutine completing after the send attempt.
    boost::asio::awaitable<void> forward (DataPlane& plane,
                                          const PeerEntry& peer,
                                          std::span<const std::uint8_t> packet) override;
};

/**
 * @brief Relay-WebSocket handler: last link of the chain; sends the WGNP data frame over
 *        an established TLS WebSocket fallback session and drops the packet when none exists.
 */
class RelayWebSocketLink final : public OutboundLink
{
public:
    /// @brief Sends through the relay WebSocket when connected, otherwise drops the packet.
    /// @param plane Data plane providing relay state.
    /// @param peer Target peer.
    /// @param packet Encrypted WireGuard packet.
    /// @return Coroutine completing after the send attempt.
    boost::asio::awaitable<void> forward (DataPlane& plane,
                                          const PeerEntry& peer,
                                          std::span<const std::uint8_t> packet) override;
};

} // namespace wgnet::agent

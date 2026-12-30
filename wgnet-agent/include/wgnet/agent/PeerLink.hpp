#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>

#include <boost/asio/any_io_executor.hpp>
#include <boost/asio/awaitable.hpp>
#include <boost/asio/ip/udp.hpp>

#include "wgnet/agent/PeerEntry.hpp"

namespace wgnet::agent
{

class DataPlane;

/**
 * @brief Owns one peer's loopback UDP socket and its kernel WireGuard traffic pump.
 *
 * Kernel WireGuard sends encrypted packets to the shim-owned loopback socket; the
 * receive coroutine hands every datagram to the outbound chain of the `DataPlane`.
 */
class PeerLink : public std::enable_shared_from_this<PeerLink>
{
public:
    /// @brief Binds the per-peer loopback socket.
    /// @param config Peer configuration.
    /// @param executor Executor for socket operations.
    /// @param wgPort Kernel WireGuard UDP port used as the loopback injection target.
    PeerLink (PeerConfig config, boost::asio::any_io_executor executor, std::uint16_t wgPort);

    /// @brief Launches the receive coroutine (idempotent).
    /// @param plane Data plane receiving the datagrams.
    void start (DataPlane& plane);

    /// @brief Accesses the peer runtime entry.
    /// @return Mutable reference to the entry.
    PeerEntry& entry() noexcept;

    /// @brief Accesses the peer runtime entry.
    /// @return Constant reference to the entry.
    const PeerEntry& entry() const noexcept;

    /// @brief Returns the loopback UDP port the kernel WireGuard endpoint must use.
    /// @return Bound loopback port.
    std::uint16_t loopbackPort() const noexcept;

    /// @brief Injects a decrypted-path packet towards the local WireGuard socket.
    /// @param payload Encrypted WireGuard packet.
    void sendToWireGuard (std::span<const std::uint8_t> payload);

    /// @brief Receives packets from the local WireGuard socket and forwards them.
    /// @param plane Data plane receiving the datagrams.
    /// @return Coroutine completing when the socket is closed.
    boost::asio::awaitable<void> runReceiveLoop (DataPlane& plane);

private:
    PeerEntry peerEntry;                                  ///< Peer runtime state.
    boost::asio::ip::udp::socket socket;                  ///< Loopback UDP socket.
    std::uint16_t localPort = 0;                          ///< Bound loopback port.
    boost::asio::ip::udp::endpoint wireGuardEndpoint;     ///< Loopback endpoint 127.0.0.1 with the WireGuard port.
    std::array<std::uint8_t, 4096> receiveBuffer { };     ///< Reused packet buffer.
    bool started = false;                                 ///< Whether the receive loop was launched.
};

} // namespace wgnet::agent

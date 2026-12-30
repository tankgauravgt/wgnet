#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include <boost/container/flat_map.hpp>

namespace wgnet::agent
{

/**
 * @brief One WireGuard peer entry programmed into the kernel interface.
 */
struct WgPeer
{
    std::string publicKey;  ///< Peer public key (base64).
    std::string endpoint;   ///< Peer endpoint (`ip:port` or shim loopback `127.0.0.1:port`).
    std::string allowedIp;  ///< AllowedIPs entry (`a.b.c.d/32`).
    std::uint16_t keepalive = 25; ///< PersistentKeepalive seconds.
};

/**
 * @brief Traffic and handshake counters of one WireGuard peer.
 */
struct WgStat
{
    std::uint64_t rx = 0;     ///< Received bytes.
    std::uint64_t tx = 0;     ///< Transmitted bytes.
    std::int64_t handshake = 0; ///< Latest handshake as Unix seconds (0 when never).
};

/**
 * @brief Abstract kernel WireGuard driver (Target of the agent's Adapter).
 */
class WireGuardDriver
{
public:
    virtual ~WireGuardDriver() = default;

    /// @brief Programs the interface address, MTU, route and peer list.
    /// @param overlayIp Local overlay IPv4 address.
    /// @param privateKey Local WireGuard private key (base64).
    /// @param peers Peer entries to install.
    /// @throws std::runtime_error When a command or configuration write fails.
    virtual void apply (std::string_view overlayIp, std::string_view privateKey, const std::vector<WgPeer>& peers) = 0;

    /// @brief Reads the current peer counters from the kernel.
    /// @return Statistics indexed by peer public key (empty when the interface is unavailable).
    virtual boost::container::flat_map<std::string, WgStat> stats() const = 0;
};

} // namespace wgnet::agent

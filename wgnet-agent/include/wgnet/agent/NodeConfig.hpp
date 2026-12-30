#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <boost/json/object.hpp>

#include "wgnet/core/Uuid.hpp"

namespace wgnet::agent
{

/**
 * @brief Relay entry as pushed by the control plane inside a node configuration.
 */
struct RelayConfig
{
    Uuid id;                    ///< Relay UUIDv7.
    std::string host;           ///< Relay host name or IPv4 address.
    std::uint16_t udpPort = 51821; ///< WGNP UDP port.
    std::uint16_t tlsPort = 443;   ///< TLS WebSocket port.
    std::uint16_t stunPort = 3478; ///< STUN port.

    /// @brief Parses a relay JSON object.
    /// @param document Relay object from the control plane.
    /// @return The parsed relay, or `std::nullopt` when `id` or `host` is missing/invalid.
    static std::optional<RelayConfig> fromJson (const boost::json::object& document);
};

/**
 * @brief Overlay peer description inside a `NodeConfig`.
 */
struct PeerConfig
{
    Uuid nodeId;                        ///< Peer node identifier.
    std::string name;                   ///< Human-readable peer name.
    std::string publicKey;              ///< WireGuard public key (base64).
    std::string overlayIp;              ///< Overlay IPv4 address (without prefix).
    std::vector<std::string> endpoints; ///< Candidate public socket endpoints.
    std::vector<std::string> allowedIps; ///< WireGuard AllowedIPs entries.
    std::string relayId;                ///< Assigned relay identifier as text.
    std::uint16_t persistentKeepalive = 25; ///< WireGuard keepalive seconds.
    std::vector<std::string> tags;      ///< Free-form node tags.

    /// @brief Returns the first endpoint that is an RFC 1918 private address.
    /// @return Private `ip:port` text, or `std::nullopt` when the peer has only public endpoints.
    std::optional<std::string> privateEndpoint() const;

    /// @brief Returns the AllowedIPs entry used for WireGuard, defaulting to `<overlay>/32`.
    /// @return The first configured AllowedIPs entry.
    std::string firstAllowedIp() const;

    /// @brief Parses a peer JSON object.
    /// @param document Peer object from the control plane.
    /// @return The parsed peer, or `std::nullopt` when `node_id` is missing/invalid.
    static std::optional<PeerConfig> fromJson (const boost::json::object& document);
};

/**
 * @brief Compiled ingress rule for the local nftables policy.
 */
struct IngressRule
{
    std::string description;           ///< Rule description.
    std::vector<std::string> sources;  ///< Allowed source overlay IPs.
    std::string protocol;              ///< `tcp`, `udp`, `icmp` or `any`.
    std::vector<std::uint16_t> ports;  ///< Allowed destination ports for tcp/udp.

    /// @brief Parses an ingress rule JSON object.
    /// @param document Rule object from the control plane.
    /// @return The parsed rule, or `std::nullopt` when the object is malformed.
    static std::optional<IngressRule> fromJson (const boost::json::object& document);
};

/**
 * @brief Complete configuration pushed by the control plane for the local node.
 */
struct NodeConfig
{
    std::string version;                     ///< Content hash of the configuration.
    Uuid nodeId;                             ///< Local node identifier.
    Uuid tenantId;                           ///< Tenant identifier.
    std::string overlayIp;                   ///< Local overlay IPv4 address.
    std::string publicKey;                   ///< Local WireGuard public key.
    std::vector<PeerConfig> peers;           ///< Configured mesh neighbours.
    std::optional<RelayConfig> primaryRelay; ///< Preferred relay for this node.
    std::vector<RelayConfig> relays;         ///< Relay directory.
    std::vector<IngressRule> ingress;        ///< Compiled ingress rules.
    std::string defaultAction = "deny";      ///< Default ingress action (`deny` or `allow`).
    std::uint32_t mtu = 1390;                ///< WireGuard MTU.

    /// @brief Returns the primary relay or the first relay in the directory.
    /// @return Pointer to the relay configuration, or `nullptr` when no relay is known.
    const RelayConfig* primaryOrFirstRelay() const noexcept;

    /// @brief Parses a complete node configuration JSON object.
    /// @param document Configuration object pushed by the control plane.
    /// @return The parsed configuration, or `std::nullopt` when identifiers are missing.
    static std::optional<NodeConfig> fromJson (const boost::json::object& document);
};

} // namespace wgnet::agent

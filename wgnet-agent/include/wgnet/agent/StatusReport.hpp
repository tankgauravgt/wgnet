#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <boost/container/flat_map.hpp>
#include <boost/json/object.hpp>

#include "wgnet/core/Uuid.hpp"

namespace wgnet::agent
{

/**
 * @brief Snapshot of one peer used for status reporting and the local API.
 */
struct PeerSnapshot
{
    Uuid nodeId;                         ///< Peer identifier.
    bool direct = false;                 ///< Whether the shim reports a fresh direct path.
    std::optional<std::string> endpoint; ///< Direct peer endpoint text when direct.
    std::uint32_t rttMs = 0;             ///< Last probe RTT in milliseconds.
};

/**
 * @brief Status report published to observers (control stream and local cache) every 5 seconds.
 */
struct StatusReport
{
    std::string version;                                        ///< Applied configuration version.
    std::vector<std::string> endpoints;                         ///< Advertised shim endpoints.
    std::vector<Uuid> directPeers;                              ///< Peers with a direct shim path.
    std::vector<Uuid> relayPeers;                               ///< Peers using the relay path.
    boost::container::flat_map<std::string, std::uint32_t> rtt; ///< RTT per peer identifier text.
    std::optional<std::string> lastHandshake;                   ///< Latest kernel handshake (UTC RFC 3339).
    bool relayActive = false;                                   ///< Whether any peer currently uses the relay path.

    /// @brief Serialises the report into the `status` JSON object expected by the control plane.
    /// @return The JSON object.
    boost::json::object toJson() const;

    /// @brief Serialises the report into compact JSON text.
    /// @return The serialised JSON object.
    std::string toJsonString() const;
};

} // namespace wgnet::agent

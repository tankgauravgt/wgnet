#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>

#include <boost/asio/ip/udp.hpp>
#include <boost/container/flat_map.hpp>

#include "wgnet/core/Uuid.hpp"
#include "wgnet/relay/Claims.hpp"
#include "wgnet/relay/RelaySession.hpp"

namespace wgnet::relay
{

/**
 * @brief One node's relay registration (UDP endpoint, optional WebSocket session, token expiry).
 */
struct SessionRecord
{
    Uuid tenantId;                                          ///< Tenant owning the node.
    Uuid relayId;                                           ///< Relay the node registered with.
    std::optional<boost::asio::ip::udp::endpoint> udp;      ///< Learned UDP source endpoint.
    std::shared_ptr<RelaySession> websocket;                ///< Optional authenticated WebSocket session.
    std::int64_t expiresAt = 0;                             ///< Relay JWT expiry (Unix seconds).
    std::chrono::steady_clock::time_point lastSeen = std::chrono::steady_clock::now(); ///< Last UDP registration time.

    /// @brief Checks whether the session token is still valid at @p now.
    /// @param now Current Unix time in seconds.
    /// @return `true` while `now <= expiresAt`.
    bool isActive (std::int64_t now) const noexcept;

    /// @brief Checks whether the session should be removed.
    /// @param now Current Unix time in seconds.
    /// @param idleTimeout Maximum UDP-only idle duration.
    /// @return `true` when the token expired or a UDP-only session idled out.
    bool isExpired (std::int64_t now, std::chrono::seconds idleTimeout) const noexcept;
};

/**
 * @brief Destination of a relayed frame: WebSocket session and/or UDP endpoint.
 */
struct RouteTarget
{
    std::shared_ptr<RelaySession> websocket;               ///< Open WebSocket session, when available.
    std::optional<boost::asio::ip::udp::endpoint> udp;     ///< UDP endpoint, when available.
};

/**
 * @brief Registry of authenticated relay sessions.
 *
 * Uses `boost::container::flat_map` for cache-friendly, allocation-light lookups. All
 * calls run on the relay's single I/O thread, so no locking is required.
 */
class SessionTable
{
public:
    /// @brief Inserts or refreshes the UDP endpoint of an authenticated node.
    /// @param claims Verified relay JWT claims.
    /// @param source UDP source endpoint of the registration.
    void registerUdp (const Claims& claims, const boost::asio::ip::udp::endpoint& source);

    /// @brief Associates an authenticated WebSocket session with a node.
    /// @param claims Verified relay JWT claims.
    /// @param session Established WebSocket session.
    void registerWebSocket (const Claims& claims, const std::shared_ptr<RelaySession>& session);

    /// @brief Clears the WebSocket session of a node when it is the active one.
    /// @param nodeId Node identifier.
    /// @param session Session being detached.
    void detachWebSocket (const Uuid& nodeId, const RelaySession* session);

    /// @brief Maps a UDP source endpoint back to the node that registered it.
    /// @param source UDP source endpoint.
    /// @return Node identifier, or `std::nullopt` when unknown.
    std::optional<Uuid> lookupUdp (const boost::asio::ip::udp::endpoint& source) const;

    /// @brief Resolves the forwarding target for a frame.
    /// @param sourceId Authenticated sender node.
    /// @param destinationId Target node.
    /// @param now Current Unix time in seconds.
    /// @return The destination transport, or `std::nullopt` when either session is missing/expired or tenants differ.
    std::optional<RouteTarget> route (const Uuid& sourceId, const Uuid& destinationId, std::int64_t now) const;

    /// @brief Removes expired and idle sessions.
    /// @param now Current Unix time in seconds.
    /// @param idleTimeout Maximum UDP-only idle duration.
    void reap (std::int64_t now, std::chrono::seconds idleTimeout);

private:
    /// @brief Finds or creates the record of a node with refreshed tenant/relay binding.
    /// @param nodeId Node identifier.
    /// @param tenantId Tenant identifier.
    /// @param relayId Relay identifier.
    /// @return Reference to the stored record.
    SessionRecord& recordFor (const Uuid& nodeId, const Uuid& tenantId, const Uuid& relayId);

    /// @brief Computes the UDP index key of an endpoint.
    /// @param endpoint Endpoint to hash.
    /// @return 48-bit key combining IPv4 address and port.
    static std::uint64_t endpointKey (const boost::asio::ip::udp::endpoint& endpoint) noexcept;

    boost::container::flat_map<Uuid, SessionRecord> records; ///< Sessions indexed by node identifier.
    boost::container::flat_map<std::uint64_t, Uuid> udpIndex; ///< Reverse index from UDP source endpoint to node.
};

} // namespace wgnet::relay

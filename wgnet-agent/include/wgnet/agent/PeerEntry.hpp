#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include <boost/asio/ip/udp.hpp>
#include <boost/container/small_vector.hpp>

#include "wgnet/agent/NodeConfig.hpp"
#include "wgnet/agent/PeerPathContext.hpp"

namespace wgnet::agent
{

/**
 * @brief Runtime view of one overlay peer: parsed endpoints, probe health and path state.
 *
 * Parsed endpoint addresses are cached in an inline `boost::container::small_vector`
 * when the configuration changes so the 5 s probe loop never parses strings.
 */
class PeerEntry
{
public:
    /// Maximum number of parsed endpoint addresses kept per peer.
    static constexpr std::size_t maximumEndpoints = 4;

    /// @brief Creates a peer entry from a pushed peer configuration.
    /// @param configToUse Peer configuration.
    explicit PeerEntry (PeerConfig configToUse);

    /// @brief Replaces the configuration and reparses the endpoint cache.
    /// @param newConfig Updated peer configuration.
    void updateConfig (PeerConfig newConfig);

    /// @brief Returns the peer node identifier.
    /// @return Node UUID.
    const Uuid& id() const noexcept;

    /// @brief Returns the current peer configuration.
    /// @return Constant reference to the configuration.
    const PeerConfig& config() const noexcept;

    /// @brief Returns the number of cached parsed endpoints.
    /// @return Count between 0 and `maximumEndpoints`.
    std::size_t endpointCount() const noexcept;

    /// @brief Returns one cached endpoint.
    /// @param index Endpoint index below `endpointCount()`.
    /// @return The parsed UDP endpoint.
    const boost::asio::ip::udp::endpoint& endpointAt (std::size_t index) const noexcept;

    /// @brief Returns the host part of the private endpoint when present.
    /// @return IPv4 address text, or an empty view for public-only peers.
    std::string_view privateHost() const noexcept;

    /// @brief Accesses the path state context.
    /// @return Mutable reference to the context.
    PeerPathContext& path() noexcept;

    /// @brief Accesses the path state context.
    /// @return Constant reference to the context.
    const PeerPathContext& path() const noexcept;

    /// @brief Reports whether a PONG arrived within the freshness interval.
    /// @return `true` when the shim path is currently direct and fresh.
    bool isDirectFresh() const noexcept;

    /// @brief Returns the destination of the freshest direct PONG.
    /// @return The endpoint, or `std::nullopt` when no direct path is known.
    std::optional<boost::asio::ip::udp::endpoint> directDestination() const noexcept;

    /// @brief Records a successful direct PONG and updates the RTT estimate.
    /// @param destination Source endpoint of the PONG.
    void markDirect (const boost::asio::ip::udp::endpoint& destination);

    /// @brief Invalidates the direct path after probe expiry.
    void clearDirect() noexcept;

    /// @brief Tests whether the last PONG is older than @p age.
    /// @param age Freshness threshold.
    /// @return `true` when no PONG was ever received or it is older than @p age.
    bool pongOlderThan (std::chrono::seconds age) const noexcept;

    /// @brief Marks the start of a new probe round.
    void beginProbe() noexcept;

    /// @brief Returns the most recently measured probe RTT.
    /// @return RTT in milliseconds.
    std::uint32_t rttMs() const noexcept;

private:
    /// @brief Parses `peerConfig.endpoints` into the cached endpoint array.
    void parseEndpoints();

    PeerConfig peerConfig;                                       ///< Peer configuration.
    boost::container::small_vector<boost::asio::ip::udp::endpoint, maximumEndpoints> endpoints; ///< Cached parsed endpoints.
    std::string privateHostName;                                 ///< Host of the private endpoint (empty when none).
    PeerPathContext pathContext;                                 ///< Path state machine context.
    bool direct = false;                                         ///< Whether the shim direct path is believed healthy.
    std::optional<boost::asio::ip::udp::endpoint> directDst;     ///< Freshest direct PONG source.
    std::optional<std::chrono::steady_clock::time_point> lastPong; ///< Time of the last direct PONG.
    std::optional<std::chrono::steady_clock::time_point> probeStarted; ///< Start time of the current probe.
    std::uint32_t rtt = 0;                                       ///< Last measured RTT in milliseconds.
};

} // namespace wgnet::agent

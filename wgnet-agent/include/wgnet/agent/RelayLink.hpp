#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include <boost/asio/ip/udp.hpp>

#include "wgnet/agent/NodeConfig.hpp"
#include "wgnet/net/MessageStream.hpp"

namespace wgnet::agent
{

/**
 * @brief Runtime state of one relay: UDP registration health plus optional WebSocket fallback.
 */
class RelayLink
{
public:
    /// @brief Creates a relay link with its current relay JWT.
    /// @param configToUse Relay configuration.
    /// @param tokenToUse Relay JWT for this link.
    RelayLink (RelayConfig configToUse, std::string tokenToUse);

    /// @brief Returns the immutable relay configuration.
    /// @return Constant reference to the configuration.
    const RelayConfig& config() const noexcept;

    /// @brief Returns the relay identifier.
    /// @return Relay UUID.
    const Uuid& id() const noexcept;

    /// @brief Returns the current relay JWT.
    /// @return Token text.
    const std::string& token() const noexcept;

    /// @brief Replaces the relay JWT after a token refresh.
    /// @param newToken Fresh relay JWT.
    void setToken (std::string newToken);

    /// @brief Marks the UDP registration as healthy (HELLO_OK received).
    void markUdpOk() noexcept;

    /// @brief Marks the WebSocket fallback as alive.
    void markWsOk() noexcept;

    /// @brief Reports whether the UDP path is currently considered healthy.
    /// @return `true` after a recent HELLO_OK.
    bool isUdpAvailable() const noexcept;

    /// @brief Invalidates the UDP path when the last HELLO_OK is stale.
    /// @param maxAge Freshness threshold.
    void expireUdpIfStale (std::chrono::seconds maxAge) noexcept;

    /// @brief Returns the resolved relay UDP endpoint.
    /// @return UDP endpoint, or `std::nullopt` when not resolved yet.
    std::optional<boost::asio::ip::udp::endpoint> udpAddress() const;

    /// @brief Stores the resolved relay UDP endpoint.
    /// @param address Resolved endpoint.
    void setUdpAddress (boost::asio::ip::udp::endpoint address);

    /// @brief Returns the active WebSocket fallback stream.
    /// @return Shared stream, or `nullptr` when no fallback is connected.
    std::shared_ptr<net::MessageStream> webSocket() const;

    /// @brief Installs or clears the WebSocket fallback stream.
    /// @param stream Connected stream, or `nullptr` when cleared.
    void setWebSocket (std::shared_ptr<net::MessageStream> stream);

    /// @brief Reports whether a WebSocket connection task is already running.
    /// @return `true` while `DataPlane::runRelayWebSocket` is active for this link.
    bool webSocketTaskActive() const noexcept;

    /// @brief Marks the WebSocket connection task as started or finished.
    /// @param active New task state.
    void setWebSocketTaskActive (bool active) noexcept;

    /// @brief Closes the WebSocket fallback stream, if any (wakes its reader coroutine).
    void closeWebSocket();

private:
    RelayConfig relayConfig;                         ///< Relay configuration.
    std::string tokenText;                           ///< Current relay JWT.
    bool udpOk = false;                              ///< UDP registration health.
    std::optional<std::chrono::steady_clock::time_point> lastOk; ///< Last HELLO_OK time.
    std::optional<boost::asio::ip::udp::endpoint> udpAddr;       ///< Resolved relay UDP endpoint.
    std::shared_ptr<net::MessageStream> ws;          ///< Active WebSocket fallback.
    bool wsTask = false;                             ///< Whether a connection task is running.
};

} // namespace wgnet::agent

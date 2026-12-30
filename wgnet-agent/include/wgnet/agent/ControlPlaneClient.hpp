#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include <boost/asio/any_io_executor.hpp>
#include <boost/asio/awaitable.hpp>
#include <boost/container/flat_map.hpp>

#include "wgnet/agent/AgentConfig.hpp"
#include "wgnet/agent/NodeConfig.hpp"
#include "wgnet/core/Uuid.hpp"
#include "wgnet/net/HttpClient.hpp"

namespace wgnet::agent
{

/**
 * @brief Result of a successful node enrollment.
 */
struct EnrollResult
{
    Uuid nodeId;      ///< Assigned node identifier.
    std::string token; ///< Long-lived node bearer token.
    std::string overlayIp; ///< Assigned overlay IPv4 address.
    NodeConfig config; ///< Initial node configuration.
};

/**
 * @brief Facade over the node-authenticated control-plane REST API.
 *
 * Wraps `net::HttpClient` and Boost.JSON parsing for enrollment, configuration fetch
 * and relay token retrieval; failures are reported as `std::runtime_error`.
 */
class ControlPlaneClient
{
public:
    /// @brief Creates a client for one control-plane server.
    /// @param executor Executor driving HTTP coroutines.
    /// @param serverUrl Base URL (`http://cp:8080`).
    /// @param insecureTls Skip TLS verification when `true`.
    ControlPlaneClient (boost::asio::any_io_executor executor, std::string serverUrl, bool insecureTls);

    /// @brief Enrolls the node with a one-time key.
    /// @param config Agent configuration supplying key, name, region and tags.
    /// @param publicKey WireGuard public key (base64).
    /// @param result Receives the enrollment result including the initial configuration.
    /// @throws std::runtime_error On HTTP, transport or response-format failures.
    boost::asio::awaitable<void> enroll (const AgentConfig& config, std::string_view publicKey, EnrollResult& result);

    /// @brief Fetches the current configuration for an enrolled node.
    /// @param nodeToken Long-lived node bearer token.
    /// @param result Receives the parsed configuration.
    /// @throws std::runtime_error On HTTP, transport or response-format failures.
    boost::asio::awaitable<void> fetchConfig (std::string_view nodeToken, NodeConfig& result);

    /// @brief Fetches short-lived relay JWTs for the node.
    /// @param nodeToken Long-lived node bearer token.
    /// @param result Receives the map of relay UUID text to JWT.
    /// @throws std::runtime_error On HTTP, transport or response-format failures.
    boost::asio::awaitable<void> relayTokens (std::string_view nodeToken,
                                              boost::container::flat_map<std::string, std::string>& result);

    /// @brief Validates a response and parses its JSON body.
    /// @param response HTTP response.
    /// @param context Operation name used in error messages.
    /// @return The parsed JSON object.
    /// @throws std::runtime_error On non-2xx status or invalid JSON.
    static boost::json::object decodeBody (const net::HttpClient::Response& response, std::string_view context);

private:

    net::HttpClient http; ///< Underlying asynchronous HTTP client.
    std::string server;   ///< Base URL without trailing slash.
};

} // namespace wgnet::agent

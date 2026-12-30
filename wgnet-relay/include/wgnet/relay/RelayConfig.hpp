#pragma once

#include <string>

#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/ip/udp.hpp>

#include "wgnet/core/Uuid.hpp"

namespace wgnet::relay
{

/**
 * @brief Immutable-style configuration of one relay process.
 *
 * Produced by `RelayConfigBuilder` from environment variables and command-line overrides.
 */
struct RelayConfig
{
    Uuid id;                                     ///< Relay UUIDv7 shared with the control plane.
    std::string region;                          ///< Region label registered in the control plane.
    boost::asio::ip::udp::endpoint udpEndpoint;  ///< WGNP data listener (default 0.0.0.0:51821).
    boost::asio::ip::udp::endpoint stunEndpoint; ///< STUN binding listener (default 0.0.0.0:3478).
    boost::asio::ip::tcp::endpoint tlsEndpoint;  ///< TLS WebSocket listener (default 0.0.0.0:443).
    boost::asio::ip::tcp::endpoint httpEndpoint; ///< Plain health HTTP listener (default 127.0.0.1:8081).
    std::string certificatePath;                 ///< PEM certificate chain file.
    std::string keyPath;                         ///< PEM private key file.
    std::string secret;                          ///< Shared HS256 secret for relay JWTs.
};

} // namespace wgnet::relay

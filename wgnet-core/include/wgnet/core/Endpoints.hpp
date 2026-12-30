#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <boost/asio/ip/udp.hpp>

namespace wgnet
{

/**
 * @brief Helpers for parsing, formatting and classifying IPv4 socket endpoints.
 */
class Endpoints
{
public:
    /// @brief Boost.Asio endpoint type used across the codebase.
    using UdpEndpoint = boost::asio::ip::udp::endpoint;

    /// @brief Parses an `ipv4:port` string.
    /// @param text Endpoint text such as `10.0.0.1:51820`.
    /// @return The parsed endpoint, or `std::nullopt` when malformed or not IPv4.
    static std::optional<UdpEndpoint> parse (std::string_view text) noexcept;

    /// @brief Formats an endpoint as `ipv4:port`.
    /// @param endpoint Endpoint to format.
    /// @return The textual form.
    static std::string format (const UdpEndpoint& endpoint);

    /// @brief Tests whether an IPv4 address is RFC 1918 private.
    /// @param address Address to classify.
    /// @return `true` for 10/8, 172.16/12 and 192.168/16 addresses.
    static bool isPrivate (const boost::asio::ip::address& address) noexcept;

    /// @brief Collects the private IPv4 endpoints of all local interfaces.
    /// @param port Port appended to every address.
    /// @return Sorted, unique list of `ip:port` strings; loopback and link-local addresses are skipped.
    static std::vector<std::string> localPrivate (std::uint16_t port);

    /// @brief Builds a wildcard IPv4 endpoint bound to all interfaces.
    /// @param port Port to bind.
    /// @return The `0.0.0.0:port` endpoint.
    static UdpEndpoint anyEndpoint (std::uint16_t port) noexcept;
};

} // namespace wgnet

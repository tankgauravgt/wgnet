#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include <boost/asio/ip/udp.hpp>

namespace wgnet
{

/**
 * @brief Minimal STUN binding client used for public endpoint discovery.
 */
class StunProbe
{
public:
    /// @brief Builds a 20-byte STUN binding request with a random transaction id.
    /// @return The request bytes ready to be sent to the relay STUN port.
    static std::array<std::uint8_t, 20> createRequest() noexcept;

    /// @brief Parses a binding success response and extracts its XOR-MAPPED-ADDRESS.
    /// @param response Received datagram.
    /// @return The reflexive UDP endpoint, or `std::nullopt` for non-STUN/malformed input.
    static std::optional<boost::asio::ip::udp::endpoint> parseResponse (std::span<const std::uint8_t> response) noexcept;
};

/**
 * @brief STUN binding responder run by the relay.
 */
class StunResponder
{
public:
    /// @brief Answers a STUN binding request with an XOR-MAPPED-ADDRESS for the sender.
    /// @param request Received datagram.
    /// @param peer Source endpoint of the request.
    /// @return 32-byte binding success response, or `std::nullopt` when the datagram is not a binding request.
    static std::optional<std::array<std::uint8_t, 32>> respond (std::span<const std::uint8_t> request,
                                                                const boost::asio::ip::udp::endpoint& peer) noexcept;
};

} // namespace wgnet

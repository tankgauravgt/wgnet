#include "wgnet/core/Stun.hpp"

#include <openssl/rand.h>

namespace wgnet
{

namespace
{
    /// @brief STUN magic cookie value.
    constexpr std::uint32_t magicCookie = 0x2112a442;

    /// @brief Reads a big-endian 32-bit integer from a byte buffer.
    /// @param data Pointer to four bytes.
    /// @return The decoded value.
    std::uint32_t readBig32 (const std::uint8_t* data) noexcept
    {
        return (static_cast<std::uint32_t> (data[0]) << 24) | (static_cast<std::uint32_t> (data[1]) << 16)
               | (static_cast<std::uint32_t> (data[2]) << 8) | static_cast<std::uint32_t> (data[3]);
    }

    /// @brief Writes a big-endian 32-bit integer into a byte buffer.
    /// @param data Destination pointer.
    /// @param value Value to write.
    void writeBig32 (std::uint8_t* data, std::uint32_t value) noexcept
    {
        data[0] = static_cast<std::uint8_t> ((value >> 24) & 0xff);
        data[1] = static_cast<std::uint8_t> ((value >> 16) & 0xff);
        data[2] = static_cast<std::uint8_t> ((value >> 8) & 0xff);
        data[3] = static_cast<std::uint8_t> (value & 0xff);
    }
} // namespace

std::array<std::uint8_t, 20> StunProbe::createRequest() noexcept
{
    std::array<std::uint8_t, 20> request { };
    request[1] = 0x01;
    writeBig32 (request.data() + 4, magicCookie);
    (void) ::RAND_bytes (request.data() + 8, 12);
    return request;
}

std::optional<boost::asio::ip::udp::endpoint> StunProbe::parseResponse (std::span<const std::uint8_t> response) noexcept
{
    if (response.size() < 20 || response[0] != 0x01 || response[1] != 0x01 || readBig32 (response.data() + 4) != magicCookie)
        return std::nullopt;

    std::size_t offset = 20;

    while (offset + 4 <= response.size())
    {
        const auto attributeType = static_cast<std::uint16_t> ((response[offset] << 8) | response[offset + 1]);
        const auto attributeLength = static_cast<std::size_t> ((response[offset + 2] << 8) | response[offset + 3]);
        offset += 4;

        if (offset + attributeLength > response.size())
            return std::nullopt;

        if (attributeType == 0x0020 && attributeLength >= 8 && response[offset + 1] == 0x01)
        {
            const auto port = static_cast<std::uint16_t> (((response[offset + 2] << 8) | response[offset + 3]) ^ 0x2112);
            const auto cookie = static_cast<std::uint32_t> (magicCookie);
            const auto address = (readBig32 (response.data() + offset + 4) ^ cookie);
            return boost::asio::ip::udp::endpoint (boost::asio::ip::address_v4 (address), port);
        }

        offset += (attributeLength + 3) & ~std::size_t (3);
    }

    return std::nullopt;
}

std::optional<std::array<std::uint8_t, 32>> StunResponder::respond (std::span<const std::uint8_t> request,
                                                                     const boost::asio::ip::udp::endpoint& peer) noexcept
{
    if (request.size() < 20 || request[0] != 0x00 || request[1] != 0x01
        || readBig32 (request.data() + 4) != magicCookie || ! peer.address().is_v4())
    {
        return std::nullopt;
    }

    std::array<std::uint8_t, 32> response { };
    response[0] = 0x01;
    response[1] = 0x01;
    response[3] = 12;
    writeBig32 (response.data() + 4, magicCookie);
    for (std::size_t index = 0; index < 12; ++index)
        response[8 + index] = request[8 + index];

    response[21] = 0x20;
    response[23] = 8;
    response[25] = 0x01;
    const auto port = static_cast<std::uint16_t> (peer.port() ^ 0x2112);
    response[26] = static_cast<std::uint8_t> (port >> 8);
    response[27] = static_cast<std::uint8_t> (port & 0xff);
    writeBig32 (response.data() + 28, peer.address().to_v4().to_uint() ^ magicCookie);
    return response;
}

} // namespace wgnet

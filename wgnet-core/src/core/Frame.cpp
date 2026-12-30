#include "wgnet/core/Frame.hpp"

#include <algorithm>
#include <array>
#include <cstring>

#include <boost/endian/conversion.hpp>

namespace wgnet
{

namespace
{
    /// @brief Four-byte WGNP magic prefix.
    constexpr std::array<std::uint8_t, 4> magic { 'W', 'G', 'N', 'P' };
    /// @brief Current WGNP protocol version.
    constexpr std::uint8_t protocolVersion = 1;
    /// @brief Byte offset of the source UUID inside the header.
    constexpr std::size_t sourceOffset = 6;
    /// @brief Byte offset of the destination UUID inside the header.
    constexpr std::size_t destinationOffset = 22;
} // namespace

bool FrameCodec::looksLikeFrame (std::span<const std::uint8_t> buffer) noexcept
{
    return buffer.size() >= magic.size() && std::memcmp (buffer.data(), magic.data(), magic.size()) == 0;
}

std::optional<FrameView> FrameCodec::decode (std::span<const std::uint8_t> buffer) noexcept
{
    if (buffer.size() < headerLength || ! looksLikeFrame (buffer) || buffer[4] != protocolVersion)
        return std::nullopt;

    const auto rawType = buffer[5];

    if (rawType < static_cast<std::uint8_t> (FrameType::hello) || rawType > static_cast<std::uint8_t> (FrameType::error))
        return std::nullopt;

    std::array<std::uint8_t, Uuid::byteCount> sourceBytes { };
    std::array<std::uint8_t, Uuid::byteCount> destinationBytes { };
    std::memcpy (sourceBytes.data(), buffer.data() + sourceOffset, Uuid::byteCount);
    std::memcpy (destinationBytes.data(), buffer.data() + destinationOffset, Uuid::byteCount);

    FrameView frame;
    frame.type = static_cast<FrameType> (rawType);
    frame.src = Uuid::fromBytes (sourceBytes);
    frame.dst = Uuid::fromBytes (destinationBytes);
    frame.hasSrc = ! frame.src.isNil();
    frame.hasDst = ! frame.dst.isNil();
    frame.payload = buffer.subspan (headerLength);
    return frame;
}

std::size_t FrameCodec::encode (std::span<std::uint8_t> output,
                                FrameType type,
                                const Uuid* src,
                                const Uuid* dst,
                                std::span<const std::uint8_t> payload) noexcept
{
    if (payload.size() > maxPayload || output.size() < headerLength + payload.size())
        return 0;

    std::memcpy (output.data(), magic.data(), magic.size());
    output[4] = protocolVersion;
    output[5] = static_cast<std::uint8_t> (type);

    const auto writeUuid = [&output] (std::size_t offset, const Uuid* uuid) {
        if (uuid != nullptr)
        {
            const auto bytes = uuid->toBytes();
            std::memcpy (output.data() + offset, bytes.data(), Uuid::byteCount);
        }
        else
        {
            std::memset (output.data() + offset, 0, Uuid::byteCount);
        }
    };

    writeUuid (sourceOffset, src);
    writeUuid (destinationOffset, dst);

    if (! payload.empty())
        std::memcpy (output.data() + headerLength, payload.data(), payload.size());

    return headerLength + payload.size();
}

std::size_t FrameCodec::encodeHello (std::span<std::uint8_t> output,
                                     const Uuid& src,
                                     std::span<const std::uint8_t> token) noexcept
{
    return encode (output, FrameType::hello, &src, nullptr, token);
}

std::size_t FrameCodec::encodeHelloOk (std::span<std::uint8_t> output,
                                       const Uuid& node,
                                       std::string_view relayId) noexcept
{
    return encode (output, FrameType::helloOk, &node, &node,
                   std::span<const std::uint8_t> (reinterpret_cast<const std::uint8_t*> (relayId.data()), relayId.size()));
}

std::size_t FrameCodec::encodeData (std::span<std::uint8_t> output,
                                    const Uuid& src,
                                    const Uuid& dst,
                                    std::span<const std::uint8_t> payload) noexcept
{
    return encode (output, FrameType::data, &src, &dst, payload);
}

std::size_t FrameCodec::encodePing (std::span<std::uint8_t> output,
                                    const Uuid& src,
                                    const Uuid& dst,
                                    std::uint64_t timestampNanos) noexcept
{
    std::array<std::uint8_t, 8> timestamp { };
    boost::endian::store_big_u64 (timestamp.data(), timestampNanos);
    return encode (output, FrameType::ping, &src, &dst, timestamp);
}

std::size_t FrameCodec::encodePong (std::span<std::uint8_t> output,
                                    const Uuid& src,
                                    const Uuid& dst,
                                    std::span<const std::uint8_t> payload) noexcept
{
    return encode (output, FrameType::pong, &src, &dst, payload);
}

std::size_t FrameCodec::encodeError (std::span<std::uint8_t> output, std::string_view message) noexcept
{
    return encode (output, FrameType::error, nullptr, nullptr,
                   std::span<const std::uint8_t> (reinterpret_cast<const std::uint8_t*> (message.data()), message.size()));
}

} // namespace wgnet

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "wgnet/core/Uuid.hpp"

namespace wgnet
{

/**
 * @brief WGNP frame types exchanged between agents and the relay.
 */
enum class FrameType : std::uint8_t
{
    hello = 1,   ///< Node-to-relay registration carrying a relay JWT.
    helloOk = 2, ///< Relay acknowledgement carrying the relay UUID.
    data = 3,    ///< Opaque WireGuard ciphertext between two nodes.
    ping = 4,    ///< Direct probe request (echoed as pong).
    pong = 5,    ///< Direct probe reply.
    error = 6    ///< Relay error notification.
};

/**
 * @brief Non-owning view over one decoded WGNP frame inside a receive buffer.
 */
struct FrameView
{
    FrameType type = FrameType::error;  ///< Decoded frame type.
    Uuid src;                           ///< Source node identifier (nil when absent).
    Uuid dst;                           ///< Destination node identifier (nil when absent).
    bool hasSrc = false;                ///< Whether the source field is non-nil.
    bool hasDst = false;                ///< Whether the destination field is non-nil.
    std::span<const std::uint8_t> payload; ///< Payload view into the original buffer.
};

/**
 * @brief WGNP wire codec: 38-byte header (magic, version, type, src UUID, dst UUID) plus payload.
 *
 * Encoding writes into caller-provided buffers using `boost::endian` big-endian stores;
 * decoding returns a zero-copy `FrameView`.
 */
class FrameCodec
{
public:
    /// Size of the fixed frame header in bytes.
    static constexpr std::size_t headerLength = 4 + 1 + 1 + Uuid::byteCount + Uuid::byteCount;
    /// Largest payload that still fits a 65507-byte UDP datagram.
    static constexpr std::size_t maxPayload = 65507 - headerLength;

    /// @brief Cheap magic-byte check used to distinguish WGNP frames from raw WireGuard packets.
    /// @param buffer Received datagram.
    /// @return `true` when the buffer starts with `WGNP`.
    static bool looksLikeFrame (std::span<const std::uint8_t> buffer) noexcept;

    /// @brief Decodes a WGNP frame header without copying the payload.
    /// @param buffer Received datagram.
    /// @return A view over the frame, or `std::nullopt` when the header is invalid.
    static std::optional<FrameView> decode (std::span<const std::uint8_t> buffer) noexcept;

    /// @brief Encodes an arbitrary frame into a caller-provided buffer.
    /// @param output Destination buffer.
    /// @param type Frame type.
    /// @param src Optional source UUID (nullptr encodes nil).
    /// @param dst Optional destination UUID (nullptr encodes nil).
    /// @param payload Payload bytes.
    /// @return Bytes written, or 0 when the buffer is too small or the payload too large.
    static std::size_t encode (std::span<std::uint8_t> output,
                               FrameType type,
                               const Uuid* src,
                               const Uuid* dst,
                               std::span<const std::uint8_t> payload) noexcept;

    /// @brief Encodes a `hello` frame.
    /// @param output Destination buffer.
    /// @param src Node identifier.
    /// @param token Relay JWT bytes.
    /// @return Bytes written, or 0 on insufficient buffer space.
    static std::size_t encodeHello (std::span<std::uint8_t> output,
                                    const Uuid& src,
                                    std::span<const std::uint8_t> token) noexcept;

    /// @brief Encodes a `helloOk` frame.
    /// @param output Destination buffer.
    /// @param node Node identifier acknowledged by the relay.
    /// @param relayId Relay UUID as text.
    /// @return Bytes written, or 0 on insufficient buffer space.
    static std::size_t encodeHelloOk (std::span<std::uint8_t> output,
                                      const Uuid& node,
                                      std::string_view relayId) noexcept;

    /// @brief Encodes a `data` frame.
    /// @param output Destination buffer.
    /// @param src Source node identifier.
    /// @param dst Destination node identifier.
    /// @param payload Opaque ciphertext.
    /// @return Bytes written, or 0 on insufficient buffer space.
    static std::size_t encodeData (std::span<std::uint8_t> output,
                                   const Uuid& src,
                                   const Uuid& dst,
                                   std::span<const std::uint8_t> payload) noexcept;

    /// @brief Encodes a `ping` frame with a big-endian 64-bit timestamp payload.
    /// @param output Destination buffer.
    /// @param src Source node identifier.
    /// @param dst Destination node identifier.
    /// @param timestampNanos Timestamp payload (currently zero).
    /// @return Bytes written, or 0 on insufficient buffer space.
    static std::size_t encodePing (std::span<std::uint8_t> output,
                                   const Uuid& src,
                                   const Uuid& dst,
                                   std::uint64_t timestampNanos) noexcept;

    /// @brief Encodes a `pong` frame echoing the ping payload.
    /// @param output Destination buffer.
    /// @param src Source node identifier.
    /// @param dst Destination node identifier.
    /// @param payload Echoed payload (usually 8 bytes).
    /// @return Bytes written, or 0 on insufficient buffer space.
    static std::size_t encodePong (std::span<std::uint8_t> output,
                                   const Uuid& src,
                                   const Uuid& dst,
                                   std::span<const std::uint8_t> payload) noexcept;

    /// @brief Encodes an `error` frame with a UTF-8 message payload.
    /// @param output Destination buffer.
    /// @param message Human-readable error text.
    /// @return Bytes written, or 0 on insufficient buffer space.
    static std::size_t encodeError (std::span<std::uint8_t> output, std::string_view message) noexcept;
};

} // namespace wgnet

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include <boost/uuid/uuid.hpp>

namespace wgnet
{

/**
 * @brief 128-bit identifier used for every WGNet entity (UUIDv7 on creation).
 *
 * Wraps `boost::uuids::uuid` for storage, parsing and ordering while adding UUIDv7
 * (time-ordered) generation with cryptographically secure random bits.
 */
class Uuid
{
public:
    /// Number of bytes in a UUID.
    static constexpr std::size_t byteCount = 16;

    /// @brief Constructs the nil UUID (all zero bytes).
    Uuid() noexcept = default;

    /// @brief Wraps an existing Boost UUID value.
    /// @param value The Boost UUID to copy.
    explicit Uuid (const boost::uuids::uuid& value) noexcept;

    /// @brief Generates a new UUIDv7 using the current UTC time and OpenSSL randomness.
    /// @return The generated UUID.
    /// @throws std::runtime_error If OpenSSL cannot produce random bytes.
    static Uuid generateV7();

    /// @brief Parses a canonical hyphenated or plain 32-hex-character UUID string.
    /// @param text The textual UUID.
    /// @return The parsed UUID, or `std::nullopt` when the text is not a valid UUID.
    static std::optional<Uuid> parse (std::string_view text) noexcept;

    /// @brief Builds a UUID from exactly 16 network-order bytes.
    /// @param bytes The byte representation.
    /// @return The UUID containing a copy of those bytes.
    static Uuid fromBytes (std::span<const std::uint8_t, byteCount> bytes) noexcept;

    /// @brief Copies the 16 bytes of the UUID.
    /// @return The byte representation in network order.
    std::array<std::uint8_t, byteCount> toBytes() const noexcept;

    /// @brief Formats the UUID in canonical lower-case hyphenated form.
    /// @return The 36-character textual representation.
    std::string toString() const;

    /// @brief Tests whether all bytes are zero.
    /// @return `true` for the nil UUID.
    bool isNil() const noexcept;

    /// @brief Accesses the wrapped Boost UUID.
    /// @return A constant reference to the Boost UUID value.
    const boost::uuids::uuid& native() const noexcept;

    /// @brief Compares two UUIDs for equality.
    /// @param other The UUID to compare with.
    /// @return `true` when both UUIDs hold identical bytes.
    bool operator== (const Uuid& other) const noexcept;

    /// @brief Compares two UUIDs for inequality.
    /// @param other The UUID to compare with.
    /// @return `true` when the UUIDs differ.
    bool operator!= (const Uuid& other) const noexcept;

    /// @brief Orders UUIDs lexicographically by their bytes.
    /// @param other The UUID to compare with.
    /// @return `true` when this UUID sorts before @p other.
    bool operator< (const Uuid& other) const noexcept;

private:
    boost::uuids::uuid value { }; ///< Underlying Boost UUID storage.
};

} // namespace wgnet

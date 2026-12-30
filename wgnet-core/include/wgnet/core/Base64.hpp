#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace wgnet
{

/**
 * @brief Base64 and base64url codec used for JWT segments and WireGuard keys.
 */
class Base64
{
public:
    /// @brief Encodes bytes using the standard alphabet with `=` padding.
    /// @param data Bytes to encode.
    /// @return The padded standard base64 text.
    static std::string encode (std::span<const std::uint8_t> data);

    /// @brief Encodes a text view using the standard alphabet with padding.
    /// @param text Text to encode.
    /// @return The padded standard base64 text.
    static std::string encode (std::string_view text);

    /// @brief Decodes standard base64 (padding optional).
    /// @param text Encoded text.
    /// @return Decoded bytes, or `std::nullopt` for invalid input.
    static std::optional<std::vector<std::uint8_t>> decode (std::string_view text);

    /// @brief Encodes bytes using the base64url alphabet (JWT compatible).
    /// @param data Bytes to encode.
    /// @param padded Whether to append `=` padding characters.
    /// @return The base64url text.
    static std::string encodeUrl (std::span<const std::uint8_t> data, bool padded = false);

    /// @brief Decodes base64url text (padding optional).
    /// @param text Encoded text.
    /// @return Decoded bytes, or `std::nullopt` for invalid input.
    static std::optional<std::vector<std::uint8_t>> decodeUrl (std::string_view text);
};

} // namespace wgnet

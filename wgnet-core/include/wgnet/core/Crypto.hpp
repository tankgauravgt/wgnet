#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <utility>

namespace wgnet
{

/**
 * @brief SHA-256 hashing backed by OpenSSL EVP.
 */
class Sha256
{
public:
    /// @brief Computes the SHA-256 digest of a byte range.
    /// @param data Bytes to hash.
    /// @return The 32-byte digest.
    static std::array<std::uint8_t, 32> digest (std::span<const std::uint8_t> data);
};

/**
 * @brief HMAC-SHA256 signing backed by OpenSSL EVP.
 */
class HmacSha256
{
public:
    /// @brief Computes `HMAC-SHA256(key, message)`.
    /// @param key Shared secret key.
    /// @param message Message bytes to authenticate.
    /// @return The 32-byte message authentication code.
    static std::array<std::uint8_t, 32> sign (std::span<const std::uint8_t> key, std::span<const std::uint8_t> message);
};

/**
 * @brief X25519 key generation for WireGuard node keys (base64 raw keys).
 */
class X25519KeyPair
{
public:
    /// @brief Generates a fresh X25519 key pair.
    /// @return Pair of `{privateKeyBase64, publicKeyBase64}`.
    /// @throws std::runtime_error If OpenSSL key generation fails.
    static std::pair<std::string, std::string> generate();
};

} // namespace wgnet

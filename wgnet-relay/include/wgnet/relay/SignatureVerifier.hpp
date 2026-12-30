#pragma once

#include <string_view>

namespace wgnet::relay
{

/**
 * @brief Target interface of the signature-verification Adapter.
 *
 * Higher layers verify JWT signatures through this abstraction; concrete adapters
 * translate the call to a cryptographic library (OpenSSL HMAC-SHA256).
 */
class SignatureVerifier
{
public:
    virtual ~SignatureVerifier() = default;

    /// @brief Verifies a base64url signature over a signed text.
    /// @param signedText The JWT signing input (`header.payload`).
    /// @param signature Base64url-encoded signature segment.
    /// @return `true` when the signature matches in constant time.
    virtual bool verify (std::string_view signedText, std::string_view signature) const = 0;
};

} // namespace wgnet::relay

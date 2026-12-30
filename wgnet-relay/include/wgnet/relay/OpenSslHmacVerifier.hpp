#pragma once

#include <string>

#include "wgnet/relay/SignatureVerifier.hpp"

namespace wgnet::relay
{

/**
 * @brief Adapter translating `SignatureVerifier` calls into OpenSSL HMAC-SHA256.
 */
class OpenSslHmacVerifier final : public SignatureVerifier
{
public:
    /// @brief Stores the shared HMAC secret.
    /// @param sharedSecret Symmetric key used for HS256 verification.
    explicit OpenSslHmacVerifier (std::string sharedSecret);

    /// @brief Verifies an HS256 signature over the JWT signing input.
    /// @param signedText The JWT signing input (`header.payload`).
    /// @param signature Base64url-encoded signature segment.
    /// @return `true` when the recomputed base64url MAC equals @p signature.
    bool verify (std::string_view signedText, std::string_view signature) const override;

private:
    std::string secret; ///< Shared HMAC secret.
};

} // namespace wgnet::relay

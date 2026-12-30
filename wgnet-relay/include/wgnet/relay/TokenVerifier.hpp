#pragma once

#include <memory>
#include <optional>
#include <string_view>

#include "wgnet/core/Uuid.hpp"
#include "wgnet/relay/Claims.hpp"
#include "wgnet/relay/SignatureVerifier.hpp"

namespace wgnet::relay
{

/**
 * @brief Validates relay JWTs: structure, claims, relay binding, signature and expiry.
 */
class TokenVerifier
{
public:
    /// @brief Creates a verifier bound to one relay.
    /// @param verifier Signature-verification strategy/adapter (HS256).
    /// @param relayId Relay identifier every accepted token must carry.
    TokenVerifier (std::shared_ptr<const SignatureVerifier> verifier, Uuid relayId);

    /// @brief Verifies a compact JWS token.
    /// @param token Serialized JWT (`header.payload.signature`).
    /// @return The verified claims, or `std::nullopt` when the token is rejected.
    std::optional<Claims> verify (std::string_view token) const;

private:
    std::shared_ptr<const SignatureVerifier> signatureVerifier; ///< Signature verification strategy.
    Uuid expectedRelayId;                                      ///< Relay identifier required in `relay_id`.
};

} // namespace wgnet::relay

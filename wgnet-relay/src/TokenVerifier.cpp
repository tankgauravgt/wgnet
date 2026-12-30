#include "wgnet/relay/TokenVerifier.hpp"

#include <chrono>
#include <utility>

#include <boost/json/parse.hpp>

#include "wgnet/core/Base64.hpp"

namespace wgnet::relay
{

TokenVerifier::TokenVerifier (std::shared_ptr<const SignatureVerifier> verifier, Uuid relayId)
    : signatureVerifier (std::move (verifier)),
      expectedRelayId (relayId)
{
}

std::optional<Claims> TokenVerifier::verify (std::string_view token) const
{
    const auto firstDot = token.find ('.');

    if (firstDot == std::string_view::npos)
        return std::nullopt;

    const auto secondDot = token.find ('.', firstDot + 1);

    if (secondDot == std::string_view::npos || token.find ('.', secondDot + 1) != std::string_view::npos)
        return std::nullopt;

    const auto payloadText = token.substr (firstDot + 1, secondDot - firstDot - 1);
    const auto signatureText = token.substr (secondDot + 1);
    const auto payloadBytes = Base64::decodeUrl (payloadText);

    if (! payloadBytes.has_value())
        return std::nullopt;

    Claims claims;

    try
    {
        const auto parsed = boost::json::parse (std::string_view (reinterpret_cast<const char*> (payloadBytes->data()), payloadBytes->size()));

        if (! parsed.is_object())
            return std::nullopt;

        const auto extracted = Claims::fromJson (parsed.as_object());

        if (! extracted.has_value())
            return std::nullopt;

        claims = *extracted;
    }
    catch (const boost::system::system_error&)
    {
        return std::nullopt;
    }

    if (claims.kind != "relay")
        return std::nullopt;

    const auto relayId = claims.relayId();

    if (! relayId.has_value() || *relayId != expectedRelayId)
        return std::nullopt;

    if (! claims.nodeId().has_value() || ! claims.tenantId().has_value())
        return std::nullopt;

    if (signatureVerifier == nullptr || ! signatureVerifier->verify (token.substr (0, secondDot), signatureText))
        return std::nullopt;

    const auto now = std::chrono::duration_cast<std::chrono::seconds> (
                         std::chrono::system_clock::now().time_since_epoch())
                         .count();

    if (now > claims.expiresAt + 5)
        return std::nullopt;

    return claims;
}

} // namespace wgnet::relay

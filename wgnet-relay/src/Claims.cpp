#include "wgnet/relay/Claims.hpp"

#include <boost/json/value.hpp>
#include <boost/json/value_to.hpp>

namespace wgnet::relay
{

namespace
{
    /// @brief Reads an optional string field from a JSON object.
    /// @param document JSON object.
    /// @param key Field name.
    /// @param target Output string; cleared when absent.
    /// @return `false` when the field exists with a non-string type.
    bool readString (const boost::json::object& document, const char* key, std::string& target)
    {
        const auto* value = document.if_contains (key);

        if (value == nullptr)
        {
            target.clear();
            return true;
        }

        if (! value->is_string())
            return false;

        target = std::string (value->as_string());
        return true;
    }
} // namespace

std::optional<Claims> Claims::fromJson (const boost::json::object& document)
{
    Claims claims;

    if (! readString (document, "iss", claims.issuer) || ! readString (document, "sub", claims.subject)
        || ! readString (document, "kind", claims.kind) || ! readString (document, "tenant_id", claims.tenantIdText)
        || ! readString (document, "relay_id", claims.relayIdText))
    {
        return std::nullopt;
    }

    if (const auto* expiry = document.if_contains ("exp"); expiry != nullptr)
    {
        if (! expiry->is_int64() && ! expiry->is_uint64())
            return std::nullopt;

        claims.expiresAt = expiry->is_int64() ? expiry->as_int64() : static_cast<std::int64_t> (expiry->as_uint64());
    }

    return claims;
}

std::optional<Uuid> Claims::nodeId() const noexcept
{
    return Uuid::parse (subject);
}

std::optional<Uuid> Claims::tenantId() const noexcept
{
    return Uuid::parse (tenantIdText);
}

std::optional<Uuid> Claims::relayId() const noexcept
{
    return Uuid::parse (relayIdText);
}

} // namespace wgnet::relay

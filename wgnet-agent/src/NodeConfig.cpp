#include "wgnet/agent/NodeConfig.hpp"

#include <string_view>

#include <boost/json/array.hpp>
#include <boost/json/value.hpp>

#include "wgnet/core/Endpoints.hpp"

namespace wgnet::agent
{

namespace
{
    /// @brief Reads a string field or returns a fallback when absent/non-string.
    /// @param document JSON object.
    /// @param key Field name.
    /// @param fallback Value returned when the field is missing.
    /// @return The string value or @p fallback.
    std::string stringOr (const boost::json::object& document, const char* key, std::string fallback = { })
    {
        const auto* value = document.if_contains (key);

        if (value == nullptr || ! value->is_string())
            return fallback;

        return std::string (value->as_string());
    }

    /// @brief Reads an unsigned integer field or returns a fallback.
    /// @param document JSON object.
    /// @param key Field name.
    /// @param fallback Value returned when the field is missing or non-numeric.
    /// @return The numeric value clamped into `std::uint16_t`.
    std::uint16_t unsignedOr (const boost::json::object& document, const char* key, std::uint16_t fallback)
    {
        const auto* value = document.if_contains (key);

        if (value == nullptr || ! value->is_number())
            return fallback;

        return static_cast<std::uint16_t> (value->is_int64() ? value->as_int64() : static_cast<std::int64_t> (value->as_uint64()));
    }

    /// @brief Reads a JSON array of strings.
    /// @param document JSON object.
    /// @param key Field name.
    /// @return The collected strings (empty when absent or not an array).
    std::vector<std::string> stringList (const boost::json::object& document, const char* key)
    {
        std::vector<std::string> items;
        const auto* value = document.if_contains (key);

        if (value == nullptr || ! value->is_array())
            return items;

        for (const auto& entry : value->as_array())
        {
            if (entry.is_string())
                items.emplace_back (entry.as_string());
        }

        return items;
    }
} // namespace

std::optional<RelayConfig> RelayConfig::fromJson (const boost::json::object& document)
{
    const auto id = Uuid::parse (stringOr (document, "id"));
    const auto host = stringOr (document, "host");

    if (! id.has_value() || host.empty())
        return std::nullopt;

    RelayConfig config;
    config.id = *id;
    config.host = host;
    config.udpPort = unsignedOr (document, "udp_port", 51821);
    config.tlsPort = unsignedOr (document, "tls_port", 443);
    config.stunPort = unsignedOr (document, "stun_port", 3478);
    return config;
}

std::optional<std::string> PeerConfig::privateEndpoint() const
{
    for (const auto& endpoint : endpoints)
    {
        const auto parsed = Endpoints::parse (endpoint);

        if (parsed.has_value() && Endpoints::isPrivate (parsed->address()))
            return endpoint;
    }

    return std::nullopt;
}

std::string PeerConfig::firstAllowedIp() const
{
    if (! allowedIps.empty())
        return allowedIps.front();

    return overlayIp + "/32";
}

std::optional<PeerConfig> PeerConfig::fromJson (const boost::json::object& document)
{
    const auto nodeId = Uuid::parse (stringOr (document, "node_id"));

    if (! nodeId.has_value())
        return std::nullopt;

    PeerConfig config;
    config.nodeId = *nodeId;
    config.name = stringOr (document, "name");
    config.publicKey = stringOr (document, "public_key");
    config.overlayIp = stringOr (document, "overlay_ip");
    config.endpoints = stringList (document, "endpoints");
    config.allowedIps = stringList (document, "allowed_ips");
    config.relayId = stringOr (document, "relay_id");
    config.persistentKeepalive = unsignedOr (document, "persistent_keepalive", 25);
    config.tags = stringList (document, "tags");
    return config;
}

std::optional<IngressRule> IngressRule::fromJson (const boost::json::object& document)
{
    IngressRule rule;
    rule.description = stringOr (document, "description");
    rule.sources = stringList (document, "sources");
    rule.protocol = stringOr (document, "protocol", "any");
    const auto* ports = document.if_contains ("ports");

    if (ports != nullptr && ports->is_array())
    {
        for (const auto& port : ports->as_array())
        {
            if (port.is_number())
                rule.ports.push_back (static_cast<std::uint16_t> (port.is_int64() ? port.as_int64() : static_cast<std::int64_t> (port.as_uint64())));
        }
    }

    return rule;
}

const RelayConfig* NodeConfig::primaryOrFirstRelay() const noexcept
{
    if (primaryRelay.has_value())
        return &*primaryRelay;

    return relays.empty() ? nullptr : &relays.front();
}

std::optional<NodeConfig> NodeConfig::fromJson (const boost::json::object& document)
{
    const auto nodeId = Uuid::parse (stringOr (document, "node_id"));
    const auto tenantId = Uuid::parse (stringOr (document, "tenant_id"));

    if (! nodeId.has_value() || ! tenantId.has_value())
        return std::nullopt;

    NodeConfig config;
    config.version = stringOr (document, "version");
    config.nodeId = *nodeId;
    config.tenantId = *tenantId;
    config.overlayIp = stringOr (document, "overlay_ip");
    config.publicKey = stringOr (document, "public_key");
    config.defaultAction = stringOr (document, "default_action", "deny");
    config.mtu = unsignedOr (document, "mtu", 1390);

    if (const auto* peers = document.if_contains ("peers"); peers != nullptr && peers->is_array())
    {
        for (const auto& entry : peers->as_array())
        {
            if (entry.is_object())
            {
                if (auto peer = PeerConfig::fromJson (entry.as_object()))
                    config.peers.push_back (std::move (*peer));
            }
        }
    }

    if (const auto* primary = document.if_contains ("primary_relay"); primary != nullptr && primary->is_object())
    {
        if (auto relay = RelayConfig::fromJson (primary->as_object()))
            config.primaryRelay = std::move (*relay);
    }

    if (const auto* relays = document.if_contains ("relays"); relays != nullptr && relays->is_array())
    {
        for (const auto& entry : relays->as_array())
        {
            if (entry.is_object())
            {
                if (auto relay = RelayConfig::fromJson (entry.as_object()))
                    config.relays.push_back (std::move (*relay));
            }
        }
    }

    if (const auto* ingress = document.if_contains ("ingress"); ingress != nullptr && ingress->is_array())
    {
        for (const auto& entry : ingress->as_array())
        {
            if (entry.is_object())
            {
                if (auto rule = IngressRule::fromJson (entry.as_object()))
                    config.ingress.push_back (std::move (*rule));
            }
        }
    }

    return config;
}

} // namespace wgnet::agent

#include "wgnet/relay/RelayConfigBuilder.hpp"

#include <cstdlib>
#include <stdexcept>

#include <boost/algorithm/string/case_conv.hpp>

#include "wgnet/core/Endpoints.hpp"

namespace wgnet::relay
{

namespace
{
    /// @brief Parses an `ipv4:port` string into a TCP endpoint.
    /// @param text Textual endpoint.
    /// @return The TCP endpoint, or `std::nullopt` when malformed.
    std::optional<boost::asio::ip::tcp::endpoint> parseTcpEndpoint (std::string_view text)
    {
        const auto udpEndpoint = Endpoints::parse (text);

        if (! udpEndpoint.has_value())
            return std::nullopt;

        return boost::asio::ip::tcp::endpoint (udpEndpoint->address(), udpEndpoint->port());
    }
} // namespace

RelayConfigBuilder::RelayConfigBuilder()
    : idText (environmentOr ("WGNET_RELAY_ID", "")),
      region (environmentOr ("WGNET_RELAY_REGION", "")),
      udpText (environmentOr ("WGNET_RELAY_UDP", "0.0.0.0:51821")),
      stunText (environmentOr ("WGNET_RELAY_STUN", "0.0.0.0:3478")),
      tlsText (environmentOr ("WGNET_RELAY_TLS", "0.0.0.0:443")),
      httpText (environmentOr ("WGNET_RELAY_HTTP", "127.0.0.1:8081")),
      certificatePath (environmentOr ("WGNET_RELAY_TLS_CERT", "")),
      keyPath (environmentOr ("WGNET_RELAY_TLS_KEY", "")),
      secret (environmentOr ("WGNET_RELAY_SECRET", ""))
{
}

std::string RelayConfigBuilder::environmentOr (const char* name, std::string_view fallback)
{
    if (const auto* value = std::getenv (name); value != nullptr)
        return value;

    return std::string (fallback);
}

RelayConfigBuilder& RelayConfigBuilder::applyArguments (int argc, char** argv)
{
    for (int index = 1; index < argc; ++index)
    {
        const std::string_view argument (argv[index]);
        const auto equals = argument.find ('=');

        if (equals == std::string_view::npos)
            continue;

        const auto name = argument.substr (0, equals);
        const auto value = std::string (argument.substr (equals + 1));

        if (name == "--id") idText = value;
        else if (name == "--region") region = value;
        else if (name == "--udp") udpText = value;
        else if (name == "--stun") stunText = value;
        else if (name == "--tls") tlsText = value;
        else if (name == "--http") httpText = value;
        else if (name == "--tls-cert") certificatePath = value;
        else if (name == "--tls-key") keyPath = value;
        else if (name == "--secret") secret = value;
    }

    return *this;
}

RelayConfig RelayConfigBuilder::build() const
{
    const auto id = Uuid::parse (idText);

    if (! id.has_value() || ((id->toBytes()[6] >> 4) & 0x0f) != 7)
        throw std::runtime_error ("WGNET_RELAY_ID must be a UUIDv7");

    if (secret.size() < 16)
        throw std::runtime_error ("WGNET_RELAY_SECRET is required (min 16 characters)");

    const auto udpEndpoint = Endpoints::parse (udpText);
    const auto stunEndpoint = Endpoints::parse (stunText);
    const auto tlsEndpoint = parseTcpEndpoint (tlsText);
    const auto httpEndpoint = parseTcpEndpoint (httpText);

    if (! udpEndpoint.has_value() || ! stunEndpoint.has_value() || ! tlsEndpoint.has_value() || ! httpEndpoint.has_value())
        throw std::runtime_error ("invalid relay listen address");

    RelayConfig config;
    config.id = *id;
    config.region = region;
    config.udpEndpoint = *udpEndpoint;
    config.stunEndpoint = *stunEndpoint;
    config.tlsEndpoint = *tlsEndpoint;
    config.httpEndpoint = *httpEndpoint;
    config.certificatePath = certificatePath;
    config.keyPath = keyPath;
    config.secret = secret;
    return config;
}

} // namespace wgnet::relay

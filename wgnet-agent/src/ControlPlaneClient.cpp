#include "wgnet/agent/ControlPlaneClient.hpp"

#include <fstream>
#include <stdexcept>
#include <utility>

#include <boost/json/array.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/serialize.hpp>
#include <boost/json/value.hpp>

namespace wgnet::agent
{

namespace asio = boost::asio;

namespace
{
    /// @brief Determines the hostname reported during enrollment.
    /// @param config Agent configuration providing the optional explicit name.
    /// @return Configured name, `/etc/hostname` content or `wgnet-node`.
    std::string resolveHostname (const AgentConfig& config)
    {
        if (! config.name.empty())
            return config.name;

        std::ifstream input ("/etc/hostname");
        std::string hostname;

        if (std::getline (input, hostname) && ! hostname.empty())
            return hostname;

        return "wgnet-node";
    }

    /// @brief Serialises the enrollment request body.
    /// @param config Agent configuration.
    /// @param publicKey WireGuard public key (base64).
    /// @return The JSON request body text.
    std::string buildEnrollBody (const AgentConfig& config, std::string_view publicKey)
    {
        boost::json::object body;
        body["enrollment_key"] = std::string_view (config.enrollmentKey);
        body["public_key"] = publicKey;
        body["hostname"] = std::string_view (resolveHostname (config));
        body["region"] = std::string_view (config.region);
        body["endpoints"] = boost::json::array { };
        boost::json::array tags;

        for (const auto& tag : config.tags)
            tags.push_back (boost::json::value (std::string_view (tag)));

        body["tags"] = std::move (tags);
        return boost::json::serialize (body);
    }
    /// @brief Parses an enrollment response into an `EnrollResult`.
    /// @param response HTTP response.
    /// @return The parsed result.
    /// @throws std::runtime_error On non-2xx status or malformed body.
    EnrollResult parseEnrollResponse (const net::HttpClient::Response& response)
    {
        const auto document = ControlPlaneClient::decodeBody (response, "enroll");
        const auto* nodeId = document.if_contains ("node_id");
        const auto* token = document.if_contains ("token");
        const auto* overlayIp = document.if_contains ("overlay_ip");
        const auto* nodeConfig = document.if_contains ("config");

        if (nodeId == nullptr || token == nullptr || overlayIp == nullptr || nodeConfig == nullptr)
            throw std::runtime_error ("enroll failed: response incomplete");

        const auto parsedId = nodeId->is_string() ? Uuid::parse (nodeId->as_string()) : std::nullopt;

        if (! parsedId.has_value())
            throw std::runtime_error ("enroll failed: missing node id");

        EnrollResult result;
        result.nodeId = *parsedId;
        result.token = token->is_string() ? std::string (token->as_string()) : std::string();
        result.overlayIp = overlayIp->is_string() ? std::string (overlayIp->as_string()) : std::string();

        if (! nodeConfig->is_object() || result.token.empty())
            throw std::runtime_error ("enroll failed: response incomplete");

        const auto parsedConfig = NodeConfig::fromJson (nodeConfig->as_object());

        if (! parsedConfig.has_value())
            throw std::runtime_error ("enroll failed: invalid config");

        result.config = *parsedConfig;
        return result;
    }

    /// @brief Parses a config response into a `NodeConfig`.
    /// @param response HTTP response.
    /// @return The parsed configuration.
    /// @throws std::runtime_error On malformed body.
    NodeConfig parseConfigResponse (const net::HttpClient::Response& response)
    {
        const auto document = ControlPlaneClient::decodeBody (response, "config");
        const auto parsed = NodeConfig::fromJson (document);

        if (! parsed.has_value())
            throw std::runtime_error ("config failed: missing required fields");

        return *parsed;
    }

    /// @brief Parses a relay token response.
    /// @param response HTTP response.
    /// @return Map of relay UUID text to JWT.
    /// @throws std::runtime_error On malformed body.
    boost::container::flat_map<std::string, std::string> parseRelayTokensResponse (const net::HttpClient::Response& response)
    {
        const auto document = ControlPlaneClient::decodeBody (response, "relay tokens");
        const auto* tokens = document.if_contains ("tokens");

        if (tokens == nullptr || ! tokens->is_object())
            throw std::runtime_error ("relay tokens failed: missing tokens");

        boost::container::flat_map<std::string, std::string> result;

        for (const auto& [key, value] : tokens->as_object())
        {
            if (value.is_string())
                result[std::string (key)] = std::string (value.as_string());
        }

        return result;
    }
} // namespace

ControlPlaneClient::ControlPlaneClient (asio::any_io_executor executor, std::string serverUrl, bool insecureTls)
    : http (std::move (executor), insecureTls),
      server (std::move (serverUrl))
{
    while (! server.empty() && server.back() == '/')
        server.pop_back();
}

boost::json::object ControlPlaneClient::decodeBody (const net::HttpClient::Response& response, std::string_view context)
{
    try
    {
        const auto document = boost::json::parse (response.body);

        if (response.status < 200 || response.status >= 300)
        {
            std::string detail = response.body;

            if (document.is_object())
            {
                const auto& object = document.as_object();
                const auto* error = object.if_contains ("error");

                if (error == nullptr)
                    error = object.if_contains ("message");

                if (error != nullptr && error->is_string())
                    detail = std::string (error->as_string());
            }

            throw std::runtime_error (std::string (context) + " failed " + std::to_string (response.status) + ": " + detail);
        }

        if (! document.is_object())
            throw std::runtime_error (std::string (context) + " failed: response is not a JSON object");

        return document.as_object();
    }
    catch (const boost::system::system_error& error)
    {
        throw std::runtime_error (std::string (context) + " failed: invalid JSON (" + error.what() + ")");
    }
}

asio::awaitable<void> ControlPlaneClient::enroll (const AgentConfig& config, std::string_view publicKey, EnrollResult& result)
{
    net::HttpClient::HeaderList headers;
    headers.emplace_back ("Content-Type", "application/json");
    const auto url = server + "/v1/enroll";
    const auto body = buildEnrollBody (config, publicKey);
    const auto response = co_await http.execute ("POST", url, std::move (headers), body);
    result = parseEnrollResponse (response);
}

asio::awaitable<void> ControlPlaneClient::fetchConfig (std::string_view nodeToken, NodeConfig& result)
{
    net::HttpClient::HeaderList headers;
    headers.emplace_back ("Authorization", "Bearer " + std::string (nodeToken));
    const auto url = server + "/v1/node/config";
    const auto response = co_await http.execute ("GET", url, std::move (headers), std::string_view { });
    result = parseConfigResponse (response);
}

asio::awaitable<void> ControlPlaneClient::relayTokens (std::string_view nodeToken,
                                                       boost::container::flat_map<std::string, std::string>& result)
{
    net::HttpClient::HeaderList headers;
    headers.emplace_back ("Authorization", "Bearer " + std::string (nodeToken));
    const auto url = server + "/v1/node/relay-tokens";
    const auto response = co_await http.execute ("GET", url, std::move (headers), std::string_view { });
    result = parseRelayTokensResponse (response);
}

} // namespace wgnet::agent

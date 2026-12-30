#pragma once

#include <optional>
#include <string>
#include <string_view>

#include <boost/json/object.hpp>
#include <boost/json/value.hpp>

#include "wgnet/net/HttpClient.hpp"

namespace wgnet::cli
{

/**
 * @brief Blocking facade over the control-plane JSON API used by CLI commands.
 *
 * Each call drives a private Boost.Asio I/O context to completion and translates HTTP
 * or JSON failures into `std::runtime_error`.
 */
class ApiClient
{
public:
    /// @brief Creates a client for one server.
    /// @param serverUrl Base URL (`http://cp:8080`).
    /// @param bearerToken Optional user token sent as `Authorization: Bearer`.
    ApiClient (std::string serverUrl, std::optional<std::string> bearerToken);

    /// @brief Performs a GET request and parses the JSON response.
    /// @param path Request path (for example `/v1/tenants`).
    /// @return The parsed JSON value.
    /// @throws std::runtime_error On transport, status or JSON failures.
    boost::json::value get (std::string_view path) const;

    /// @brief Performs a POST request with a JSON body.
    /// @param path Request path.
    /// @param body JSON object sent as the request body.
    /// @return The parsed JSON value.
    /// @throws std::runtime_error On transport, status or JSON failures.
    boost::json::value post (std::string_view path, const boost::json::object& body) const;

    /// @brief Performs a DELETE request.
    /// @param path Request path.
    /// @return The parsed JSON value.
    /// @throws std::runtime_error On transport, status or JSON failures.
    boost::json::value del (std::string_view path) const;

    /// @brief Performs a PUT request with a YAML body and returns the raw response text.
    /// @param path Request path.
    /// @param yamlText Policy document.
    /// @return The response body text.
    /// @throws std::runtime_error On transport or status failures.
    std::string putYaml (std::string_view path, std::string_view yamlText) const;

private:
    /// @brief Executes one HTTP request synchronously.
    /// @param method HTTP verb.
    /// @param path Request path appended to the base URL.
    /// @param body Request body.
    /// @param contentType Content type header (empty for none).
    /// @return The HTTP response.
    /// @throws std::runtime_error On transport failures.
    net::HttpClient::Response execute (std::string_view method,
                                       std::string_view path,
                                       std::string_view body,
                                       std::string_view contentType) const;

    /// @brief Validates a response status and parses its JSON body.
    /// @param response HTTP response.
    /// @param context Operation name used in error messages.
    /// @return The parsed JSON value.
    /// @throws std::runtime_error On non-2xx status or invalid JSON.
    static boost::json::value decode (const net::HttpClient::Response& response, std::string_view context);

    std::string server;              ///< Base URL without trailing slash.
    std::optional<std::string> token; ///< Optional bearer token.
};

} // namespace wgnet::cli

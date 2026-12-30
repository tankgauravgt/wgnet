#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <boost/asio/any_io_executor.hpp>
#include <boost/asio/awaitable.hpp>

namespace wgnet::net
{

/**
 * @brief Asynchronous HTTP/1.1 client built on Boost.Beast (plain TCP and TLS).
 *
 * Used by the agent for enrollment, config fetch and relay token requests, and by the
 * CLI for control-plane operations. One client instance may issue sequential requests.
 */
class HttpClient
{
public:
    /// @brief Extra request headers.
    using HeaderList = std::vector<std::pair<std::string, std::string>>;

    /// @brief Status code and body of an HTTP response.
    struct Response
    {
        unsigned status = 0; ///< HTTP status code.
        std::string body;    ///< Response body.
    };

    /// @brief Creates a client bound to an executor.
    /// @param executor Executor driving all asynchronous operations.
    /// @param insecureTls When `true`, TLS certificate verification is skipped.
    HttpClient (boost::asio::any_io_executor executor, bool insecureTls = false);

    /// @brief Sends one HTTP request and reads the complete response.
    /// @param method HTTP verb such as `GET` or `POST`.
    /// @param url Absolute `http://` or `https://` URL.
    /// @param headers Extra request headers.
    /// @param body Optional request body (sets Content-Length automatically).
    /// @return The response status and body.
    /// @throws std::runtime_error When the URL cannot be parsed.
    /// @throws boost::system::system_error On resolution, connection, TLS or HTTP failure.
    boost::asio::awaitable<Response> execute (std::string_view method,
                                              std::string_view url,
                                              HeaderList headers,
                                              std::string_view body = { });

private:
    /// @brief Executes the request over a plain TCP connection.
    /// @param method HTTP verb.
    /// @param host Target host.
    /// @param port Target port.
    /// @param target Request target (path and query).
    /// @param headers Extra request headers.
    /// @param body Optional request body.
    /// @return The response.
    boost::asio::awaitable<Response> executePlain (std::string_view method,
                                                   const std::string& host,
                                                   std::uint16_t port,
                                                   const std::string& target,
                                                   HeaderList headers,
                                                   std::string_view body);

    /// @brief Executes the request over a TLS connection.
    /// @param method HTTP verb.
    /// @param host Target host (also used for SNI and verification).
    /// @param port Target port.
    /// @param target Request target (path and query).
    /// @param headers Extra request headers.
    /// @param body Optional request body.
    /// @return The response.
    boost::asio::awaitable<Response> executeTls (std::string_view method,
                                                 const std::string& host,
                                                 std::uint16_t port,
                                                 const std::string& target,
                                                 HeaderList headers,
                                                 std::string_view body);

    boost::asio::any_io_executor executor; ///< Executor for sockets and resolvers.
    bool insecure = false;                 ///< TLS verification bypass flag.
};

} // namespace wgnet::net

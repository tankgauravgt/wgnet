#include "wgnet/net/HttpClient.hpp"

#include <stdexcept>

#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/ssl/context.hpp>
#include <boost/asio/ssl/host_name_verification.hpp>
#include <boost/asio/ssl/stream.hpp>
#include <boost/asio/use_awaitable.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/core/flat_buffer.hpp>
#include <boost/beast/core/tcp_stream.hpp>
#include <boost/beast/http.hpp>
#include <boost/url/parse.hpp>
#include <openssl/ssl.h>

namespace wgnet::net
{

namespace asio = boost::asio;
namespace beast = boost::beast;
namespace http = beast::http;

namespace
{
    /// @brief Writes a Beast HTTP request and reads the complete response over any Beast stream.
    /// @tparam Stream Either `beast::tcp_stream` or `asio::ssl::stream<beast::tcp_stream>`.
    /// @param stream Connected stream.
    /// @param method HTTP verb.
    /// @param host Host header value.
    /// @param target Request target.
    /// @param headers Extra request headers.
    /// @param body Optional body.
    /// @return Status code and response body.
    template <typename Stream>
    asio::awaitable<HttpClient::Response> performRequest (Stream& stream,
                                                          std::string_view method,
                                                          const std::string& host,
                                                          const std::string& target,
                                                          HttpClient::HeaderList headers,
                                                          std::string_view body)
    {
        http::request<http::string_body> request;
        request.method (http::string_to_verb (std::string (method)));
        request.version (11);
        request.target (target);
        request.set (http::field::host, host);
        request.set (http::field::user_agent, "wgnet-maintained");
        for (const auto& [name, value] : headers)
            request.set (name, value);
        request.body() = std::string (body);
        request.prepare_payload();
        co_await http::async_write (stream, request, asio::use_awaitable);
        beast::flat_buffer buffer;
        http::response<http::string_body> response;
        co_await http::async_read (stream, buffer, response, asio::use_awaitable);
        co_return HttpClient::Response { response.result_int(), response.body() };
    }
} // namespace

HttpClient::HttpClient (asio::any_io_executor executorToUse, bool insecureTls)
    : executor (std::move (executorToUse)),
      insecure (insecureTls)
{
}

asio::awaitable<HttpClient::Response> HttpClient::execute (std::string_view method,
                                                           std::string_view urlText,
                                                           HeaderList headers,
                                                           std::string_view body)
{
    const auto parsed = boost::urls::parse_uri (urlText);

    if (! parsed.has_value())
        throw std::runtime_error ("invalid URL: " + std::string (urlText));

    const auto url = parsed.value();
    const bool tls = url.scheme() == "https";

    if ((url.scheme() != "http" && ! tls) || url.host().empty())
        throw std::runtime_error ("unsupported URL: " + std::string (urlText));

    const auto host = std::string (url.host());
    const auto port = static_cast<std::uint16_t> (url.has_port() ? url.port_number() : (tls ? 443 : 80));
    std::string target (url.encoded_path());

    if (target.empty())
        target = "/";

    if (url.has_query())
    {
        target += "?";
        target += url.encoded_query();
    }

    if (tls)
        co_return co_await executeTls (method, host, port, target, std::move (headers), body);

    co_return co_await executePlain (method, host, port, target, std::move (headers), body);
}

asio::awaitable<HttpClient::Response> HttpClient::executePlain (std::string_view method,
                                                                const std::string& host,
                                                                std::uint16_t port,
                                                                const std::string& target,
                                                                HeaderList headers,
                                                                std::string_view body)
{
    asio::ip::tcp::resolver resolver (executor);
    const auto endpoints = co_await resolver.async_resolve (host, std::to_string (port), asio::use_awaitable);
    beast::tcp_stream stream (executor);
    co_await stream.async_connect (endpoints, asio::use_awaitable);
    const auto hostHeader = port == 80 ? host : host + ":" + std::to_string (port);
    auto response = co_await performRequest (stream, method, hostHeader, target, std::move (headers), body);
    boost::system::error_code ignored;
    (void) stream.socket().shutdown (asio::ip::tcp::socket::shutdown_both, ignored);
    co_return response;
}

asio::awaitable<HttpClient::Response> HttpClient::executeTls (std::string_view method,
                                                              const std::string& host,
                                                              std::uint16_t port,
                                                              const std::string& target,
                                                              HeaderList headers,
                                                              std::string_view body)
{
    asio::ssl::context tlsContext (asio::ssl::context::tls_client);
    tlsContext.set_options (asio::ssl::context::default_workarounds | asio::ssl::context::no_sslv2
                            | asio::ssl::context::no_sslv3 | asio::ssl::context::no_tlsv1 | asio::ssl::context::no_tlsv1_1);
    asio::ssl::stream<beast::tcp_stream> stream (executor, tlsContext);

    if (insecure)
    {
        stream.set_verify_mode (asio::ssl::verify_none);
    }
    else
    {
        stream.set_verify_mode (asio::ssl::verify_peer);
        stream.set_verify_callback (asio::ssl::host_name_verification (host));
    }

    ::SSL_set_tlsext_host_name (stream.native_handle(), host.c_str());
    asio::ip::tcp::resolver resolver (executor);
    const auto endpoints = co_await resolver.async_resolve (host, std::to_string (port), asio::use_awaitable);
    co_await beast::get_lowest_layer (stream).async_connect (endpoints, asio::use_awaitable);
    co_await stream.async_handshake (asio::ssl::stream_base::client, asio::use_awaitable);
    const auto hostHeader = port == 443 ? host : host + ":" + std::to_string (port);
    auto response = co_await performRequest (stream, method, hostHeader, target, std::move (headers), body);
    boost::system::error_code ignored;
    (void) beast::get_lowest_layer (stream).socket().shutdown (asio::ip::tcp::socket::shutdown_both, ignored);
    co_return response;
}

} // namespace wgnet::net

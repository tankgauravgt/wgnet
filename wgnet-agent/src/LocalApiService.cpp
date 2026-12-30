#include "wgnet/agent/LocalApiService.hpp"

#include <stdexcept>
#include <utility>

#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/redirect_error.hpp>
#include <boost/asio/use_awaitable.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>

#include "wgnet/core/Endpoints.hpp"

namespace wgnet::agent
{

namespace asio = boost::asio;
namespace beast = boost::beast;
namespace http = beast::http;

LocalApiService::LocalApiService (asio::any_io_executor executor, const std::string& addressText, const LocalApiResponder& responderToUse)
    : acceptor (std::move (executor)),
      responder (responderToUse)
{
    const auto address = Endpoints::parse (addressText);

    if (! address.has_value())
        throw std::runtime_error ("invalid local_api address " + addressText);

    const asio::ip::tcp::endpoint endpoint (address->address(), address->port());
    acceptor.open (asio::ip::tcp::v4());
    acceptor.set_option (asio::socket_base::reuse_address (true));
    acceptor.bind (endpoint);
    acceptor.listen (asio::socket_base::max_listen_connections);
}

asio::awaitable<void> LocalApiService::run()
{
    for (;;)
    {
        boost::system::error_code error;
        auto socket = co_await acceptor.async_accept (asio::redirect_error (asio::use_awaitable, error));

        if (error)
            break;

        asio::co_spawn (acceptor.get_executor(),
                        [this, client = std::move (socket)]() mutable -> asio::awaitable<void> {
                            co_await serveClient (std::move (client));
                        },
                        asio::detached);
    }
}

asio::awaitable<void> LocalApiService::serveClient (asio::ip::tcp::socket socket)
{
    try
    {
        beast::flat_buffer buffer;
        http::request<http::string_body> request;
        co_await http::async_read (socket, buffer, request, asio::use_awaitable);
        const auto body = responder.respondToRequest (request.target());
        http::response<http::string_body> response (body.has_value() ? http::status::ok : http::status::not_found, 11);
        response.set (http::field::content_type, "application/json");
        response.keep_alive (false);
        response.body() = body.has_value() ? *body : std::string ("{\"error\":\"not found\"}");
        response.prepare_payload();
        co_await http::async_write (socket, response, asio::use_awaitable);
        boost::system::error_code ignored;
        (void) socket.shutdown (asio::ip::tcp::socket::shutdown_send, ignored);
    }
    catch (const boost::system::system_error&)
    {
    }
}

void LocalApiService::close()
{
    boost::system::error_code ignored;
    (void) acceptor.close (ignored);
}

} // namespace wgnet::agent

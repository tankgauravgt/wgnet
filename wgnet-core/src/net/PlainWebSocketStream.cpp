#include "wgnet/net/PlainWebSocketStream.hpp"

#include <boost/asio/awaitable.hpp>
#include <boost/asio/redirect_error.hpp>
#include <boost/asio/use_awaitable.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/core/buffers_to_string.hpp>
#include <boost/beast/websocket/stream_base.hpp>

namespace wgnet::net
{

namespace asio = boost::asio;
namespace beast = boost::beast;
namespace websocket = beast::websocket;

PlainWebSocketStream::PlainWebSocketStream (asio::any_io_executor executor)
    : websocket (std::move (executor))
{
}

asio::awaitable<std::unique_ptr<PlainWebSocketStream>> PlainWebSocketStream::connect (
    asio::any_io_executor executor,
    std::string host,
    std::uint16_t port,
    std::string path,
    HeaderList headers)
{
    auto stream = std::unique_ptr<PlainWebSocketStream> (new PlainWebSocketStream (executor));
    co_await stream->handshake (std::move (host), port, std::move (path), std::move (headers));
    co_return stream;
}

asio::awaitable<void> PlainWebSocketStream::handshake (std::string host,
                                                        std::uint16_t port,
                                                        std::string path,
                                                        HeaderList headers)
{
    asio::ip::tcp::resolver resolver (websocket.get_executor());
    const auto endpoints = co_await resolver.async_resolve (host, std::to_string (port), asio::use_awaitable);
    co_await beast::get_lowest_layer (websocket).async_connect (endpoints, asio::use_awaitable);
    websocket.set_option (websocket::stream_base::timeout::suggested (beast::role_type::client));
    websocket.set_option (websocket::stream_base::decorator ([headers = std::move (headers)] (websocket::request_type& request) {
        for (const auto& [name, value] : headers)
            request.insert (name, value);
    }));
    co_await websocket.async_handshake (host + ":" + std::to_string (port), path, asio::use_awaitable);
}

asio::awaitable<std::optional<std::string>> PlainWebSocketStream::readMessage()
{
    boost::system::error_code error;
    co_await websocket.async_read (readBuffer, asio::redirect_error (asio::use_awaitable, error));

    if (error)
    {
        open = false;
        co_return std::nullopt;
    }

    auto message = beast::buffers_to_string (readBuffer.data());
    readBuffer.consume (readBuffer.size());
    co_return message;
}

asio::awaitable<void> PlainWebSocketStream::writeText (std::string_view message)
{
    boost::system::error_code error;
    websocket.text (true);
    co_await websocket.async_write (asio::buffer (message.data(), message.size()), asio::redirect_error (asio::use_awaitable, error));

    if (error)
    {
        open = false;
        throw boost::system::system_error (error);
    }
}

asio::awaitable<void> PlainWebSocketStream::writeBinary (std::string_view payload)
{
    boost::system::error_code error;
    websocket.binary (true);
    co_await websocket.async_write (asio::buffer (payload.data(), payload.size()), asio::redirect_error (asio::use_awaitable, error));

    if (error)
    {
        open = false;
        throw boost::system::system_error (error);
    }
}

void PlainWebSocketStream::close()
{
    open = false;
    boost::system::error_code error;
    (void) beast::get_lowest_layer (websocket).socket().shutdown (asio::ip::tcp::socket::shutdown_both, error);
    (void) beast::get_lowest_layer (websocket).socket().close (error);
}

bool PlainWebSocketStream::isOpen() const noexcept
{
    return open;
}

} // namespace wgnet::net

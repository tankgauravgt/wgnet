#include "wgnet/net/TlsWebSocketStream.hpp"

#include <boost/asio/awaitable.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/ssl/host_name_verification.hpp>
#include <boost/asio/ssl/stream_base.hpp>
#include <boost/asio/redirect_error.hpp>
#include <boost/asio/use_awaitable.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/core/buffers_to_string.hpp>
#include <boost/beast/websocket/ssl.hpp>
#include <boost/beast/websocket/stream_base.hpp>
#include <openssl/ssl.h>

namespace wgnet::net
{

namespace asio = boost::asio;
namespace beast = boost::beast;
namespace websocket = beast::websocket;

TlsWebSocketStream::TlsWebSocketStream (asio::any_io_executor executor)
    : tlsContext (asio::ssl::context::tls_client),
      websocket (std::move (executor), tlsContext)
{
    tlsContext.set_options (asio::ssl::context::default_workarounds | asio::ssl::context::no_sslv2
                            | asio::ssl::context::no_sslv3);
}

asio::awaitable<std::unique_ptr<TlsWebSocketStream>> TlsWebSocketStream::connect (
    asio::any_io_executor executor,
    std::string host,
    std::uint16_t port,
    std::string path,
    bool insecure,
    HeaderList headers)
{
    auto stream = std::unique_ptr<TlsWebSocketStream> (new TlsWebSocketStream (executor));
    co_await stream->handshake (std::move (host), port, std::move (path), insecure, std::move (headers));
    co_return stream;
}

asio::awaitable<void> TlsWebSocketStream::handshake (std::string host,
                                                      std::uint16_t port,
                                                      std::string path,
                                                      bool insecure,
                                                      HeaderList headers)
{
    auto& tlsStream = websocket.next_layer();

    if (insecure)
    {
        tlsStream.set_verify_mode (asio::ssl::verify_none);
    }
    else
    {
        tlsStream.set_verify_mode (asio::ssl::verify_peer);
        tlsStream.set_verify_callback (asio::ssl::host_name_verification (host));
    }

    ::SSL_set_tlsext_host_name (tlsStream.native_handle(), host.c_str());
    asio::ip::tcp::resolver resolver (websocket.get_executor());
    const auto endpoints = co_await resolver.async_resolve (host, std::to_string (port), asio::use_awaitable);
    co_await beast::get_lowest_layer (websocket).async_connect (endpoints, asio::use_awaitable);
    co_await tlsStream.async_handshake (asio::ssl::stream_base::client, asio::use_awaitable);
    websocket.set_option (websocket::stream_base::timeout::suggested (beast::role_type::client));
    websocket.set_option (websocket::stream_base::decorator ([headers = std::move (headers)] (websocket::request_type& request) {
        for (const auto& [name, value] : headers)
            request.insert (name, value);
    }));
    co_await websocket.async_handshake (host + ":" + std::to_string (port), path, asio::use_awaitable);
}

asio::awaitable<std::optional<std::string>> TlsWebSocketStream::readMessage()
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

asio::awaitable<void> TlsWebSocketStream::writeText (std::string_view message)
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

asio::awaitable<void> TlsWebSocketStream::writeBinary (std::string_view payload)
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

void TlsWebSocketStream::close()
{
    open = false;
    boost::system::error_code error;
    (void) beast::get_lowest_layer (websocket).socket().shutdown (asio::ip::tcp::socket::shutdown_both, error);
    (void) beast::get_lowest_layer (websocket).socket().close (error);
}

bool TlsWebSocketStream::isOpen() const noexcept
{
    return open;
}

} // namespace wgnet::net

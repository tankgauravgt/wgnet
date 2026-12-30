#include "wgnet/relay/RelaySession.hpp"

#include <utility>

#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/redirect_error.hpp>
#include <boost/asio/use_awaitable.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/core/buffers_to_string.hpp>
#include <boost/beast/websocket/ssl.hpp>
#include <boost/beast/websocket/stream_base.hpp>

#include "wgnet/relay/RelayServer.hpp"

namespace wgnet::relay
{

namespace asio = boost::asio;
namespace beast = boost::beast;

RelaySession::RelaySession (WebSocket socketStream)
    : websocket (std::move (socketStream)),
      sessionId (Uuid::generateV7())
{
}

const Uuid& RelaySession::id() const noexcept
{
    return sessionId;
}

bool RelaySession::isOpen() const noexcept
{
    return open;
}

void RelaySession::start (RelayServer& server, Uuid nodeId)
{
    auto self = shared_from_this();
    asio::co_spawn (websocket.get_executor(),
                    [self, &server, nodeId]() -> asio::awaitable<void> { co_await self->readLoop (server, nodeId); },
                    asio::detached);
}

void RelaySession::enqueue (std::string message)
{
    if (! open)
        return;

    writeQueue.push_back (std::move (message));

    if (! writing)
    {
        writing = true;
        auto self = shared_from_this();
        asio::co_spawn (websocket.get_executor(), [self]() -> asio::awaitable<void> { co_await self->writeLoop(); },
                        asio::detached);
    }
}

void RelaySession::close()
{
    if (! open)
        return;

    open = false;
    boost::system::error_code ignored;
    (void) beast::get_lowest_layer (websocket).socket().shutdown (asio::ip::tcp::socket::shutdown_both, ignored);
    (void) beast::get_lowest_layer (websocket).socket().close (ignored);
}

asio::awaitable<void> RelaySession::readLoop (RelayServer& server, Uuid nodeId)
{
    for (;;)
    {
        boost::system::error_code error;
        co_await websocket.async_read (readBuffer, asio::redirect_error (asio::use_awaitable, error));

        if (error)
            break;

        const auto message = beast::buffers_to_string (readBuffer.data());
        readBuffer.consume (readBuffer.size());
        server.handleWebSocketMessage (shared_from_this(), nodeId, message);
    }

    open = false;
    server.detachWebSocket (nodeId, this);
}

asio::awaitable<void> RelaySession::writeLoop()
{
    while (open && ! writeQueue.empty())
    {
        boost::system::error_code error;
        websocket.binary (true);
        co_await websocket.async_write (asio::buffer (writeQueue.front()), asio::redirect_error (asio::use_awaitable, error));

        if (error)
        {
            open = false;
            writeQueue.clear();
            break;
        }

        writeQueue.pop_front();
    }

    writing = false;
}

} // namespace wgnet::relay

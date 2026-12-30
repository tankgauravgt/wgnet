#pragma once

#include <deque>
#include <memory>
#include <string>
#include <string_view>

#include <boost/asio/awaitable.hpp>
#include <boost/asio/ssl/stream.hpp>
#include <boost/beast/core/flat_buffer.hpp>
#include <boost/beast/core/tcp_stream.hpp>
#include <boost/beast/websocket/stream.hpp>

#include "wgnet/core/Uuid.hpp"

namespace wgnet::relay
{

class RelayServer;

/**
 * @brief Server-side TLS WebSocket session of one relay node.
 *
 * Reads incoming WGNP frames on a dedicated coroutine and serialises outbound frames
 * through a FIFO queue so that concurrent producers (UDP forwarder, hello replies)
 * never overlap Beast write operations.
 */
class RelaySession : public std::enable_shared_from_this<RelaySession>
{
public:
    /// @brief Beast TLS WebSocket stream type accepted by the relay.
    using WebSocket = boost::beast::websocket::stream<boost::asio::ssl::stream<boost::beast::tcp_stream>>;

    /// @brief Wraps an already upgraded WebSocket stream.
    /// @param socketStream Upgraded TLS WebSocket stream.
    explicit RelaySession (WebSocket socketStream);

    /// @brief Starts the reader coroutine bound to the owning server.
    /// @param server Relay server receiving hello/data frames and detach notifications.
    /// @param nodeId Authenticated node identifier of the session.
    void start (RelayServer& server, Uuid nodeId);

    /// @brief Returns the unique session identifier.
    /// @return Session UUIDv7.
    const Uuid& id() const noexcept;

    /// @brief Reports whether the session is still able to send.
    /// @return `true` while the WebSocket write path is healthy.
    bool isOpen() const noexcept;

    /// @brief Queues one binary frame for transmission.
    /// @param message Encoded WGNP frame.
    void enqueue (std::string message);

    /// @brief Closes the underlying TCP socket and stops further writes.
    void close();

private:
    /// @brief Reads frames until the connection fails and notifies the server on exit.
    /// @param server Owning relay server.
    /// @param nodeId Authenticated node identifier.
    /// @return Coroutine completing when the connection is closed.
    boost::asio::awaitable<void> readLoop (RelayServer& server, Uuid nodeId);

    /// @brief Drains the outbound queue one frame at a time.
    /// @return Coroutine completing when the queue is empty or a write fails.
    boost::asio::awaitable<void> writeLoop();

    WebSocket websocket;                                 ///< TLS WebSocket transport.
    Uuid sessionId;                                      ///< Session UUIDv7.
    std::deque<std::string> writeQueue;                  ///< Pending outbound frames.
    bool writing = false;                                ///< Whether a writer coroutine is active.
    bool open = true;                                    ///< Connection health flag.
    boost::beast::flat_buffer readBuffer;                ///< Reused receive buffer.
};

} // namespace wgnet::relay

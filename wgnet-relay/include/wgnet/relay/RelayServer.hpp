#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include <boost/asio/awaitable.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/ip/udp.hpp>
#include <boost/asio/signal_set.hpp>
#include <boost/asio/ssl/context.hpp>
#include <boost/asio/ssl/stream.hpp>
#include <boost/beast/core/tcp_stream.hpp>

#include "wgnet/core/Frame.hpp"
#include "wgnet/core/Uuid.hpp"
#include "wgnet/relay/HealthEndpoint.hpp"
#include "wgnet/relay/RelayConfig.hpp"
#include "wgnet/relay/RelaySession.hpp"
#include "wgnet/relay/SessionTable.hpp"
#include "wgnet/relay/StunService.hpp"
#include "wgnet/relay/TokenVerifier.hpp"

namespace wgnet::relay
{

/**
 * @brief Facade of the relay process.
 *
 * Hides Boost.Asio, Beast, OpenSSL and the session bookkeeping behind one coroutine
 * driven component: WGNP UDP forwarding, STUN, TLS WebSocket sessions, the health HTTP
 * endpoint and session reaping.
 */
class RelayServer : public std::enable_shared_from_this<RelayServer>
{
public:
    /// @brief Runs a complete relay until SIGINT/SIGTERM is received.
    /// @param config Validated relay configuration.
    /// @return Process exit code (0 on clean shutdown, 1 on startup failure).
    static int run (const RelayConfig& config);

    /// @brief Creates the TLS context and binds every listener (opens no I/O work yet).
    /// @param ioContextToUse I/O context driving all coroutines.
    /// @param configToUse Validated relay configuration.
    /// @throws boost::system::system_error When TLS material is invalid or a port cannot be bound.
    RelayServer (boost::asio::io_context& ioContextToUse, RelayConfig configToUse);

    /// @brief Closes every listener, socket and timer.
    ~RelayServer();

    RelayServer (const RelayServer&) = delete;
    RelayServer& operator= (const RelayServer&) = delete;

    /// @brief Launches all protocol coroutines and the termination signal handler.
    void start();

    /// @brief Stops all listeners and cancels the signal wait.
    void stop();

    /// @brief Handles one binary WGNP message received on a WebSocket session.
    /// @param session Session that received the message (used to refresh registrations).
    /// @param nodeId Authenticated node that sent the message.
    /// @param message Raw message bytes.
    void handleWebSocketMessage (const std::shared_ptr<RelaySession>& session, const Uuid& nodeId, std::string_view message);

    /// @brief Detaches a closed WebSocket session from the session table.
    /// @param nodeId Node owning the session.
    /// @param session Session instance being closed.
    void detachWebSocket (const Uuid& nodeId, const RelaySession* session);

    /// @brief Forwards a data frame from an authenticated source node to its destination.
    /// @param sourceId Authenticated source node.
    /// @param frame Decoded data frame.
    void forwardData (const Uuid& sourceId, const FrameView& frame);

private:
    /// @brief Receives UDP datagrams until the socket is closed.
    /// @return Coroutine completing when the socket fails or closes.
    boost::asio::awaitable<void> receiveUdp();

    /// @brief Accepts TLS connections and hands them to `authenticateWebSocket`.
    /// @return Coroutine completing when the acceptor is closed.
    boost::asio::awaitable<void> acceptWebSockets();

    /// @brief Periodically removes expired and idle sessions.
    /// @return Coroutine completing when the timer is cancelled.
    boost::asio::awaitable<void> reapLoop();

    /// @brief Performs TLS handshake, HTTP upgrade, token verification and session start.
    /// @param socket Accepted TCP socket.
    /// @return Coroutine completing when the session ends or authentication is rejected.
    boost::asio::awaitable<void> authenticateWebSocket (boost::asio::ip::tcp::socket socket);

    /// @brief Writes an HTTP rejection response on the TLS stream.
    /// @param stream TLS stream positioned after the request.
    /// @param statusCode HTTP status code.
    /// @param body Response body text.
    /// @return Coroutine completing after the response was written.
    boost::asio::awaitable<void> rejectWebSocket (boost::asio::ssl::stream<boost::beast::tcp_stream>& stream,
                                                  unsigned statusCode,
                                                  std::string_view body);

    /// @brief Dispatches one UDP datagram (`hello` or `data`).
    /// @param datagram Received bytes.
    /// @param source UDP source endpoint.
    void handleDatagram (std::span<const std::uint8_t> datagram, const boost::asio::ip::udp::endpoint& source);

    /// @brief Validates a UDP hello, registers the endpoint and replies with `helloOk`.
    /// @param frame Decoded hello frame.
    /// @param source UDP source endpoint.
    void handleUdpHello (const FrameView& frame, const boost::asio::ip::udp::endpoint& source);

    /// @brief Sends a `helloOk` frame over a WebSocket session.
    /// @param session Destination session.
    /// @param nodeId Acknowledged node identifier.
    void sendHelloOk (const std::shared_ptr<RelaySession>& session, const Uuid& nodeId);

    /// @brief Sends a UDP datagram without blocking.
    /// @param datagram Bytes to send.
    /// @param destination Destination endpoint.
    void sendUdp (std::span<const std::uint8_t> datagram, const boost::asio::ip::udp::endpoint& destination);

    boost::asio::io_context& ioContext;      ///< Shared I/O context.
    RelayConfig config;                      ///< Relay configuration.
    boost::asio::ssl::context tlsContext;    ///< Server TLS context.
    TokenVerifier tokenVerifier;             ///< Relay JWT verifier.
    SessionTable sessions;                   ///< Authenticated session registry.
    boost::asio::ip::udp::socket udpSocket;  ///< WGNP UDP socket.
    StunService stunService;                 ///< STUN responder service.
    HealthEndpoint healthEndpoint;           ///< Health HTTP service.
    boost::asio::ip::tcp::acceptor websocketAcceptor; ///< TLS WebSocket acceptor.
    boost::asio::signal_set signals;         ///< SIGINT/SIGTERM waiter.
    std::array<std::uint8_t, 65536> receiveBuffer { }; ///< Reused UDP receive buffer.
    std::array<std::uint8_t, 1024> controlBuffer { };  ///< Buffer for hello/helloOk/error frames.
};

} // namespace wgnet::relay

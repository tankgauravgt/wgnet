#include "wgnet/relay/RelayServer.hpp"

#include <chrono>
#include <csignal>
#include <stdexcept>
#include <utility>

#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/redirect_error.hpp>
#include <boost/asio/steady_timer.hpp>
#include <boost/asio/use_awaitable.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/beast/ssl.hpp>
#include <boost/beast/websocket/ssl.hpp>
#include <boost/beast/websocket/stream_base.hpp>

#include "wgnet/core/Logger.hpp"
#include "wgnet/relay/OpenSslHmacVerifier.hpp"

namespace wgnet::relay
{

namespace asio = boost::asio;
namespace beast = boost::beast;
namespace http = beast::http;
namespace websocket = beast::websocket;

namespace
{
    /// @brief Returns the current Unix time in seconds.
    /// @return Seconds since the Unix epoch.
    std::int64_t epochNow() noexcept
    {
        return std::chrono::duration_cast<std::chrono::seconds> (std::chrono::system_clock::now().time_since_epoch()).count();
    }
} // namespace

RelayServer::RelayServer (boost::asio::io_context& ioContextToUse, RelayConfig configToUse)
    : ioContext (ioContextToUse),
      config (std::move (configToUse)),
      tlsContext (asio::ssl::context::tls_server),
      tokenVerifier (std::make_shared<OpenSslHmacVerifier> (config.secret), config.id),
      udpSocket (ioContext),
      stunService (ioContext.get_executor(), config.stunEndpoint),
      healthEndpoint (ioContext.get_executor(), config.httpEndpoint),
      websocketAcceptor (ioContext),
      signals (ioContext, SIGINT, SIGTERM)
{
    tlsContext.set_options (asio::ssl::context::default_workarounds | asio::ssl::context::no_sslv2
                            | asio::ssl::context::no_sslv3 | asio::ssl::context::single_dh_use);
    tlsContext.use_certificate_chain_file (config.certificatePath);
    tlsContext.use_private_key_file (config.keyPath, asio::ssl::context::pem);
    udpSocket.open (asio::ip::udp::v4());
    udpSocket.set_option (asio::socket_base::reuse_address (true));
    udpSocket.bind (config.udpEndpoint);
    websocketAcceptor.open (asio::ip::tcp::v4());
    websocketAcceptor.set_option (asio::socket_base::reuse_address (true));
    websocketAcceptor.bind (config.tlsEndpoint);
    websocketAcceptor.listen (asio::socket_base::max_listen_connections);
}

RelayServer::~RelayServer()
{
    boost::system::error_code ignored;
    (void) udpSocket.close (ignored);
    (void) websocketAcceptor.close (ignored);
}

int RelayServer::run (const RelayConfig& config)
{
    try
    {
        const auto ioContext = std::make_shared<asio::io_context>();
        const auto server = std::make_shared<RelayServer> (*ioContext, config);
        server->start();
        ioContext->run();
        return 0;
    }
    catch (const std::exception& error)
    {
        Logger::error ("wgnet::relay::server", error.what());
        return 1;
    }
}

void RelayServer::start()
{
    Logger::info ("wgnet::relay::server",
                  "relay started id=" + config.id.toString() + " region=" + config.region
                      + " udp=" + config.udpEndpoint.address().to_string() + ":" + std::to_string (config.udpEndpoint.port())
                      + " stun=" + config.stunEndpoint.address().to_string() + ":" + std::to_string (config.stunEndpoint.port())
                      + " tls=" + config.tlsEndpoint.address().to_string() + ":" + std::to_string (config.tlsEndpoint.port()));
    const auto self = shared_from_this();
    asio::co_spawn (ioContext, [self]() -> asio::awaitable<void> { co_await self->receiveUdp(); }, asio::detached);
    asio::co_spawn (ioContext, [self]() -> asio::awaitable<void> { co_await self->acceptWebSockets(); }, asio::detached);
    asio::co_spawn (ioContext, [self]() -> asio::awaitable<void> { co_await self->reapLoop(); }, asio::detached);
    asio::co_spawn (ioContext, [self]() -> asio::awaitable<void> { co_await self->stunService.run(); }, asio::detached);
    asio::co_spawn (ioContext, [self]() -> asio::awaitable<void> { co_await self->healthEndpoint.run(); }, asio::detached);
    asio::co_spawn (ioContext,
                    [self]() -> asio::awaitable<void> {
                        co_await self->signals.async_wait (asio::use_awaitable);
                        self->stop();
                    },
                    asio::detached);
}

void RelayServer::stop()
{
    stunService.close();
    healthEndpoint.close();
    boost::system::error_code ignored;
    (void) udpSocket.close (ignored);
    (void) websocketAcceptor.close (ignored);
    signals.cancel();
}

asio::awaitable<void> RelayServer::receiveUdp()
{
    for (;;)
    {
        asio::ip::udp::endpoint source;
        boost::system::error_code error;
        const auto received = co_await udpSocket.async_receive_from (asio::buffer (receiveBuffer), source,
                                                                     asio::redirect_error (asio::use_awaitable, error));

        if (error)
            break;

        if (received > 0)
            handleDatagram (std::span<const std::uint8_t> (receiveBuffer.data(), received), source);
    }
}

asio::awaitable<void> RelayServer::acceptWebSockets()
{
    for (;;)
    {
        boost::system::error_code error;
        auto socket = co_await websocketAcceptor.async_accept (asio::redirect_error (asio::use_awaitable, error));

        if (error)
            break;

        const auto self = shared_from_this();
        asio::co_spawn (ioContext,
                        [self, client = std::move (socket)]() mutable -> asio::awaitable<void> {
                            co_await self->authenticateWebSocket (std::move (client));
                        },
                        asio::detached);
    }
}

asio::awaitable<void> RelayServer::reapLoop()
{
    asio::steady_timer timer (ioContext);

    for (;;)
    {
        timer.expires_after (std::chrono::seconds (30));
        boost::system::error_code error;
        co_await timer.async_wait (asio::redirect_error (asio::use_awaitable, error));

        if (error)
            break;

        sessions.reap (epochNow(), std::chrono::seconds (120));
    }
}

asio::awaitable<void> RelayServer::rejectWebSocket (asio::ssl::stream<beast::tcp_stream>& stream,
                                                    unsigned statusCode,
                                                    std::string_view body)
{
    http::response<http::string_body> response (static_cast<http::status> (statusCode), 11);
    response.set (http::field::content_type, "text/plain");
    response.set (http::field::connection, "close");
    response.body() = std::string (body);
    response.prepare_payload();
    boost::system::error_code error;
    co_await http::async_write (stream, response, asio::redirect_error (asio::use_awaitable, error));
}

asio::awaitable<void> RelayServer::authenticateWebSocket (asio::ip::tcp::socket socket)
{
    try
    {
        asio::ssl::stream<beast::tcp_stream> tlsStream (std::move (socket), tlsContext);
        co_await tlsStream.async_handshake (asio::ssl::stream_base::server, asio::use_awaitable);
        beast::flat_buffer buffer;
        http::request<http::string_body> request;
        co_await http::async_read (tlsStream, buffer, request, asio::use_awaitable);

        if (request.target() != "/relay")
        {
            co_await rejectWebSocket (tlsStream, 404, "not found");
            co_return;
        }

        const auto authorization = std::string (request[http::field::authorization]);
        const auto token = authorization.rfind ("Bearer ", 0) == 0 ? authorization.substr (7) : std::string();
        const auto claims = tokenVerifier.verify (token);
        const auto nodeId = claims.has_value() ? claims->nodeId() : std::nullopt;

        if (! claims.has_value() || ! nodeId.has_value())
        {
            co_await rejectWebSocket (tlsStream, 401, "unauthorized");
            co_return;
        }

        websocket::stream<asio::ssl::stream<beast::tcp_stream>> websocketStream (std::move (tlsStream));
        websocketStream.set_option (websocket::stream_base::timeout::suggested (beast::role_type::server));
        co_await websocketStream.async_accept (request, asio::use_awaitable);
        auto session = std::make_shared<RelaySession> (std::move (websocketStream));
        sessions.registerWebSocket (*claims, session);
        sendHelloOk (session, *nodeId);
        Logger::info ("wgnet::relay::server", "relay websocket accepted node=" + nodeId->toString());
        session->start (*this, *nodeId);
    }
    catch (const boost::system::system_error& error)
    {
        Logger::debug ("wgnet::relay::server", std::string ("websocket handshake failed: ") + error.what());
    }
}

void RelayServer::handleDatagram (std::span<const std::uint8_t> datagram, const asio::ip::udp::endpoint& source)
{
    const auto frame = FrameCodec::decode (datagram);

    if (! frame.has_value())
        return;

    if (frame->type == FrameType::hello)
    {
        handleUdpHello (*frame, source);
    }
    else if (frame->type == FrameType::data)
    {
        if (const auto sourceId = sessions.lookupUdp (source))
            forwardData (*sourceId, *frame);
    }
}

void RelayServer::handleUdpHello (const FrameView& frame, const asio::ip::udp::endpoint& source)
{
    const auto token = std::string_view (reinterpret_cast<const char*> (frame.payload.data()), frame.payload.size());
    const auto claims = tokenVerifier.verify (token);

    if (! claims.has_value())
    {
        const auto length = FrameCodec::encodeError (controlBuffer, "invalid relay token");

        if (length > 0)
            sendUdp (std::span<const std::uint8_t> (controlBuffer.data(), length), source);

        return;
    }

    sessions.registerUdp (*claims, source);
    const auto nodeId = claims->nodeId();

    if (nodeId.has_value())
    {
        const auto length = FrameCodec::encodeHelloOk (controlBuffer, *nodeId, config.id.toString());

        if (length > 0)
            sendUdp (std::span<const std::uint8_t> (controlBuffer.data(), length), source);
    }
}

void RelayServer::sendUdp (std::span<const std::uint8_t> datagram, const asio::ip::udp::endpoint& destination)
{
    boost::system::error_code ignored;
    (void) udpSocket.send_to (asio::buffer (datagram.data(), datagram.size()), destination, 0, ignored);
}

void RelayServer::sendHelloOk (const std::shared_ptr<RelaySession>& session, const Uuid& nodeId)
{
    std::array<std::uint8_t, 256> buffer { };
    const auto length = FrameCodec::encodeHelloOk (buffer, nodeId, config.id.toString());

    if (length > 0)
        session->enqueue (std::string (reinterpret_cast<const char*> (buffer.data()), length));
}

void RelayServer::forwardData (const Uuid& sourceId, const FrameView& frame)
{
    if (! frame.hasDst)
        return;

    const auto target = sessions.route (sourceId, frame.dst, epochNow());

    if (! target.has_value())
        return;

    std::string encoded (FrameCodec::headerLength + frame.payload.size(), '\0');
    const auto length = FrameCodec::encodeData (
        std::span<std::uint8_t> (reinterpret_cast<std::uint8_t*> (encoded.data()), encoded.size()), sourceId, frame.dst,
        frame.payload);

    if (length == 0)
        return;

    if (target->websocket != nullptr && target->websocket->isOpen())
        target->websocket->enqueue (encoded);
    else if (target->udp.has_value())
        sendUdp (std::span<const std::uint8_t> (reinterpret_cast<const std::uint8_t*> (encoded.data()), length), *target->udp);
}

void RelayServer::handleWebSocketMessage (const std::shared_ptr<RelaySession>& session,
                                         const Uuid& nodeId,
                                         std::string_view message)
{
    const auto frame = FrameCodec::decode (
        std::span<const std::uint8_t> (reinterpret_cast<const std::uint8_t*> (message.data()), message.size()));

    if (! frame.has_value())
        return;

    if (frame->type == FrameType::hello)
    {
        const auto token = std::string_view (reinterpret_cast<const char*> (frame->payload.data()), frame->payload.size());
        const auto refreshed = tokenVerifier.verify (token);

        if (! refreshed.has_value())
            return;

        sessions.registerWebSocket (*refreshed, session);

        if (const auto refreshedNode = refreshed->nodeId())
            sendHelloOk (session, *refreshedNode);
    }
    else if (frame->type == FrameType::data)
    {
        forwardData (nodeId, *frame);
    }
}

void RelayServer::detachWebSocket (const Uuid& nodeId, const RelaySession* session)
{
    sessions.detachWebSocket (nodeId, session);
}

} // namespace wgnet::relay

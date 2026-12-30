#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <boost/asio/ssl/context.hpp>
#include <boost/asio/ssl/stream.hpp>
#include <boost/beast/core/flat_buffer.hpp>
#include <boost/beast/core/tcp_stream.hpp>
#include <boost/beast/websocket/stream.hpp>

#include "wgnet/net/MessageStream.hpp"

namespace wgnet::net
{

/**
 * @brief TLS (`wss://`) Beast WebSocket client stream.
 *
 * Used for the relay WebSocket fallback and for HTTPS/WSS control-plane URLs.
 * Certificate verification can be disabled for the local self-signed relay certificate.
 */
class TlsWebSocketStream final : public MessageStream
{
public:
    /// @brief Extra HTTP headers sent with the upgrade request.
    using HeaderList = std::vector<std::pair<std::string, std::string>>;

    /// @brief Connects over TCP, performs the TLS handshake and upgrades to WebSocket.
    /// @param executor Executor driving all asynchronous operations.
    /// @param host Target host name or IPv4 address (also used for SNI and certificate verification).
    /// @param port Target TCP port.
    /// @param path Request target (for example `/relay`).
    /// @param insecure When `true`, accepts self-signed certificates without verification.
    /// @param headers Extra HTTP headers (Authorization, ...).
    /// @return The connected stream.
    /// @throws boost::system::system_error On resolution, connect, TLS or WebSocket handshake failure.
    static boost::asio::awaitable<std::unique_ptr<TlsWebSocketStream>> connect (
        boost::asio::any_io_executor executor,
        std::string host,
        std::uint16_t port,
        std::string path,
        bool insecure,
        HeaderList headers);

    /// @brief Closes the underlying TCP connection.
    void close() override;

    /// @brief Reports whether the stream is still usable.
    /// @return `true` until closed or failed.
    bool isOpen() const noexcept override;

private:
    /// @brief Creates an unconnected TLS stream bound to an executor.
    /// @param executor Executor used for socket operations.
    explicit TlsWebSocketStream (boost::asio::any_io_executor executor);

    /// @brief Resolves, connects, performs TLS and upgrades to WebSocket.
    /// @param host Target host.
    /// @param port Target port.
    /// @param path Request target.
    /// @param insecure Whether certificate verification is skipped.
    /// @param headers Extra HTTP headers.
    boost::asio::awaitable<void> handshake (std::string host,
                                            std::uint16_t port,
                                            std::string path,
                                            bool insecure,
                                            HeaderList headers);

    /// @brief Receives the next message; closes the stream on failure.
    /// @return Message payload or `std::nullopt` when closed.
    boost::asio::awaitable<std::optional<std::string>> readMessage() override;

    /// @brief Sends a text frame.
    /// @param message UTF-8 text payload.
    boost::asio::awaitable<void> writeText (std::string_view message) override;

    /// @brief Sends a binary frame.
    /// @param payload Binary payload.
    boost::asio::awaitable<void> writeBinary (std::string_view payload) override;

    boost::asio::ssl::context tlsContext; ///< Client TLS context (must outlive the stream).
    boost::beast::websocket::stream<boost::asio::ssl::stream<boost::beast::tcp_stream>> websocket; ///< Beast TLS WebSocket stream.
    boost::beast::flat_buffer readBuffer; ///< Reused receive buffer.
    bool open = true;                     ///< Connection health flag.
};

} // namespace wgnet::net

#pragma once

#include <optional>
#include <string>
#include <string_view>

#include <boost/asio/awaitable.hpp>

namespace wgnet::net
{

/**
 * @brief Abstract duplex WebSocket message channel.
 *
 * Concrete transports (plain TCP and TLS, produced by `WebSocketFactory`) implement this
 * interface so that higher-level coroutines (control stream, relay fallback) stay
 * independent of the TLS stack.
 */
class MessageStream
{
public:
    virtual ~MessageStream() = default;

    /// @brief Receives the next complete text or binary message.
    /// @return The message payload, or `std::nullopt` once the connection is closed or failed.
    virtual boost::asio::awaitable<std::optional<std::string>> readMessage() = 0;

    /// @brief Sends one text (JSON) message.
    /// @param message UTF-8 payload.
    /// @throws boost::system::system_error When the write fails; the stream is then closed.
    virtual boost::asio::awaitable<void> writeText (std::string_view message) = 0;

    /// @brief Sends one binary (WGNP) message.
    /// @param payload Binary payload.
    /// @throws boost::system::system_error When the write fails; the stream is then closed.
    virtual boost::asio::awaitable<void> writeBinary (std::string_view payload) = 0;

    /// @brief Closes the connection; pending reads and writes fail promptly.
    virtual void close() = 0;

    /// @brief Reports whether the stream is still usable.
    /// @return `true` until the connection is closed or an I/O error occurred.
    virtual bool isOpen() const noexcept = 0;
};

} // namespace wgnet::net

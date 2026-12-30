#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <boost/asio/any_io_executor.hpp>
#include <boost/asio/awaitable.hpp>

#include "wgnet/net/MessageStream.hpp"

namespace wgnet::net
{

/**
 * @brief Parsed control-plane server URL.
 */
struct ServerUrl
{
    std::string host;          ///< Host name or IPv4 literal.
    std::uint16_t port = 80;   ///< TCP port (defaults to 80 for http and 443 for https).
    bool useTls = false;       ///< `true` for https/wss endpoints.
};

/**
 * @brief Factory Method choosing the concrete `MessageStream` implementation.
 *
 * Produces a `PlainWebSocketStream` for `ws://` endpoints and a `TlsWebSocketStream`
 * for `wss://` endpoints so callers depend only on the `MessageStream` abstraction.
 */
class WebSocketFactory
{
public:
    /// @brief Extra HTTP headers sent with the upgrade request.
    using HeaderList = std::vector<std::pair<std::string, std::string>>;

    /// @brief Connects a WebSocket stream using the transport selected by @p useTls.
    /// @param executor Executor driving all asynchronous operations.
    /// @param host Target host name or IPv4 address.
    /// @param port Target TCP port.
    /// @param path Request target.
    /// @param useTls `true` selects the TLS implementation.
    /// @param insecure When `true`, certificate verification is skipped (TLS only).
    /// @param headers Extra HTTP headers.
    /// @return The connected message stream.
    /// @throws boost::system::system_error On connection or handshake failure.
    static boost::asio::awaitable<std::unique_ptr<MessageStream>> connect (boost::asio::any_io_executor executor,
                                                                           std::string host,
                                                                           std::uint16_t port,
                                                                           std::string path,
                                                                           bool useTls,
                                                                           bool insecure,
                                                                           HeaderList headers);

    /// @brief Parses an `http://` or `https://` base server URL.
    /// @param serverUrl Base URL such as `http://cp:8080`.
    /// @return The parsed host, port and TLS flag, or `std::nullopt` when the URL is invalid.
    static std::optional<ServerUrl> parseServerUrl (std::string_view serverUrl) noexcept;
};

} // namespace wgnet::net

#include "wgnet/net/WebSocketFactory.hpp"

#include <boost/url/parse.hpp>

#include "wgnet/net/PlainWebSocketStream.hpp"
#include "wgnet/net/TlsWebSocketStream.hpp"

namespace wgnet::net
{

namespace asio = boost::asio;

asio::awaitable<std::unique_ptr<MessageStream>> WebSocketFactory::connect (asio::any_io_executor executor,
                                                                           std::string host,
                                                                           std::uint16_t port,
                                                                           std::string path,
                                                                           bool useTls,
                                                                           bool insecure,
                                                                           HeaderList headers)
{
    if (useTls)
    {
        auto stream = co_await TlsWebSocketStream::connect (executor, std::move (host), port, std::move (path), insecure,
                                                            std::move (headers));
        co_return std::unique_ptr<MessageStream> (std::move (stream));
    }

    auto stream = co_await PlainWebSocketStream::connect (executor, std::move (host), port, std::move (path),
                                                          std::move (headers));
    co_return std::unique_ptr<MessageStream> (std::move (stream));
}

std::optional<ServerUrl> WebSocketFactory::parseServerUrl (std::string_view serverUrl) noexcept
{
    const auto parsed = boost::urls::parse_uri (serverUrl);

    if (! parsed.has_value())
        return std::nullopt;

    const auto url = parsed.value();
    const bool tls = url.scheme() == "https" || url.scheme() == "wss";

    if ((url.scheme() != "http" && url.scheme() != "https" && url.scheme() != "ws" && url.scheme() != "wss")
        || url.host().empty())
    {
        return std::nullopt;
    }

    ServerUrl result;
    result.host = std::string (url.host());
    result.useTls = tls;
    result.port = url.has_port() ? static_cast<std::uint16_t> (url.port_number()) : static_cast<std::uint16_t> (tls ? 443 : 80);
    return result;
}

} // namespace wgnet::net

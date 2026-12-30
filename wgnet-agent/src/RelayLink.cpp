#include "wgnet/agent/RelayLink.hpp"

#include <utility>

namespace wgnet::agent
{

RelayLink::RelayLink (RelayConfig configToUse, std::string tokenToUse)
    : relayConfig (std::move (configToUse)),
      tokenText (std::move (tokenToUse))
{
}

const RelayConfig& RelayLink::config() const noexcept
{
    return relayConfig;
}

const Uuid& RelayLink::id() const noexcept
{
    return relayConfig.id;
}

const std::string& RelayLink::token() const noexcept
{
    return tokenText;
}

void RelayLink::setToken (std::string newToken)
{
    tokenText = std::move (newToken);
}

void RelayLink::markUdpOk() noexcept
{
    udpOk = true;
    lastOk = std::chrono::steady_clock::now();
}

void RelayLink::markWsOk() noexcept
{
    lastOk = std::chrono::steady_clock::now();
}

bool RelayLink::isUdpAvailable() const noexcept
{
    return udpOk;
}

void RelayLink::expireUdpIfStale (std::chrono::seconds maxAge) noexcept
{
    if (udpOk && (! lastOk.has_value() || (std::chrono::steady_clock::now() - *lastOk) > maxAge))
        udpOk = false;
}

std::optional<boost::asio::ip::udp::endpoint> RelayLink::udpAddress() const
{
    return udpAddr;
}

void RelayLink::setUdpAddress (boost::asio::ip::udp::endpoint address)
{
    udpAddr = address;
}

std::shared_ptr<net::MessageStream> RelayLink::webSocket() const
{
    return ws;
}

void RelayLink::setWebSocket (std::shared_ptr<net::MessageStream> stream)
{
    ws = std::move (stream);
}

bool RelayLink::webSocketTaskActive() const noexcept
{
    return wsTask;
}

void RelayLink::setWebSocketTaskActive (bool active) noexcept
{
    wsTask = active;
}

void RelayLink::closeWebSocket()
{
    if (ws != nullptr)
        ws->close();
}

} // namespace wgnet::agent

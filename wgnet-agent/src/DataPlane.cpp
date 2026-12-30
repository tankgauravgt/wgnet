#include "wgnet/agent/DataPlane.hpp"

#include <algorithm>
#include <chrono>
#include <string>
#include <utility>

#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/ip/address_v4.hpp>
#include <boost/asio/redirect_error.hpp>
#include <boost/asio/use_awaitable.hpp>

#include "wgnet/agent/OutboundHandlers.hpp"
#include "wgnet/core/Endpoints.hpp"
#include "wgnet/core/Logger.hpp"
#include "wgnet/core/Stun.hpp"
#include "wgnet/net/WebSocketFactory.hpp"

namespace wgnet::agent
{

namespace asio = boost::asio;

namespace
{
    /// @brief Reinterprets a text view as bytes.
    /// @param text Text to reinterpret.
    /// @return Byte span over the same memory.
    std::span<const std::uint8_t> asBytes (std::string_view text) noexcept
    {
        return std::span<const std::uint8_t> (reinterpret_cast<const std::uint8_t*> (text.data()), text.size());
    }

    /// @brief Copies a byte span into a string.
    /// @param bytes Bytes to copy.
    /// @return The copied text.
    std::string asText (std::span<const std::uint8_t> bytes)
    {
        return std::string (reinterpret_cast<const char*> (bytes.data()), bytes.size());
    }
} // namespace

DataPlane::DataPlane (asio::any_io_executor executorToUse, Uuid nodeIdToUse, const AgentConfig& config)
    : executor (std::move (executorToUse)),
      nodeId (nodeIdToUse),
      publicPort (config.publicPort),
      wgPort (config.wgPort),
      relayModeText (config.relayMode),
      insecure (config.insecure),
      publicSocket (executor),
      relaySocket (executor)
{
    publicSocket.open (asio::ip::udp::v4());
    publicSocket.set_option (asio::socket_base::reuse_address (true));
    publicSocket.bind (Endpoints::anyEndpoint (config.publicPort));
    relaySocket.open (asio::ip::udp::v4());
    relaySocket.set_option (asio::socket_base::reuse_address (true));
    relaySocket.bind (Endpoints::anyEndpoint (config.relayPort));
    auto direct = std::make_shared<DirectShimLink>();
    auto relayUdp = std::make_shared<RelayUdpLink>();
    auto relayWebSocket = std::make_shared<RelayWebSocketLink>();
    direct->setNext (relayUdp);
    relayUdp->setNext (relayWebSocket);
    outboundChain = std::move (direct);
}

std::shared_ptr<DataPlane> DataPlane::create (asio::any_io_executor executor, Uuid nodeId, const AgentConfig& config)
{
    try
    {
        return std::shared_ptr<DataPlane> (new DataPlane (std::move (executor), nodeId, config));
    }
    catch (const boost::system::system_error& error)
    {
        Logger::error ("wgnet::agent::shim", std::string ("cannot bind UDP sockets: ") + error.what());
        return nullptr;
    }
}

void DataPlane::start()
{
    if (started)
        return;

    started = true;
    const auto self = shared_from_this();
    asio::co_spawn (executor, [self]() -> asio::awaitable<void> { co_await self->receivePublic(); }, asio::detached);
    asio::co_spawn (executor, [self]() -> asio::awaitable<void> { co_await self->receiveRelay(); }, asio::detached);
}

void DataPlane::stop()
{
    for (const auto& link : relays)
        link->closeWebSocket();

    boost::system::error_code ignored;
    (void) publicSocket.close (ignored);
    (void) relaySocket.close (ignored);
}

void DataPlane::setPeers (const std::vector<PeerConfig>& peerConfigs)
{
    peers.erase (std::remove_if (peers.begin(), peers.end(),
                                 [&peerConfigs] (const std::shared_ptr<PeerLink>& link) {
                                     return std::none_of (peerConfigs.begin(), peerConfigs.end(),
                                                          [&link] (const PeerConfig& config) { return config.nodeId == link->entry().id(); });
                                 }),
                 peers.end());

    for (const auto& config : peerConfigs)
    {
        const auto iterator = std::find_if (peers.begin(), peers.end(),
                                            [&config] (const std::shared_ptr<PeerLink>& link) { return link->entry().id() == config.nodeId; });

        if (iterator != peers.end())
        {
            (*iterator)->entry().updateConfig (config);
            continue;
        }

        auto link = std::make_shared<PeerLink> (config, executor, wgPort);
        peers.push_back (link);
        link->start (*this);
    }
}

void DataPlane::setRelays (const std::vector<RelayConfig>& relayConfigs,
                           const std::optional<Uuid>& primary,
                           const boost::container::flat_map<Uuid, std::string>& tokens)
{
    for (auto iterator = relays.begin(); iterator != relays.end();)
    {
        const auto wanted = std::any_of (relayConfigs.begin(), relayConfigs.end(),
                                         [&iterator] (const RelayConfig& config) { return config.id == (*iterator)->id(); });

        if (wanted)
        {
            ++iterator;
            continue;
        }

        (*iterator)->closeWebSocket();
        iterator = relays.erase (iterator);
    }

    for (const auto& relayConfig : relayConfigs)
    {
        const auto tokenIterator = tokens.find (relayConfig.id);
        const auto token = tokenIterator != tokens.end() ? tokenIterator->second : std::string();
        const auto iterator = std::find_if (relays.begin(), relays.end(),
                                            [&relayConfig] (const std::shared_ptr<RelayLink>& link) { return link->id() == relayConfig.id; });

        if (iterator != relays.end())
        {
            (*iterator)->setToken (token);
            continue;
        }

        relays.push_back (std::make_shared<RelayLink> (relayConfig, token));
    }

    if (primary.has_value())
        primaryRelay = primary;
    else if (! primaryRelay.has_value() && ! relays.empty())
        primaryRelay = relays.front()->id();
}

asio::awaitable<void> DataPlane::receivePublic()
{
    for (;;)
    {
        asio::ip::udp::endpoint source;
        boost::system::error_code error;
        const auto received = co_await publicSocket.async_receive_from (asio::buffer (receiveBuffer), source,
                                                                         asio::redirect_error (asio::use_awaitable, error));

        if (error)
            break;

        if (received > 0)
            handlePublicDatagram (std::span<const std::uint8_t> (receiveBuffer.data(), received), source);
    }
}

asio::awaitable<void> DataPlane::receiveRelay()
{
    for (;;)
    {
        asio::ip::udp::endpoint source;
        boost::system::error_code error;
        const auto received = co_await relaySocket.async_receive_from (asio::buffer (receiveBuffer), source,
                                                                        asio::redirect_error (asio::use_awaitable, error));

        if (error)
            break;

        if (received > 0)
            handleRelayDatagram (std::span<const std::uint8_t> (receiveBuffer.data(), received), source);
    }
}

void DataPlane::handlePublicDatagram (std::span<const std::uint8_t> datagram, const asio::ip::udp::endpoint& source)
{
    if (const auto stun = StunProbe::parseResponse (datagram))
    {
        mappedAddress = *stun;
        return;
    }

    if (FrameCodec::looksLikeFrame (datagram))
    {
        if (const auto frame = FrameCodec::decode (datagram))
            handleFrame (*frame, source, publicSocket);

        return;
    }

    const auto iterator = addressIndex.find (endpointKey (source));

    if (iterator != addressIndex.end())
        inject (iterator->second, datagram);
}

void DataPlane::handleRelayDatagram (std::span<const std::uint8_t> datagram, const asio::ip::udp::endpoint& source)
{
    if (! FrameCodec::looksLikeFrame (datagram))
        return;

    if (const auto frame = FrameCodec::decode (datagram))
        handleFrame (*frame, source, relaySocket);
}

void DataPlane::handleFrame (const FrameView& frame, const asio::ip::udp::endpoint& source, asio::ip::udp::socket& socket)
{
    switch (frame.type)
    {
        case FrameType::helloOk:
        {
            const auto relayId = Uuid::parse (asText (frame.payload));

            if (relayId.has_value())
            {
                for (const auto& link : relays)
                {
                    if (link->id() == *relayId)
                    {
                        link->markUdpOk();
                        break;
                    }
                }
            }

            break;
        }

        case FrameType::ping:
            if (frame.hasSrc)
            {
                addressIndex[endpointKey (source)] = frame.src;
                const auto length = FrameCodec::encodePong (controlBuffer, nodeId, frame.src, frame.payload);

                if (length > 0)
                {
                    boost::system::error_code ignored;
                    (void) socket.send_to (asio::buffer (controlBuffer.data(), length), source, 0, ignored);
                }
            }

            break;

        case FrameType::pong:
            if (frame.hasSrc)
            {
                for (const auto& link : peers)
                {
                    if (link->entry().id() == frame.src)
                    {
                        link->entry().markDirect (source);
                        break;
                    }
                }

                addressIndex[endpointKey (source)] = frame.src;
            }

            break;

        case FrameType::data:
            if (frame.hasSrc)
                inject (frame.src, frame.payload);

            break;

        case FrameType::error:
            Logger::warn ("wgnet::agent::shim", "relay error: " + asText (frame.payload));
            break;

        default:
            break;
    }
}

void DataPlane::inject (const Uuid& peerId, std::span<const std::uint8_t> payload)
{
    for (const auto& link : peers)
    {
        if (link->entry().id() == peerId)
        {
            link->sendToWireGuard (payload);
            break;
        }
    }
}

asio::awaitable<void> DataPlane::probePeers()
{
    for (const auto& link : peers)
    {
        auto& entry = link->entry();

        if (entry.pongOlderThan (std::chrono::seconds (15)))
            entry.clearDirect();

        for (std::size_t index = 0; index < entry.endpointCount(); ++index)
        {
            entry.beginProbe();
            const auto length = FrameCodec::encodePing (controlBuffer, nodeId, entry.id(), 0);

            if (length > 0)
            {
                boost::system::error_code ignored;
                (void) publicSocket.send_to (asio::buffer (controlBuffer.data(), length), entry.endpointAt (index), 0, ignored);
            }
        }
    }

    co_return;
}

asio::awaitable<std::optional<asio::ip::udp::endpoint>> DataPlane::stunTarget()
{
    std::optional<RelayConfig> relay;

    if (primaryRelay.has_value())
    {
        for (const auto& link : relays)
        {
            if (link->id() == *primaryRelay)
            {
                relay = link->config();
                break;
            }
        }
    }

    if (! relay.has_value() && ! relays.empty())
        relay = relays.front()->config();

    if (! relay.has_value())
        co_return std::nullopt;

    try
    {
        asio::ip::udp::resolver resolver (executor);
        const auto results = co_await resolver.async_resolve (relay->host, std::to_string (relay->stunPort), asio::use_awaitable);

        if (results.empty())
            co_return std::nullopt;

        co_return results.begin()->endpoint();
    }
    catch (const boost::system::system_error&)
    {
        co_return std::nullopt;
    }
}

asio::awaitable<void> DataPlane::sendStun()
{
    const auto target = co_await stunTarget();

    if (! target.has_value())
        co_return;

    const auto request = StunProbe::createRequest();
    boost::system::error_code ignored;
    (void) publicSocket.send_to (asio::buffer (request), *target, 0, ignored);
    co_return;
}

asio::awaitable<void> DataPlane::resolveRelayAddress (std::shared_ptr<RelayLink> link)
{
    try
    {
        asio::ip::udp::resolver resolver (executor);
        const auto results = co_await resolver.async_resolve (link->config().host, std::to_string (link->config().udpPort),
                                                              asio::use_awaitable);

        if (! results.empty())
            link->setUdpAddress (results.begin()->endpoint());
    }
    catch (const boost::system::system_error& error)
    {
        Logger::debug ("wgnet::agent::shim", std::string ("resolve relay: ") + error.what());
    }
}

asio::awaitable<void> DataPlane::maintainRelays()
{
    for (const auto& link : relays)
    {
        link->expireUdpIfStale (std::chrono::seconds (15));

        if (link->token().empty())
            continue;

        if (! link->udpAddress().has_value())
            co_await resolveRelayAddress (link);

        if (relayModeText != "tcp")
        {
            if (const auto address = link->udpAddress())
            {
                std::array<std::uint8_t, 1024> helloBuffer { };
                const auto length = FrameCodec::encodeHello (helloBuffer, nodeId, asBytes (link->token()));

                if (length > 0)
                {
                    co_await sendRelayPacket (std::string (reinterpret_cast<const char*> (helloBuffer.data()), length),
                                              *address);
                }
            }
        }

        if (link->isUdpAvailable() && link->webSocket() != nullptr)
            link->closeWebSocket();

        if (! link->isUdpAvailable() && relayModeText != "udp" && link->token().size() > 16 && ! link->webSocketTaskActive()
            && link->webSocket() == nullptr)
        {
            link->setWebSocketTaskActive (true);
            asio::co_spawn (executor,
                            [self = shared_from_this(), link]() -> asio::awaitable<void> { co_await self->runRelayWebSocket (link); },
                            asio::detached);
        }

        if (const auto stream = link->webSocket(); stream != nullptr && stream->isOpen())
        {
            std::array<std::uint8_t, 1024> helloBuffer { };
            const auto length = FrameCodec::encodeHello (helloBuffer, nodeId, asBytes (link->token()));

            if (length > 0)
            {
                try
                {
                    co_await stream->writeBinary (std::string_view (reinterpret_cast<const char*> (helloBuffer.data()), length));
                }
                catch (const boost::system::system_error&)
                {
                }
            }
        }
    }

    co_return;
}

asio::awaitable<void> DataPlane::runRelayWebSocket (std::shared_ptr<RelayLink> link)
{
    const auto relayConfig = link->config();
    std::shared_ptr<net::MessageStream> stream;

    try
    {
        net::WebSocketFactory::HeaderList headers;
        headers.emplace_back ("Authorization", "Bearer " + link->token());
        const auto path = std::string ("/relay");
        auto connected = co_await net::WebSocketFactory::connect (executor, relayConfig.host, relayConfig.tlsPort, path, true,
                                                                  insecure, std::move (headers));
        stream = std::shared_ptr<net::MessageStream> (std::move (connected));
    }
    catch (const boost::system::system_error& error)
    {
        Logger::debug ("wgnet::agent::relay_ws", std::string ("relay websocket failed: ") + error.what());
        link->setWebSocketTaskActive (false);
        co_return;
    }

    link->setWebSocket (stream);
    Logger::info ("wgnet::agent::relay_ws", "relay websocket connected");

    {
        std::array<std::uint8_t, 1024> helloBuffer { };
        const auto length = FrameCodec::encodeHello (helloBuffer, nodeId, asBytes (link->token()));

        if (length > 0)
        {
            try
            {
                co_await stream->writeBinary (std::string_view (reinterpret_cast<const char*> (helloBuffer.data()), length));
            }
            catch (const boost::system::system_error&)
            {
            }
        }
    }

    while (stream->isOpen())
    {
        const auto message = co_await stream->readMessage();

        if (! message.has_value())
            break;

        const auto frame = FrameCodec::decode (
            std::span<const std::uint8_t> (reinterpret_cast<const std::uint8_t*> (message->data()), message->size()));

        if (! frame.has_value())
            continue;

        if (frame->type == FrameType::data)
        {
            if (frame->hasSrc)
                inject (frame->src, frame->payload);
        }
        else if (frame->type == FrameType::helloOk)
        {
            link->markWsOk();
        }
    }

    link->setWebSocket (nullptr);
    link->setWebSocketTaskActive (false);
}

std::vector<std::string> DataPlane::endpoints() const
{
    const auto local = Endpoints::localPrivate (publicPort);

    if (! local.empty())
        return local;

    if (mappedAddress.has_value())
        return { Endpoints::format (*mappedAddress) };

    return { };
}

std::vector<PeerSnapshot> DataPlane::snapshots() const
{
    std::vector<PeerSnapshot> result;
    result.reserve (peers.size());

    for (const auto& link : peers)
    {
        const auto& entry = link->entry();
        PeerSnapshot snapshot;
        snapshot.nodeId = entry.id();
        snapshot.direct = entry.isDirectFresh();
        snapshot.rttMs = entry.rttMs();

        if (snapshot.direct)
        {
            if (const auto destination = entry.directDestination())
                snapshot.endpoint = Endpoints::format (*destination);
        }

        result.push_back (std::move (snapshot));
    }

    return result;
}

const PeerEntry* DataPlane::peerEntry (const Uuid& peerId) const noexcept
{
    for (const auto& link : peers)
    {
        if (link->entry().id() == peerId)
            return &link->entry();
    }

    return nullptr;
}

const std::vector<std::shared_ptr<PeerLink>>& DataPlane::peerLinks() const noexcept
{
    return peers;
}

const Uuid& DataPlane::id() const noexcept
{
    return nodeId;
}

std::string_view DataPlane::relayMode() const noexcept
{
    return relayModeText;
}

std::optional<std::uint16_t> DataPlane::localPort (const Uuid& peerId) const
{
    for (const auto& link : peers)
    {
        if (link->entry().id() == peerId)
            return link->loopbackPort();
    }

    return std::nullopt;
}

bool DataPlane::sendPublicPacket (std::span<const std::uint8_t> packet, const asio::ip::udp::endpoint& destination)
{
    boost::system::error_code error;
    const auto sent = publicSocket.send_to (asio::buffer (packet.data(), packet.size()), destination, 0, error);
    return ! error && sent == packet.size();
}

asio::awaitable<void> DataPlane::sendRelayPacket (std::string encodedFrame, const asio::ip::udp::endpoint& destination)
{
    try
    {
        (void) co_await relaySocket.async_send_to (asio::buffer (encodedFrame.data(), encodedFrame.size()), destination,
                                                   asio::use_awaitable);
    }
    catch (const boost::system::system_error& error)
    {
        Logger::debug ("wgnet::agent::shim", std::string ("relay send failed: ") + error.what());
    }
}

std::shared_ptr<RelayLink> DataPlane::relayForPeer (const PeerEntry& peer) const
{
    const auto peerRelayId = Uuid::parse (peer.config().relayId);

    if (peerRelayId.has_value())
    {
        for (const auto& link : relays)
        {
            if (link->id() == *peerRelayId && (link->isUdpAvailable() || link->webSocket() != nullptr))
                return link;
        }
    }

    if (primaryRelay.has_value())
    {
        for (const auto& link : relays)
        {
            if (link->id() == *primaryRelay)
                return link;
        }
    }

    return relays.empty() ? nullptr : relays.front();
}

std::string DataPlane::encodeDataFrame (const Uuid& destination, std::span<const std::uint8_t> payload) const
{
    std::string encoded (FrameCodec::headerLength + payload.size(), '\0');
    const auto length = FrameCodec::encodeData (
        std::span<std::uint8_t> (reinterpret_cast<std::uint8_t*> (encoded.data()), encoded.size()), nodeId, destination, payload);

    if (length < encoded.size())
        encoded.resize (length);

    return encoded;
}

asio::awaitable<void> DataPlane::forwardFromPeer (std::shared_ptr<PeerLink> link, std::span<const std::uint8_t> packet)
{
    co_await outboundChain->forward (*this, link->entry(), packet);
}

std::uint64_t DataPlane::endpointKey (const asio::ip::udp::endpoint& endpoint) noexcept
{
    return (static_cast<std::uint64_t> (endpoint.address().to_v4().to_uint()) << 16)
           | static_cast<std::uint64_t> (endpoint.port());
}

} // namespace wgnet::agent

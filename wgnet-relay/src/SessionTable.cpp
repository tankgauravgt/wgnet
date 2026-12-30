#include "wgnet/relay/SessionTable.hpp"

namespace wgnet::relay
{

bool SessionRecord::isActive (std::int64_t now) const noexcept
{
    return now <= expiresAt;
}

bool SessionRecord::isExpired (std::int64_t now, std::chrono::seconds idleTimeout) const noexcept
{
    if (now > expiresAt)
        return true;

    return ! websocket && (std::chrono::steady_clock::now() - lastSeen) > idleTimeout;
}

std::uint64_t SessionTable::endpointKey (const boost::asio::ip::udp::endpoint& endpoint) noexcept
{
    return (static_cast<std::uint64_t> (endpoint.address().to_v4().to_uint()) << 16)
           | static_cast<std::uint64_t> (endpoint.port());
}

SessionRecord& SessionTable::recordFor (const Uuid& nodeId, const Uuid& tenantId, const Uuid& relayId)
{
    auto iterator = records.find (nodeId);

    if (iterator == records.end())
        iterator = records.emplace (nodeId, SessionRecord { }).first;

    iterator->second.tenantId = tenantId;
    iterator->second.relayId = relayId;
    return iterator->second;
}

void SessionTable::registerUdp (const Claims& claims, const boost::asio::ip::udp::endpoint& source)
{
    const auto nodeId = claims.nodeId();
    const auto tenantId = claims.tenantId();
    const auto relayId = claims.relayId();

    if (! nodeId.has_value() || ! tenantId.has_value() || ! relayId.has_value())
        return;

    auto& record = recordFor (*nodeId, *tenantId, *relayId);

    if (record.udp.has_value() && *record.udp != source)
        udpIndex.erase (endpointKey (*record.udp));

    record.udp = source;
    record.expiresAt = claims.expiresAt;
    record.lastSeen = std::chrono::steady_clock::now();
    udpIndex[endpointKey (source)] = *nodeId;
}

void SessionTable::registerWebSocket (const Claims& claims, const std::shared_ptr<RelaySession>& session)
{
    const auto nodeId = claims.nodeId();
    const auto tenantId = claims.tenantId();
    const auto relayId = claims.relayId();

    if (! nodeId.has_value() || ! tenantId.has_value() || ! relayId.has_value())
        return;

    auto& record = recordFor (*nodeId, *tenantId, *relayId);
    record.websocket = session;
    record.expiresAt = claims.expiresAt;
    record.lastSeen = std::chrono::steady_clock::now();
}

void SessionTable::detachWebSocket (const Uuid& nodeId, const RelaySession* session)
{
    const auto iterator = records.find (nodeId);

    if (iterator != records.end() && iterator->second.websocket.get() == session)
        iterator->second.websocket.reset();
}

std::optional<Uuid> SessionTable::lookupUdp (const boost::asio::ip::udp::endpoint& source) const
{
    const auto iterator = udpIndex.find (endpointKey (source));

    if (iterator == udpIndex.end())
        return std::nullopt;

    return iterator->second;
}

std::optional<RouteTarget> SessionTable::route (const Uuid& sourceId,
                                                const Uuid& destinationId,
                                                std::int64_t now) const
{
    const auto source = records.find (sourceId);
    const auto destination = records.find (destinationId);

    if (source == records.end() || destination == records.end())
        return std::nullopt;

    if (! source->second.isActive (now) || ! destination->second.isActive (now))
        return std::nullopt;

    if (source->second.tenantId != destination->second.tenantId)
        return std::nullopt;

    RouteTarget target;
    target.websocket = destination->second.websocket;
    target.udp = destination->second.udp;
    return target;
}

void SessionTable::reap (std::int64_t now, std::chrono::seconds idleTimeout)
{
    for (auto iterator = records.begin(); iterator != records.end();)
    {
        if (iterator->second.isExpired (now, idleTimeout))
        {
            if (iterator->second.udp.has_value())
                udpIndex.erase (endpointKey (*iterator->second.udp));

            iterator = records.erase (iterator);
        }
        else
        {
            ++iterator;
        }
    }
}

} // namespace wgnet::relay

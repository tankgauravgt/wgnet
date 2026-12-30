#include "wgnet/agent/PeerEntry.hpp"

#include <utility>

#include "wgnet/core/Endpoints.hpp"

namespace wgnet::agent
{

PeerEntry::PeerEntry (PeerConfig configToUse)
    : peerConfig (std::move (configToUse)),
      pathContext (peerConfig.privateEndpoint().has_value())
{
    parseEndpoints();
}

void PeerEntry::parseEndpoints()
{
    endpoints.clear();
    privateHostName.clear();

    for (const auto& text : peerConfig.endpoints)
    {
        const auto parsed = Endpoints::parse (text);

        if (! parsed.has_value() || endpoints.size() >= maximumEndpoints)
            continue;

        endpoints.push_back (*parsed);

        if (privateHostName.empty() && Endpoints::isPrivate (parsed->address()))
            privateHostName = parsed->address().to_string();
    }
}

void PeerEntry::updateConfig (PeerConfig newConfig)
{
    peerConfig = std::move (newConfig);
    parseEndpoints();
}

const Uuid& PeerEntry::id() const noexcept
{
    return peerConfig.nodeId;
}

const PeerConfig& PeerEntry::config() const noexcept
{
    return peerConfig;
}

std::size_t PeerEntry::endpointCount() const noexcept
{
    return endpoints.size();
}

const boost::asio::ip::udp::endpoint& PeerEntry::endpointAt (std::size_t index) const noexcept
{
    return endpoints[index];
}

std::string_view PeerEntry::privateHost() const noexcept
{
    return privateHostName;
}

PeerPathContext& PeerEntry::path() noexcept
{
    return pathContext;
}

const PeerPathContext& PeerEntry::path() const noexcept
{
    return pathContext;
}

bool PeerEntry::isDirectFresh() const noexcept
{
    return direct && lastPong.has_value() && (std::chrono::steady_clock::now() - *lastPong) < std::chrono::seconds (15);
}

std::optional<boost::asio::ip::udp::endpoint> PeerEntry::directDestination() const noexcept
{
    return directDst;
}

void PeerEntry::markDirect (const boost::asio::ip::udp::endpoint& destination)
{
    direct = true;
    directDst = destination;
    lastPong = std::chrono::steady_clock::now();

    if (probeStarted.has_value())
    {
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds> (
                                 std::chrono::steady_clock::now() - *probeStarted)
                                 .count();
        rtt = static_cast<std::uint32_t> (elapsed < 0 ? 0 : elapsed);
    }
}

void PeerEntry::clearDirect() noexcept
{
    direct = false;
}

bool PeerEntry::pongOlderThan (std::chrono::seconds age) const noexcept
{
    return ! lastPong.has_value() || (std::chrono::steady_clock::now() - *lastPong) > age;
}

void PeerEntry::beginProbe() noexcept
{
    probeStarted = std::chrono::steady_clock::now();
}

std::uint32_t PeerEntry::rttMs() const noexcept
{
    return rtt;
}

} // namespace wgnet::agent

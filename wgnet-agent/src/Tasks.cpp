#include "wgnet/agent/Tasks.hpp"

#include <chrono>
#include <ctime>
#include <string>
#include <utility>

#include "wgnet/core/Logger.hpp"

namespace wgnet::agent
{

namespace
{
    /// @brief Formats Unix seconds as a UTC RFC 3339 timestamp.
    /// @param seconds Seconds since the Unix epoch.
    /// @return The formatted timestamp (`YYYY-MM-DDTHH:MM:SSZ`).
    std::string formatUtc (std::int64_t seconds)
    {
        const auto time = static_cast<std::time_t> (seconds);
        std::tm utc { };
        ::gmtime_r (&time, &utc);
        char buffer[32] { };
        std::strftime (buffer, sizeof (buffer), "%Y-%m-%dT%H:%M:%SZ", &utc);
        return buffer;
    }
} // namespace

ProbeTask::ProbeTask (boost::asio::any_io_executor executor, DataPlane& plane)
    : PeriodicTask (std::move (executor), std::chrono::milliseconds (5000)),
      dataPlane (plane)
{
}

boost::asio::awaitable<void> ProbeTask::tick()
{
    ++tickCount;
    co_await dataPlane.probePeers();

    if (tickCount == 1 || tickCount % 12 == 0)
        co_await dataPlane.sendStun();
}

RelayMaintenanceTask::RelayMaintenanceTask (boost::asio::any_io_executor executor,
                                            DataPlane& plane,
                                            ControlPlaneClient& client,
                                            std::string token,
                                            TokensHandler tokensHandler)
    : PeriodicTask (std::move (executor), std::chrono::milliseconds (5000)),
      dataPlane (plane),
      controlPlane (client),
      nodeToken (std::move (token)),
      onTokens (std::move (tokensHandler))
{
}

boost::asio::awaitable<void> RelayMaintenanceTask::tick()
{
    ++tickCount;
    co_await dataPlane.maintainRelays();

    if (tickCount == 1 || tickCount % 120 == 0)
    {
        try
        {
            boost::container::flat_map<std::string, std::string> tokens;
            co_await controlPlane.relayTokens (nodeToken, tokens);
            onTokens (std::move (tokens));
        }
        catch (const std::exception& error)
        {
            Logger::warn ("wgnet::agent::token_refresher", std::string ("relay tokens: ") + error.what());
        }
    }
}

StatusTask::StatusTask (boost::asio::any_io_executor executor,
                        DataPlane& plane,
                        WireGuardDriver& driver,
                        StatusBroadcaster& broadcaster,
                        VersionProvider provider,
                        WireGuardApplier applier)
    : PeriodicTask (std::move (executor), std::chrono::milliseconds (5000)),
      dataPlane (plane),
      wireGuard (driver),
      statusBroadcaster (broadcaster),
      versionProvider (std::move (provider)),
      wireGuardApplier (std::move (applier))
{
}

boost::asio::awaitable<void> StatusTask::tick()
{
    const auto statistics = wireGuard.stats();
    bool changed = false;

    for (const auto& link : dataPlane.peerLinks())
    {
        auto& entry = link->entry();
        const auto statIterator = statistics.find (entry.config().publicKey);

        if (statIterator == statistics.end())
            continue;

        const auto shimMode = entry.isDirectFresh() ? std::string_view ("direct") : std::string_view ("relay");

        if (entry.path().observe (entry, statIterator->second, shimMode))
            changed = true;
    }

    if (changed)
    {
        try
        {
            wireGuardApplier();
            Logger::info ("wgnet::agent::agent", "peer path updated");
        }
        catch (const std::exception& error)
        {
            Logger::warn ("wgnet::agent::agent", std::string ("fast path reconcile: ") + error.what());
        }
    }

    StatusReport report;
    report.version = versionProvider();
    report.endpoints = dataPlane.endpoints();

    for (const auto& snapshot : dataPlane.snapshots())
    {
        if (snapshot.direct)
        {
            report.directPeers.push_back (snapshot.nodeId);

            if (snapshot.rttMs > 0)
                report.rtt[snapshot.nodeId.toString()] = snapshot.rttMs;
        }
        else
        {
            report.relayPeers.push_back (snapshot.nodeId);
        }
    }

    report.relayActive = ! report.relayPeers.empty();
    std::int64_t lastHandshake = 0;

    for (const auto& [publicKey, stat] : statistics)
    {
        (void) publicKey;

        if (stat.handshake > lastHandshake)
            lastHandshake = stat.handshake;
    }

    if (lastHandshake > 0)
        report.lastHandshake = formatUtc (lastHandshake);

    statusBroadcaster.publish (report);
    co_return;
}

} // namespace wgnet::agent

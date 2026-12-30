#include "wgnet/agent/AgentRuntime.hpp"

#include <algorithm>
#include <csignal>
#include <exception>
#include <stdexcept>
#include <utility>

#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/signal_set.hpp>
#include <boost/asio/use_awaitable.hpp>
#include <boost/json/array.hpp>
#include <boost/json/object.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/serialize.hpp>
#include <boost/json/value.hpp>

#include "wgnet/agent/KernelWireGuard.hpp"
#include "wgnet/agent/NftablesFirewall.hpp"
#include "wgnet/agent/Tasks.hpp"
#include "wgnet/core/Crypto.hpp"
#include "wgnet/core/Endpoints.hpp"
#include "wgnet/core/Logger.hpp"

namespace wgnet::agent
{

namespace asio = boost::asio;

AgentRuntime::AgentRuntime (std::shared_ptr<boost::asio::io_context> ioContextToUse,
                            AgentConfig configToUse,
                            StateStore storeToUse,
                            AgentState stateToUse)
    : ioContext (std::move (ioContextToUse)),
      config (std::move (configToUse)),
      store (std::move (storeToUse)),
      state (std::move (stateToUse))
{
}

AgentRuntime::~AgentRuntime()
{
    shutdown();
}

int AgentRuntime::run (const std::filesystem::path& configPath)
{
    try
    {
        auto config = AgentConfig::load (configPath);

        if (config.server.empty())
            throw std::runtime_error ("server is required in agent config");

        StateStore store (config.stateDir);
        auto state = store.load();

        if (state.server.empty())
            state.server = config.server;

        if (state.privateKey.empty())
        {
            const auto keys = X25519KeyPair::generate();
            state.privateKey = keys.first;
            state.publicKey = keys.second;
            store.save (state);
        }

        auto ioContext = std::make_shared<asio::io_context>();
        std::shared_ptr<AgentRuntime> runtime (new AgentRuntime (ioContext, std::move (config), std::move (store), std::move (state)));
        asio::co_spawn (*ioContext, runtime->start(), [runtime] (std::exception_ptr error) {
            if (! error)
                return;

            try
            {
                std::rethrow_exception (error);
            }
            catch (const std::exception& exception)
            {
                runtime->failed.store (true);
                Logger::error ("wgnet::agent::agent", exception.what());
            }

            runtime->shutdown();
        });
        ioContext->run();
        const auto exitCode = runtime->failed.load() ? 1 : 0;
        runtime.reset();
        return exitCode;
    }
    catch (const std::exception& error)
    {
        Logger::error ("wgnet::agent::main", error.what());
        return 1;
    }
}

void AgentRuntime::requestStop()
{
    shutdown();
}

void AgentRuntime::shutdown()
{
    if (controlStream != nullptr)
        controlStream->stop();

    if (dataPlane != nullptr)
        dataPlane->stop();

    if (localApi != nullptr)
        localApi->close();

    if (ioContext != nullptr)
        ioContext->stop();
}

std::optional<Uuid> AgentRuntime::primaryRelayId() const
{
    if (currentConfig.has_value() && currentConfig->primaryRelay.has_value())
        return currentConfig->primaryRelay->id;

    return std::nullopt;
}

asio::awaitable<void> AgentRuntime::start()
{
    controlPlane = std::make_shared<ControlPlaneClient> (ioContext->get_executor(), config.server, config.insecure);
    NodeConfig initial;

    if (state.token.empty() || ! state.nodeId.has_value())
    {
        EnrollResult enrolled;
        co_await controlPlane->enroll (config, state.publicKey, enrolled);
        state.nodeId = enrolled.nodeId;
        state.token = enrolled.token;
        state.overlayIp = enrolled.overlayIp;
        state.server = config.server;
        store.save (state);
        Logger::info ("wgnet::agent::agent", "node enrolled node=" + enrolled.nodeId.toString() + " overlay=" + enrolled.overlayIp);
        initial = enrolled.config;
    }
    else
    {
        co_await controlPlane->fetchConfig (state.token, initial);
    }

    dataPlane = DataPlane::create (ioContext->get_executor(), *state.nodeId, config);

    if (dataPlane == nullptr)
        throw std::runtime_error ("cannot bind data plane sockets");

    wireGuard = std::make_unique<KernelWireGuard> (config.interfaceName, config.stateDir, config.wgPort, config.mtu);
    firewall = std::make_unique<NftablesFirewall> (config.interfaceName);
    statusCache = std::make_shared<StatusCache>();
    controlStream = std::make_shared<ControlStream> (
        ioContext->get_executor(), config.server, state.token, config.insecure, [this] (NodeConfig updated) {
            asio::co_spawn (*ioContext, applyConfig (std::move (updated)), [this] (std::exception_ptr error) {
                if (! error)
                    return;

                try
                {
                    std::rethrow_exception (error);
                }
                catch (const std::exception& exception)
                {
                    Logger::warn ("wgnet::agent::agent", std::string ("apply config: ") + exception.what());
                }
            });
        });
    broadcaster.addObserver (statusCache);
    broadcaster.addObserver (controlStream);
    co_await applyConfig (initial);
    localApi = std::make_shared<LocalApiService> (ioContext->get_executor(), config.localApi, *this);
    asio::co_spawn (*ioContext, localApi->run(), asio::detached);
    dataPlane->start();
    tasks.push_back (std::make_shared<ProbeTask> (ioContext->get_executor(), *dataPlane));
    tasks.push_back (std::make_shared<RelayMaintenanceTask> (
        ioContext->get_executor(), *dataPlane, *controlPlane, state.token,
        [this] (boost::container::flat_map<std::string, std::string> tokens) { updateRelayTokens (tokens); }));
    tasks.push_back (std::make_shared<StatusTask> (
        ioContext->get_executor(), *dataPlane, *wireGuard, broadcaster,
        [this]() -> std::string { return currentConfig.has_value() ? currentConfig->version : std::string(); },
        [this]() { applyWireGuard(); }));

    for (const auto& task : tasks)
        asio::co_spawn (*ioContext, task->run(), asio::detached);

    asio::co_spawn (*ioContext, controlStream->run(), asio::detached);
    auto signals = std::make_shared<asio::signal_set> (*ioContext, SIGINT, SIGTERM);
    asio::co_spawn (*ioContext,
                    [this, signals]() -> asio::awaitable<void> {
                        co_await signals->async_wait (asio::use_awaitable);
                        shutdown();
                    },
                    asio::detached);
    started = std::chrono::steady_clock::now();
    Logger::info ("wgnet::agent::agent", "wgnet agent started interface=" + config.interfaceName);
    co_return;
}

asio::awaitable<void> AgentRuntime::applyConfig (NodeConfig updated)
{
    state.overlayIp = updated.overlayIp;
    store.save (state);
    currentConfig = updated;
    dataPlane->setPeers (updated.peers);
    dataPlane->setRelays (updated.relays, primaryRelayId(), relayTokens);
    applyWireGuard();

    try
    {
        firewall->apply (updated.ingress, updated.defaultAction);
    }
    catch (const std::exception& error)
    {
        Logger::warn ("wgnet::agent::agent", std::string ("nftables: ") + error.what());
    }

    co_await dataPlane->maintainRelays();
    Logger::info ("wgnet::agent::agent", "config applied version=" + updated.version + " peers=" + std::to_string (updated.peers.size()));
    co_return;
}

void AgentRuntime::applyWireGuard()
{
    if (! currentConfig.has_value() || wireGuard == nullptr || dataPlane == nullptr)
        return;

    std::vector<WgPeer> wgPeers;
    wgPeers.reserve (currentConfig->peers.size());

    for (const auto& peer : currentConfig->peers)
    {
        std::string endpoint;
        const auto privateEndpoint = peer.privateEndpoint();
        const auto* entry = dataPlane->peerEntry (peer.nodeId);
        const bool fastPath = entry == nullptr || entry->path().isFastPath();

        if (privateEndpoint.has_value() && fastPath)
        {
            const auto parsed = Endpoints::parse (*privateEndpoint);

            if (! parsed.has_value())
                continue;

            endpoint = parsed->address().to_string() + ":" + std::to_string (config.wgPort);
        }
        else
        {
            const auto port = dataPlane->localPort (peer.nodeId);

            if (! port.has_value())
                continue;

            endpoint = "127.0.0.1:" + std::to_string (*port);
        }

        wgPeers.push_back (WgPeer { peer.publicKey, endpoint, peer.firstAllowedIp(),
                                    static_cast<std::uint16_t> (std::max<std::uint16_t> (peer.persistentKeepalive, 25)) });
    }

    wireGuard->apply (state.overlayIp, state.privateKey, wgPeers);
}

void AgentRuntime::updateRelayTokens (const boost::container::flat_map<std::string, std::string>& tokens)
{
    relayTokens.clear();

    for (const auto& [idText, token] : tokens)
    {
        if (const auto id = Uuid::parse (idText))
            relayTokens[*id] = token;
    }

    if (currentConfig.has_value() && dataPlane != nullptr)
    {
        dataPlane->setRelays (currentConfig->relays, primaryRelayId(), relayTokens);
        asio::co_spawn (*ioContext, dataPlane->maintainRelays(), asio::detached);
    }
}

std::string AgentRuntime::buildLocalPeersJson() const
{
    boost::json::array peers;

    if (dataPlane != nullptr)
    {
        for (const auto& snapshot : dataPlane->snapshots())
        {
            boost::json::object entry;
            entry["node_id"] = snapshot.nodeId.toString();
            entry["mode"] = snapshot.direct ? "direct" : "relay";
            entry["endpoint"] = snapshot.endpoint.has_value() ? boost::json::value (*snapshot.endpoint) : boost::json::value (nullptr);
            entry["rtt_ms"] = snapshot.rttMs;
            peers.push_back (std::move (entry));
        }
    }

    return boost::json::serialize (peers);
}

std::optional<std::string> AgentRuntime::respondToRequest (std::string_view path) const
{
    if (path == "/peers")
        return buildLocalPeersJson();

    if (path != "/status")
        return std::nullopt;

    boost::json::object status;
    status["node_id"] = state.nodeId.has_value() ? boost::json::value (state.nodeId->toString()) : boost::json::value (nullptr);
    status["overlay_ip"] = state.overlayIp;
    status["server"] = config.server;
    status["uptime_seconds"] = std::chrono::duration_cast<std::chrono::seconds> (std::chrono::steady_clock::now() - started).count();
    status["peers"] = boost::json::parse (buildLocalPeersJson());
    return boost::json::serialize (status);
}

} // namespace wgnet::agent

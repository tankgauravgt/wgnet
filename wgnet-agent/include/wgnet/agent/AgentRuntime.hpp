#pragma once

#include <atomic>
#include <chrono>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include <boost/asio/awaitable.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/container/flat_map.hpp>

#include "wgnet/agent/AgentConfig.hpp"
#include "wgnet/agent/AgentState.hpp"
#include "wgnet/agent/ControlPlaneClient.hpp"
#include "wgnet/agent/ControlStream.hpp"
#include "wgnet/agent/DataPlane.hpp"
#include "wgnet/agent/FirewallDriver.hpp"
#include "wgnet/agent/LocalApiResponder.hpp"
#include "wgnet/agent/LocalApiService.hpp"
#include "wgnet/agent/PeriodicTask.hpp"
#include "wgnet/agent/StatusBroadcaster.hpp"
#include "wgnet/agent/StatusCache.hpp"
#include "wgnet/agent/WireGuardDriver.hpp"

namespace wgnet::agent
{

/**
 * @brief Mediator and Facade of the node agent.
 *
 * Coordinates enrollment, configuration application, the data plane, the kernel
 * WireGuard and nftables adapters, the control-plane stream, the periodic tasks and
 * the loopback status API. All collaborators talk through this mediator instead of
 * referencing each other; the whole runtime runs on one Boost.Asio I/O thread.
 */
class AgentRuntime final : public LocalApiResponder,
                           public std::enable_shared_from_this<AgentRuntime>
{
public:
    /// @brief Loads the configuration/state, runs the agent and returns the exit code.
    /// @param configPath Path to `agent.yaml`.
    /// @return Process exit code (0 on clean termination, 1 on startup failure).
    static int run (const std::filesystem::path& configPath);

    /// @brief Stops the I/O context and releases all collaborators.
    ~AgentRuntime() override;

    AgentRuntime (const AgentRuntime&) = delete;
    AgentRuntime& operator= (const AgentRuntime&) = delete;

    /// @brief Responds to `/status` and `/peers` requests of the local API.
    /// @param path Request target.
    /// @return JSON body, or `std::nullopt` for unknown paths.
    std::optional<std::string> respondToRequest (std::string_view path) const override;

    /// @brief Requests a clean shutdown of the runtime.
    void requestStop();

private:
    /// @brief Creates the runtime bound to an I/O context.
    /// @param ioContextToUse I/O context driving all coroutines.
    /// @param configToUse Agent configuration.
    /// @param storeToUse State persistence caretaker.
    /// @param stateToUse Previously persisted state.
    AgentRuntime (std::shared_ptr<boost::asio::io_context> ioContextToUse,
                  AgentConfig configToUse,
                  StateStore storeToUse,
                  AgentState stateToUse);

    /// @brief Enrolls or restores the node, applies the initial config and starts all tasks.
    /// @return Coroutine completing after startup.
    boost::asio::awaitable<void> start();

    /// @brief Applies a full configuration pushed by the control plane.
    /// @param updated New configuration.
    /// @return Coroutine completing after all subsystems were updated.
    boost::asio::awaitable<void> applyConfig (NodeConfig updated);

    /// @brief Reprograms the kernel WireGuard interface from the current configuration.
    /// @throws std::runtime_error When a command fails.
    void applyWireGuard();

    /// @brief Replaces the relay token cache and updates relay links.
    /// @param tokens Relay JWTs indexed by relay identifier text.
    void updateRelayTokens (const boost::container::flat_map<std::string, std::string>& tokens);

    /// @brief Returns the identifier of the primary relay, when configured.
    /// @return Primary relay identifier or `std::nullopt`.
    std::optional<Uuid> primaryRelayId() const;

    /// @brief Serialises the local peer list for the local API.
    /// @return JSON array text.
    std::string buildLocalPeersJson() const;

    /// @brief Stops timers, streams and the I/O context.
    void shutdown();

    std::shared_ptr<boost::asio::io_context> ioContext; ///< Shared I/O context.
    AgentConfig config;                                 ///< Agent configuration.
    StateStore store;                                   ///< State persistence caretaker.
    AgentState state;                                   ///< Current state memento.
    std::shared_ptr<ControlPlaneClient> controlPlane;   ///< Control-plane HTTP facade.
    std::shared_ptr<DataPlane> dataPlane;               ///< Userspace data plane.
    std::unique_ptr<WireGuardDriver> wireGuard;         ///< Kernel WireGuard adapter.
    std::unique_ptr<FirewallDriver> firewall;           ///< nftables adapter.
    StatusBroadcaster broadcaster;                      ///< Status observer subject.
    std::shared_ptr<StatusCache> statusCache;           ///< Status cache observer.
    std::shared_ptr<ControlStream> controlStream;       ///< Control-plane stream observer/client.
    std::shared_ptr<LocalApiService> localApi;          ///< Loopback status HTTP server.
    std::optional<NodeConfig> currentConfig;            ///< Applied configuration.
    boost::container::flat_map<Uuid, std::string> relayTokens; ///< Relay JWTs indexed by relay id.
    std::vector<std::shared_ptr<PeriodicTask>> tasks;   ///< Periodic probe/relay/status tasks.
    std::atomic<bool> failed { false };                 ///< Startup failure flag.
    std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now(); ///< Start time.
};

} // namespace wgnet::agent

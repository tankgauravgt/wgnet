#pragma once

#include <functional>
#include <string>
#include <utility>

#include <boost/container/flat_map.hpp>

#include "wgnet/agent/ControlPlaneClient.hpp"
#include "wgnet/agent/DataPlane.hpp"
#include "wgnet/agent/PeriodicTask.hpp"
#include "wgnet/agent/StatusBroadcaster.hpp"
#include "wgnet/agent/WireGuardDriver.hpp"

namespace wgnet::agent
{

/**
 * @brief Periodic direct probing task: PINGs every peer endpoint every 5 s and sends a
 *        STUN binding request on the first tick and then every 60 s.
 */
class ProbeTask final : public PeriodicTask
{
public:
    /// @brief Creates the probe task.
    /// @param executor Executor driving the task timer.
    /// @param plane Data plane to probe through.
    ProbeTask (boost::asio::any_io_executor executor, DataPlane& plane);

private:
    /// @brief Probes peers and, every twelfth tick, performs STUN discovery.
    /// @return Coroutine completing after the probes were sent.
    boost::asio::awaitable<void> tick() override;

    DataPlane& dataPlane; ///< Target data plane.
    std::uint32_t tickCount = 0; ///< Number of executed ticks.
};

/**
 * @brief Periodic relay maintenance task: keeps UDP HELLOs and WebSocket fallbacks alive
 *        every 5 s and refreshes relay JWTs on the first tick and every 600 s.
 */
class RelayMaintenanceTask final : public PeriodicTask
{
public:
    /// @brief Callback receiving refreshed relay tokens.
    using TokensHandler = std::function<void (boost::container::flat_map<std::string, std::string>)>;

    /// @brief Creates the relay maintenance task.
    /// @param executor Executor driving the task timer.
    /// @param plane Data plane maintaining relay links.
    /// @param client Control-plane client used for relay token refresh.
    /// @param nodeToken Long-lived node bearer token.
    /// @param tokensHandler Callback applying refreshed tokens.
    RelayMaintenanceTask (boost::asio::any_io_executor executor,
                          DataPlane& plane,
                          ControlPlaneClient& client,
                          std::string nodeToken,
                          TokensHandler tokensHandler);

private:
    /// @brief Maintains relays and refreshes tokens when due.
    /// @return Coroutine completing after the step.
    boost::asio::awaitable<void> tick() override;

    DataPlane& dataPlane;             ///< Target data plane.
    ControlPlaneClient& controlPlane; ///< Control-plane client for token refresh.
    std::string nodeToken;            ///< Node bearer token.
    TokensHandler onTokens;           ///< Token handler.
    std::uint32_t tickCount = 0;      ///< Number of executed ticks.
};

/**
 * @brief Periodic status task: reconciles peer path states every 5 s, reprograms
 *        WireGuard when a path changed and publishes a `StatusReport` to observers.
 */
class StatusTask final : public PeriodicTask
{
public:
    /// @brief Supplies the current configuration version.
    using VersionProvider = std::function<std::string()>;

    /// @brief Reprograms the kernel WireGuard interface after a path change.
    using WireGuardApplier = std::function<void()>;

    /// @brief Creates the status task.
    /// @param executor Executor driving the task timer.
    /// @param plane Data plane providing peer and endpoint state.
    /// @param wireGuard Driver providing kernel counters.
    /// @param broadcaster Subject receiving the status reports.
    /// @param versionProvider Callback returning the applied configuration version.
    /// @param applyWireGuard Callback reprogramming WireGuard.
    StatusTask (boost::asio::any_io_executor executor,
                DataPlane& plane,
                WireGuardDriver& wireGuard,
                StatusBroadcaster& broadcaster,
                VersionProvider versionProvider,
                WireGuardApplier applyWireGuard);

private:
    /// @brief Reconciles, applies and publishes the status report.
    /// @return Coroutine completing after publication.
    boost::asio::awaitable<void> tick() override;

    DataPlane& dataPlane;              ///< Source of peer data.
    WireGuardDriver& wireGuard;        ///< Source of kernel counters.
    StatusBroadcaster& statusBroadcaster; ///< Observer subject.
    VersionProvider versionProvider;   ///< Version callback.
    WireGuardApplier wireGuardApplier; ///< WireGuard reprogram callback.
};

} // namespace wgnet::agent

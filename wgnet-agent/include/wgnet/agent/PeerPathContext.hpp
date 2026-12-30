#pragma once

#include <memory>
#include <string_view>

#include "wgnet/agent/PeerPathState.hpp"
#include "wgnet/agent/WireGuardDriver.hpp"

namespace wgnet::agent
{

class PeerEntry;

/**
 * @brief Context of the per-peer path State pattern.
 *
 * Holds the current `PeerPathState` and exposes observation/transition operations; peers
 * with only public endpoints start in the relay state, peers with a private endpoint
 * start in the fast-path state.
 */
class PeerPathContext
{
public:
    /// @brief Creates a context in the initial state selected from endpoint visibility.
    /// @param startInFastPath `true` when the peer advertises an RFC 1918 endpoint.
    explicit PeerPathContext (bool startInFastPath);

    /// @brief Reports whether the fast path is currently selected.
    /// @return `true` when the active state is `FastPathState`.
    bool isFastPath() const noexcept;

    /// @brief Returns the active state label.
    /// @return State name (`fast` or `relay`).
    std::string_view name() const noexcept;

    /// @brief Delegates one observation to the active state.
    /// @param peer Peer being observed.
    /// @param stat Latest kernel counters.
    /// @param shimMode Path mode reported by the shim.
    /// @return `true` when the state (and therefore the effective WG endpoint) changed.
    bool observe (const PeerEntry& peer, const WgStat& stat, std::string_view shimMode);

    /// @brief Replaces the active state (called by states on transitions).
    /// @param nextState New state instance.
    void transitionTo (std::shared_ptr<PeerPathState> nextState);

private:
    std::shared_ptr<PeerPathState> currentState; ///< Active state object.
};

} // namespace wgnet::agent

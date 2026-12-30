#pragma once

#include "wgnet/agent/PeerPathState.hpp"

namespace wgnet::agent
{

/**
 * @brief Relay state: the peer is reached through the userspace shim loopback endpoint.
 *
 * Promotes back to `FastPathState` as soon as the shim reports fresh direct PONG traffic.
 */
class RelayPathState final : public PeerPathState
{
public:
    /// @brief Reports the fast path as inactive.
    /// @return Always `false`.
    bool isFastPath() const noexcept override;

    /// @brief Returns the state label `relay`.
    /// @return `"relay"`.
    std::string_view name() const noexcept override;

    /// @brief Promotes to the fast path when the shim reports a healthy direct probe.
    /// @param context Context receiving the transition to `FastPathState` on promotion.
    /// @param peer Peer being observed (unused, kept for symmetry with the state interface).
    /// @param stat Latest kernel counters of the peer (unused in this state).
    /// @param shimMode Path mode reported by the shim (`direct` or `relay`).
    /// @return `true` when the state promoted back to the fast path.
    bool observe (PeerPathContext& context,
                  const PeerEntry& peer,
                  const WgStat& stat,
                  std::string_view shimMode) override;
};

} // namespace wgnet::agent

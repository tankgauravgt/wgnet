#pragma once

#include <cstdint>

#include "wgnet/agent/PeerPathState.hpp"

namespace wgnet::agent
{

/**
 * @brief Fast-path state: the peer uses its private RFC 1918 kernel endpoint.
 *
 * Demotes to `RelayPathState` after three consecutive observation windows with
 * outgoing progress but no incoming traffic, which indicates a silently broken direct path.
 */
class FastPathState final : public PeerPathState
{
public:
    /// @brief Creates the initial fast-path state.
    FastPathState() noexcept = default;

    /// @brief Reports the fast path as active.
    /// @return Always `true`.
    bool isFastPath() const noexcept override;

    /// @brief Returns the state label `fast`.
    /// @return `"fast"`.
    std::string_view name() const noexcept override;

    /// @brief Detects a stalled direct path from RX/TX counter deltas.
    /// @param context Context receiving the transition to `RelayPathState` on demotion.
    /// @param peer Peer being observed (unused, kept for symmetry with the state interface).
    /// @param stat Latest kernel counters of the peer.
    /// @param shimMode Path mode reported by the shim (unused in this state).
    /// @return `true` when the state demoted to the relay path.
    bool observe (PeerPathContext& context,
                  const PeerEntry& peer,
                  const WgStat& stat,
                  std::string_view shimMode) override;

private:
    static constexpr std::uint64_t stallThresholdBytes = 64;      ///< TX bytes per window considered as progress.
    static constexpr std::uint32_t stalledWindowsBeforeDemotion = 3; ///< Consecutive stalled windows before demotion.

    bool initialised = false;      ///< Whether the baseline counters were recorded.
    std::uint64_t rx = 0;          ///< RX bytes of the previous window.
    std::uint64_t tx = 0;          ///< TX bytes of the previous window.
    std::uint32_t stalledWindows = 0; ///< Consecutive stalled windows.
};

} // namespace wgnet::agent

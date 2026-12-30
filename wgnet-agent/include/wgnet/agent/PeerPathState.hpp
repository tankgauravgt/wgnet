#pragma once

#include <string_view>

#include "wgnet/agent/WireGuardDriver.hpp"

namespace wgnet::agent
{

class PeerPathContext;
class PeerEntry;

/**
 * @brief State interface of the per-peer path selection state machine.
 *
 * Concrete states (`FastPathState`, `RelayPathState`) decide, from WireGuard counter
 * windows and shim probe state, whether the kernel fast path stays enabled and
 * request transitions through the `PeerPathContext`.
 */
class PeerPathState
{
public:
    virtual ~PeerPathState() = default;

    /// @brief Reports whether the peer currently uses its private kernel endpoint.
    /// @return `true` for the fast-path state.
    virtual bool isFastPath() const noexcept = 0;

    /// @brief Returns the state name used in logs (`fast` or `relay`).
    /// @return Short state label.
    virtual std::string_view name() const noexcept = 0;

    /// @brief Feeds one reconciliation observation into the state machine.
    /// @param context Context owning the current state (target of transitions).
    /// @param peer Peer being observed.
    /// @param stat Latest kernel counters of the peer.
    /// @param shimMode Path mode reported by the shim (`direct` or `relay`).
    /// @return `true` when the effective path changed and WireGuard must be reprogrammed.
    virtual bool observe (PeerPathContext& context,
                          const PeerEntry& peer,
                          const WgStat& stat,
                          std::string_view shimMode) = 0;
};

} // namespace wgnet::agent

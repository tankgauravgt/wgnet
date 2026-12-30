#include "wgnet/agent/RelayPathState.hpp"

#include <memory>

#include "wgnet/agent/FastPathState.hpp"
#include "wgnet/agent/PeerEntry.hpp"
#include "wgnet/agent/PeerPathContext.hpp"

namespace wgnet::agent
{

bool RelayPathState::isFastPath() const noexcept
{
    return false;
}

std::string_view RelayPathState::name() const noexcept
{
    return "relay";
}

bool RelayPathState::observe (PeerPathContext& context,
                              const PeerEntry& peer,
                              const WgStat& stat,
                              std::string_view shimMode)
{
    (void) peer;
    (void) stat;

    if (shimMode != "direct")
        return false;

    context.transitionTo (std::make_shared<FastPathState>());
    return true;
}

} // namespace wgnet::agent

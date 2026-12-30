#include "wgnet/agent/FastPathState.hpp"

#include <memory>

#include "wgnet/agent/PeerEntry.hpp"
#include "wgnet/agent/PeerPathContext.hpp"
#include "wgnet/agent/RelayPathState.hpp"

namespace wgnet::agent
{

bool FastPathState::isFastPath() const noexcept
{
    return true;
}

std::string_view FastPathState::name() const noexcept
{
    return "fast";
}

bool FastPathState::observe (PeerPathContext& context,
                             const PeerEntry& peer,
                             const WgStat& stat,
                             std::string_view shimMode)
{
    (void) peer;
    (void) shimMode;

    if (! initialised)
    {
        rx = stat.rx;
        tx = stat.tx;
        initialised = true;
        return false;
    }

    const auto txDelta = stat.tx > tx ? stat.tx - tx : 0;
    const auto rxDelta = stat.rx > rx ? stat.rx - rx : 0;
    rx = stat.rx;
    tx = stat.tx;

    if (txDelta > stallThresholdBytes && rxDelta == 0)
        ++stalledWindows;
    else if (rxDelta > 0 || txDelta == 0)
        stalledWindows = 0;

    if (stalledWindows < stalledWindowsBeforeDemotion)
        return false;

    stalledWindows = 0;
    context.transitionTo (std::make_shared<RelayPathState>());
    return true;
}

} // namespace wgnet::agent

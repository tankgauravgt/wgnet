#include "wgnet/agent/PeerPathContext.hpp"

#include <utility>

#include "wgnet/agent/FastPathState.hpp"
#include "wgnet/agent/PeerEntry.hpp"
#include "wgnet/agent/RelayPathState.hpp"

namespace wgnet::agent
{

PeerPathContext::PeerPathContext (bool startInFastPath)
    : currentState (startInFastPath ? std::shared_ptr<PeerPathState> (std::make_shared<FastPathState>())
                                    : std::shared_ptr<PeerPathState> (std::make_shared<RelayPathState>()))
{
}

bool PeerPathContext::isFastPath() const noexcept
{
    return currentState != nullptr && currentState->isFastPath();
}

std::string_view PeerPathContext::name() const noexcept
{
    return currentState != nullptr ? currentState->name() : std::string_view ("relay");
}

bool PeerPathContext::observe (const PeerEntry& peer, const WgStat& stat, std::string_view shimMode)
{
    return currentState != nullptr && currentState->observe (*this, peer, stat, shimMode);
}

void PeerPathContext::transitionTo (std::shared_ptr<PeerPathState> nextState)
{
    currentState = std::move (nextState);
}

} // namespace wgnet::agent

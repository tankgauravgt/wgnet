#include "wgnet/agent/StatusBroadcaster.hpp"

#include <utility>

namespace wgnet::agent
{

void StatusBroadcaster::addObserver (std::shared_ptr<StatusObserver> observer)
{
    if (observer != nullptr)
        observers.push_back (std::move (observer));
}

void StatusBroadcaster::publish (const StatusReport& report)
{
    for (const auto& observer : observers)
    {
        if (observer != nullptr)
            observer->onStatus (report);
    }
}

} // namespace wgnet::agent

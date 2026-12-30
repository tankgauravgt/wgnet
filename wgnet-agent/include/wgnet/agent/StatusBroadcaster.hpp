#pragma once

#include <memory>

#include <boost/container/small_vector.hpp>

#include "wgnet/agent/StatusObserver.hpp"
#include "wgnet/agent/StatusReport.hpp"

namespace wgnet::agent
{

/**
 * @brief Subject of the status Observer pattern.
 *
 * `AgentRuntime` publishes each periodic `StatusReport`; registered observers
 * (`ControlStream`, `StatusCache`) react independently.
 */
class StatusBroadcaster
{
public:
    /// @brief Registers an observer.
    /// @param observer Observer to notify on every publication.
    void addObserver (std::shared_ptr<StatusObserver> observer);

    /// @brief Publishes one status report to all observers in registration order.
    /// @param report Report snapshot.
    void publish (const StatusReport& report);

private:
    boost::container::small_vector<std::shared_ptr<StatusObserver>, 4> observers; ///< Registered observers.
};

} // namespace wgnet::agent

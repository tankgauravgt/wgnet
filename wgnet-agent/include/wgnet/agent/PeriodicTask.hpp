#pragma once

#include <chrono>

#include <boost/asio/any_io_executor.hpp>
#include <boost/asio/awaitable.hpp>
#include <boost/asio/steady_timer.hpp>

namespace wgnet::agent
{

/**
 * @brief Template Method base of periodic agent activity.
 *
 * `run()` defines the fixed skeleton "execute one tick, wait for the interval, repeat";
 * concrete tasks implement `tick()` with the actual work.
 */
class PeriodicTask
{
public:
    /// @brief Creates the timer for the periodic loop.
    /// @param executor Executor driving the timer.
    /// @param intervalToUse Delay between two consecutive ticks.
    PeriodicTask (boost::asio::any_io_executor executor, std::chrono::milliseconds intervalToUse);

    virtual ~PeriodicTask() = default;

    PeriodicTask (const PeriodicTask&) = delete;
    PeriodicTask& operator= (const PeriodicTask&) = delete;

    /// @brief Runs the tick/wait loop until the timer is cancelled.
    /// @return Coroutine completing when the executor shuts down.
    boost::asio::awaitable<void> run();

protected:
    /// @brief Performs the task-specific work of one interval.
    /// @return Coroutine completing when the step is finished.
    virtual boost::asio::awaitable<void> tick() = 0;

private:
    boost::asio::steady_timer timer;   ///< Interval timer.
    std::chrono::milliseconds interval; ///< Configured period.
};

} // namespace wgnet::agent

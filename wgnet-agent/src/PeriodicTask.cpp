#include "wgnet/agent/PeriodicTask.hpp"

#include <utility>

#include <boost/asio/redirect_error.hpp>
#include <boost/asio/use_awaitable.hpp>

namespace wgnet::agent
{

namespace asio = boost::asio;

PeriodicTask::PeriodicTask (boost::asio::any_io_executor executor, std::chrono::milliseconds intervalToUse)
    : timer (std::move (executor)),
      interval (intervalToUse)
{
}

asio::awaitable<void> PeriodicTask::run()
{
    for (;;)
    {
        co_await tick();
        timer.expires_after (interval);
        boost::system::error_code error;
        co_await timer.async_wait (asio::redirect_error (asio::use_awaitable, error));

        if (error)
            co_return;
    }
}

} // namespace wgnet::agent

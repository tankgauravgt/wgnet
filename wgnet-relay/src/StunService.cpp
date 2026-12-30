#include "wgnet/relay/StunService.hpp"

#include <boost/asio/redirect_error.hpp>
#include <boost/asio/use_awaitable.hpp>

#include "wgnet/core/Stun.hpp"

namespace wgnet::relay
{

namespace asio = boost::asio;

StunService::StunService (asio::any_io_executor executor, const asio::ip::udp::endpoint& bindEndpoint)
    : socket (std::move (executor))
{
    socket.open (asio::ip::udp::v4());
    socket.set_option (asio::socket_base::reuse_address (true));
    socket.bind (bindEndpoint);
}

asio::awaitable<void> StunService::run()
{
    for (;;)
    {
        asio::ip::udp::endpoint sender;
        boost::system::error_code error;
        const auto received = co_await socket.async_receive_from (asio::buffer (receiveBuffer), sender,
                                                                  asio::redirect_error (asio::use_awaitable, error));

        if (error)
            break;

        const auto response = StunResponder::respond (
            std::span<const std::uint8_t> (receiveBuffer.data(), received), sender);

        if (response.has_value())
        {
            boost::system::error_code ignored;
            (void) socket.send_to (asio::buffer (*response), sender, 0, ignored);
        }
    }
}

void StunService::close()
{
    boost::system::error_code ignored;
    (void) socket.close (ignored);
}

} // namespace wgnet::relay

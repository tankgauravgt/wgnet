#pragma once

#include <array>
#include <cstdint>

#include <boost/asio/any_io_executor.hpp>
#include <boost/asio/awaitable.hpp>
#include <boost/asio/ip/udp.hpp>

namespace wgnet::relay
{

/**
 * @brief Asynchronous STUN binding responder bound to the relay's STUN port.
 */
class StunService
{
public:
    /// @brief Opens and binds the STUN UDP socket.
    /// @param executor Executor driving receive operations.
    /// @param bindEndpoint Local endpoint to bind.
    /// @throws boost::system::system_error When the socket cannot be opened or bound.
    StunService (boost::asio::any_io_executor executor, const boost::asio::ip::udp::endpoint& bindEndpoint);

    /// @brief Receives binding requests until the socket is closed.
    /// @return Coroutine completing when the socket is closed or fails.
    boost::asio::awaitable<void> run();

    /// @brief Closes the STUN socket, ending `run()`.
    void close();

private:
    boost::asio::ip::udp::socket socket;      ///< STUN UDP socket.
    std::array<std::uint8_t, 1500> receiveBuffer { }; ///< Reused receive buffer.
};

} // namespace wgnet::relay

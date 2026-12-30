#pragma once

#include <string>

#include <boost/asio/any_io_executor.hpp>
#include <boost/asio/awaitable.hpp>
#include <boost/asio/ip/tcp.hpp>

#include "wgnet/agent/LocalApiResponder.hpp"

namespace wgnet::agent
{

/**
 * @brief Loopback HTTP server exposing the agent's `/status` and `/peers` JSON endpoints.
 */
class LocalApiService
{
public:
    /// @brief Parses the listen address and opens the acceptor.
    /// @param executor Executor driving accept and connection coroutines.
    /// @param addressText Listen address (`127.0.0.1:51823`).
    /// @param responder Responder producing JSON bodies.
    /// @throws std::runtime_error When the address is invalid or cannot be bound.
    LocalApiService (boost::asio::any_io_executor executor, const std::string& addressText, const LocalApiResponder& responder);

    /// @brief Accepts connections until the acceptor is closed.
    /// @return Coroutine completing when the acceptor closes or fails.
    boost::asio::awaitable<void> run();

    /// @brief Closes the acceptor, ending `run()`.
    void close();

private:
    /// @brief Serves one HTTP request and closes the connection.
    /// @param socket Accepted client socket.
    /// @return Coroutine completing after the response was written or the client failed.
    boost::asio::awaitable<void> serveClient (boost::asio::ip::tcp::socket socket);

    boost::asio::ip::tcp::acceptor acceptor; ///< Loopback acceptor.
    const LocalApiResponder& responder;      ///< JSON responder callback target.
};

} // namespace wgnet::agent

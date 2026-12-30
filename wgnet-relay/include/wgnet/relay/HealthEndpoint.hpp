#pragma once

#include <boost/asio/any_io_executor.hpp>
#include <boost/asio/awaitable.hpp>
#include <boost/asio/ip/tcp.hpp>

namespace wgnet::relay
{

/**
 * @brief Plain HTTP health endpoint exposed by the relay on the internal HTTP port.
 *
 * Answers `GET /healthz` and `GET /readyz` with `200 {"status":"ok"}` and any other
 * target with `404`.
 */
class HealthEndpoint
{
public:
    /// @brief Opens, binds and listens on the health TCP endpoint.
    /// @param executor Executor driving accept operations.
    /// @param bindEndpoint Local address to bind.
    /// @throws boost::system::system_error When the listener cannot be created.
    HealthEndpoint (boost::asio::any_io_executor executor, const boost::asio::ip::tcp::endpoint& bindEndpoint);

    /// @brief Accepts health connections until the acceptor is closed.
    /// @return Coroutine completing when the acceptor is closed or fails.
    boost::asio::awaitable<void> run();

    /// @brief Closes the acceptor, ending `run()`.
    void close();

private:
    /// @brief Serves one HTTP request and closes the connection.
    /// @param socket Accepted client socket.
    /// @return Coroutine completing after the response was written or the client failed.
    boost::asio::awaitable<void> serveClient (boost::asio::ip::tcp::socket socket);

    boost::asio::ip::tcp::acceptor acceptor; ///< Health HTTP acceptor.
};

} // namespace wgnet::relay

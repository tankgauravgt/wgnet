#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include <boost/asio/any_io_executor.hpp>
#include <boost/asio/awaitable.hpp>

#include "wgnet/agent/NodeConfig.hpp"
#include "wgnet/agent/StatusObserver.hpp"
#include "wgnet/core/Uuid.hpp"
#include "wgnet/net/MessageStream.hpp"

namespace wgnet::agent
{

/**
 * @brief Keeps the node WebSocket stream to the control plane alive.
 *
 * Observer of `StatusBroadcaster`: caches the latest status JSON and a writer coroutine
 * pushes it to the control plane. Incoming `config` messages are parsed and forwarded
 * to the registered handler. Reconnects with exponential backoff (1 s to 30 s).
 */
class ControlStream final : public StatusObserver
{
public:
    /// @brief Handler invoked for every configuration pushed by the control plane.
    using ConfigHandler = std::function<void (NodeConfig)>;

    /// @brief Creates the stream client.
    /// @param executor Executor driving connect/read/write coroutines.
    /// @param serverUrl Control-plane base URL (`http://` or `https://`).
    /// @param nodeToken Long-lived node bearer token.
    /// @param insecureTls Skip TLS verification when `true`.
    /// @param configHandler Callback receiving pushed configurations.
    ControlStream (boost::asio::any_io_executor executor,
                   std::string serverUrl,
                   std::string nodeToken,
                   bool insecureTls,
                   ConfigHandler configHandler);

    /// @brief Runs the connect/reconnect loop until `stop()` is called.
    /// @return Coroutine completing after shutdown.
    boost::asio::awaitable<void> run();

    /// @brief Requests shutdown of the loop.
    void stop();

    /// @brief Caches the newest status report for transmission.
    /// @param report Status snapshot.
    void onStatus (const StatusReport& report) override;

private:
    /// @brief Connects one WebSocket stream to `/v1/stream`.
    /// @return Connected stream.
    /// @throws boost::system::system_error On connection or handshake failure.
    boost::asio::awaitable<std::shared_ptr<net::MessageStream>> connect();

    /// @brief Reads configuration messages until the connection closes.
    /// @param stream Connected stream.
    /// @return Coroutine completing when the stream closes.
    boost::asio::awaitable<void> runConnection (std::shared_ptr<net::MessageStream> stream);

    /// @brief Periodically writes the cached status while the stream is open.
    /// @param stream Connected stream.
    /// @return Coroutine completing when the stream closes.
    boost::asio::awaitable<void> writerLoop (std::shared_ptr<net::MessageStream> stream);

    /// @brief Parses and dispatches one pushed stream message.
    /// @param text Raw text message.
    void handleMessage (std::string_view text);

    /// @brief Sleeps for a delay.
    /// @param duration Duration to wait.
    /// @return Coroutine completing after the delay.
    boost::asio::awaitable<void> delay (std::chrono::milliseconds duration);

    boost::asio::any_io_executor executor; ///< Executor for all coroutines.
    std::string host;                      ///< Control-plane host.
    std::uint16_t port = 80;               ///< Control-plane port.
    bool useTls = false;                   ///< Whether to connect with WSS.
    std::string nodeToken;                 ///< Node bearer token.
    bool insecure = false;                 ///< TLS verification bypass flag.
    ConfigHandler onConfig;                ///< Configuration handler.
    bool stopping = false;                 ///< Shutdown flag (single I/O thread).
    std::string latestStatusJson;          ///< Latest serialised status object.
    bool statusDirty = false;              ///< Whether new status must be sent.
};

} // namespace wgnet::agent

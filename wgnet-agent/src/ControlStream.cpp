#include "wgnet/agent/ControlStream.hpp"

#include <algorithm>
#include <utility>

#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/steady_timer.hpp>
#include <boost/asio/use_awaitable.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/value.hpp>

#include "wgnet/agent/StatusReport.hpp"
#include "wgnet/core/Logger.hpp"
#include "wgnet/net/WebSocketFactory.hpp"

namespace wgnet::agent
{

namespace asio = boost::asio;

ControlStream::ControlStream (asio::any_io_executor executorToUse,
                              std::string serverUrl,
                              std::string token,
                              bool insecureTls,
                              ConfigHandler configHandler)
    : executor (std::move (executorToUse)),
      nodeToken (std::move (token)),
      insecure (insecureTls),
      onConfig (std::move (configHandler))
{
    const auto parsed = net::WebSocketFactory::parseServerUrl (serverUrl);

    if (parsed.has_value())
    {
        host = parsed->host;
        port = parsed->port;
        useTls = parsed->useTls;
    }
}

void ControlStream::stop()
{
    stopping = true;
}

void ControlStream::onStatus (const StatusReport& report)
{
    latestStatusJson = report.toJsonString();
    statusDirty = true;
}

asio::awaitable<void> ControlStream::delay (std::chrono::milliseconds duration)
{
    asio::steady_timer timer (executor);
    timer.expires_after (duration);
    co_await timer.async_wait (asio::use_awaitable);
}

asio::awaitable<std::shared_ptr<net::MessageStream>> ControlStream::connect()
{
    net::WebSocketFactory::HeaderList headers;
    headers.emplace_back ("Authorization", "Bearer " + nodeToken);
    const auto path = std::string ("/v1/stream");
    auto stream = co_await net::WebSocketFactory::connect (executor, host, port, path, useTls, insecure, std::move (headers));
    co_return std::shared_ptr<net::MessageStream> (std::move (stream));
}

void ControlStream::handleMessage (std::string_view text)
{
    try
    {
        const auto document = boost::json::parse (text);

        if (! document.is_object())
            return;

        const auto& object = document.as_object();
        const auto* type = object.if_contains ("type");

        if (type == nullptr || ! type->is_string() || type->as_string() != "config")
            return;

        const auto* config = object.if_contains ("config");

        if (config == nullptr || ! config->is_object())
            return;

        if (auto parsed = NodeConfig::fromJson (config->as_object()))
            onConfig (std::move (*parsed));
    }
    catch (const boost::system::system_error& error)
    {
        Logger::debug ("wgnet::agent::control_stream", std::string ("stream json: ") + error.what());
    }
}

asio::awaitable<void> ControlStream::writerLoop (std::shared_ptr<net::MessageStream> stream)
{
    for (;;)
    {
        if (stopping || ! stream->isOpen())
            co_return;

        if (statusDirty && ! latestStatusJson.empty())
        {
            statusDirty = false;
            const auto payload = std::string ("{\"type\":\"status\",\"status\":") + latestStatusJson + "}";

            try
            {
                co_await stream->writeText (payload);
            }
            catch (const boost::system::system_error&)
            {
                co_return;
            }
        }

        co_await delay (std::chrono::milliseconds (250));
    }
}

asio::awaitable<void> ControlStream::runConnection (std::shared_ptr<net::MessageStream> stream)
{
    statusDirty = ! latestStatusJson.empty();
    asio::co_spawn (executor,
                    [this, stream]() -> asio::awaitable<void> { co_await writerLoop (stream); },
                    asio::detached);

    for (;;)
    {
        const auto message = co_await stream->readMessage();

        if (! message.has_value())
            break;

        handleMessage (*message);

        if (stopping)
            break;
    }

    stream->close();
}

asio::awaitable<void> ControlStream::run()
{
    std::uint64_t backoffSeconds = 1;

    while (! stopping)
    {
        std::shared_ptr<net::MessageStream> stream;
        bool connected = false;

        try
        {
            stream = co_await connect();
            connected = true;
        }
        catch (const boost::system::system_error& error)
        {
            Logger::warn ("wgnet::agent::control_stream", std::string ("config stream: ") + error.what());
        }

        if (! connected)
        {
            co_await delay (std::chrono::seconds (backoffSeconds));
            backoffSeconds = std::min<std::uint64_t> (backoffSeconds * 2, 30);
            continue;
        }

        backoffSeconds = 1;
        Logger::info ("wgnet::agent::control_stream", "config stream connected");
        co_await runConnection (stream);

        if (stopping)
            break;

        Logger::warn ("wgnet::agent::control_stream", "config stream closed");
        co_await delay (std::chrono::seconds (1));
    }
}

} // namespace wgnet::agent

#include "wgnet/cli/ApiClient.hpp"

#include <stdexcept>
#include <utility>

#include <boost/asio/co_spawn.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/use_future.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/serialize.hpp>
#include <boost/json/value.hpp>

namespace wgnet::cli
{

namespace asio = boost::asio;

ApiClient::ApiClient (std::string serverUrl, std::optional<std::string> bearerToken)
    : server (std::move (serverUrl)),
      token (std::move (bearerToken))
{
    while (! server.empty() && server.back() == '/')
        server.pop_back();
}

net::HttpClient::Response ApiClient::execute (std::string_view method,
                                              std::string_view path,
                                              std::string_view body,
                                              std::string_view contentType) const
{
    asio::io_context ioContext;
    net::HttpClient http (ioContext.get_executor());
    net::HttpClient::HeaderList headers;

    if (! contentType.empty())
        headers.emplace_back ("Content-Type", std::string (contentType));

    if (token.has_value())
        headers.emplace_back ("Authorization", "Bearer " + *token);

    const auto url = server + std::string (path);
    auto future = asio::co_spawn (ioContext, http.execute (method, url, std::move (headers), body), asio::use_future);
    ioContext.run();

    try
    {
        return future.get();
    }
    catch (const boost::system::system_error& error)
    {
        throw std::runtime_error (std::string (method) + " " + std::string (path) + " failed: " + error.what());
    }
}

boost::json::value ApiClient::decode (const net::HttpClient::Response& response, std::string_view context)
{
    boost::json::value document;

    try
    {
        document = boost::json::parse (response.body);
    }
    catch (const boost::system::system_error& error)
    {
        if (response.status < 200 || response.status >= 300)
            throw std::runtime_error (std::string (context) + " failed " + std::to_string (response.status) + ": " + response.body);

        throw std::runtime_error (std::string (context) + " returned invalid JSON (" + error.what() + ")");
    }

    if (response.status < 200 || response.status >= 300)
    {
        std::string detail = response.body;

        if (document.is_object())
        {
            const auto& object = document.as_object();
            const auto* error = object.if_contains ("error");

            if (error == nullptr)
                error = object.if_contains ("message");

            if (error != nullptr && error->is_string())
                detail = std::string (error->as_string());
        }

        throw std::runtime_error (std::to_string (response.status) + ": " + detail);
    }

    return document;
}

boost::json::value ApiClient::get (std::string_view path) const
{
    return decode (execute ("GET", path, { }, { }), path);
}

boost::json::value ApiClient::post (std::string_view path, const boost::json::object& body) const
{
    return decode (execute ("POST", path, boost::json::serialize (body), "application/json"), path);
}

boost::json::value ApiClient::del (std::string_view path) const
{
    return decode (execute ("DELETE", path, { }, { }), path);
}

std::string ApiClient::putYaml (std::string_view path, std::string_view yamlText) const
{
    const auto response = execute ("PUT", path, yamlText, "application/yaml");

    if (response.status < 200 || response.status >= 300)
        throw std::runtime_error (std::to_string (response.status) + ": " + response.body);

    return response.body;
}

} // namespace wgnet::cli

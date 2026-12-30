#include "wgnet/agent/AgentState.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>

#include <sys/stat.h>

#include <boost/json/object.hpp>
#include <boost/json/parse.hpp>
#include <boost/json/serialize.hpp>
#include <boost/json/value.hpp>

namespace wgnet::agent
{

namespace
{
    /// @brief Reads a string field from a JSON object.
    /// @param document JSON object.
    /// @param key Field name.
    /// @return The value or an empty string.
    std::string stringField (const boost::json::object& document, const char* key)
    {
        const auto* value = document.if_contains (key);

        return value != nullptr && value->is_string() ? std::string (value->as_string()) : std::string();
    }
} // namespace

StateStore::StateStore (std::string directoryToUse)
    : directory (std::move (directoryToUse))
{
}

AgentState StateStore::load() const
{
    AgentState state;
    std::ifstream input (std::filesystem::path (directory) / "state.json");

    if (! input.is_open())
        return state;

    try
    {
        std::stringstream contents;
        contents << input.rdbuf();
        const auto document = boost::json::parse (contents.str());

        if (! document.is_object())
            return state;

        const auto& object = document.as_object();
        const auto* nodeId = object.if_contains ("node_id");

        if (nodeId != nullptr && nodeId->is_string())
            state.nodeId = Uuid::parse (nodeId->as_string());

        state.token = stringField (object, "token");
        state.privateKey = stringField (object, "private_key");
        state.publicKey = stringField (object, "public_key");
        state.overlayIp = stringField (object, "overlay_ip");
        state.server = stringField (object, "server");
    }
    catch (const boost::system::system_error&)
    {
        return AgentState();
    }

    return state;
}

void StateStore::save (const AgentState& state) const
{
    std::error_code error;
    std::filesystem::create_directories (directory, error);

    if (error)
        throw std::runtime_error ("cannot create state dir: " + error.message());

    boost::json::object document;
    document["node_id"] = state.nodeId.has_value() ? boost::json::value (state.nodeId->toString()) : boost::json::value (nullptr);
    document["token"] = state.token;
    document["private_key"] = state.privateKey;
    document["public_key"] = state.publicKey;
    document["overlay_ip"] = state.overlayIp;
    document["server"] = state.server;
    const auto path = std::filesystem::path (directory) / "state.json";
    std::ofstream output (path, std::ios::trunc);

    if (! output.is_open())
        throw std::runtime_error ("cannot write " + path.string());

    output << boost::json::serialize (document);
    output.close();
    ::chmod (path.c_str(), S_IRUSR | S_IWUSR);
}

} // namespace wgnet::agent

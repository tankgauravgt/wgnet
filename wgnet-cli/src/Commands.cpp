#include "wgnet/cli/Commands.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

#include <sys/stat.h>

#include <boost/algorithm/string/classification.hpp>
#include <boost/algorithm/string/split.hpp>
#include <boost/algorithm/string/trim.hpp>
#include <boost/json/array.hpp>
#include <boost/json/object.hpp>
#include <boost/json/serialize.hpp>
#include <boost/program_options.hpp>

#include "wgnet/cli/ApiClient.hpp"
#include "wgnet/core/Endpoints.hpp"

namespace wgnet::cli
{

namespace
{
    namespace po = boost::program_options;

    /// @brief Removes trailing slashes from a base URL.
    /// @param text URL text.
    /// @return The trimmed URL.
    std::string trimmedServer (std::string text)
    {
        while (! text.empty() && text.back() == '/')
            text.pop_back();

        return text;
    }

    /// @brief Parses command arguments with Boost.Program_options.
    /// @param arguments Raw sub-arguments.
    /// @param options Option description.
    /// @param positional Optional positional mapping.
    /// @return Parsed option values.
    /// @throws std::exception On unknown options or failed validation.
    po::variables_map parseOptions (const std::vector<std::string>& arguments,
                                    const po::options_description& options,
                                    const po::positional_options_description& positional = { })
    {
        po::variables_map variables;
        po::store (po::command_line_parser (arguments).options (options).positional (positional).run(), variables);
        po::notify (variables);
        return variables;
    }

    /// @brief Resolves the control-plane URL from `--server` or the stored session.
    /// @param context Shared CLI state.
    /// @return The base URL.
    /// @throws std::runtime_error When no server is known.
    std::string requireServer (const CliContext& context)
    {
        if (context.serverOption.has_value())
            return trimmedServer (*context.serverOption);

        if (context.config.server.has_value())
            return trimmedServer (*context.config.server);

        throw std::runtime_error ("--server or prior `wgnet login` is required");
    }

    /// @brief Returns the selected network identifier.
    /// @param context Shared CLI state.
    /// @return The tenant identifier.
    /// @throws std::runtime_error When no network was selected.
    std::string requireNetwork (const CliContext& context)
    {
        if (! context.config.networkId.has_value())
            throw std::runtime_error ("no network selected; run `wgnet network create NAME`");

        return *context.config.networkId;
    }

    /// @brief Reads a string field from a JSON object.
    /// @param object JSON object.
    /// @param key Field name.
    /// @param fallback Value returned when absent or non-string.
    /// @return The field value or @p fallback.
    std::string stringField (const boost::json::object& object, const char* key, std::string fallback = { })
    {
        const auto* value = object.if_contains (key);

        if (value == nullptr || ! value->is_string())
            return fallback;

        return std::string (value->as_string());
    }

    /// @brief Reads a boolean field from a JSON object.
    /// @param object JSON object.
    /// @param key Field name.
    /// @return `true` only when the field exists and is `true`.
    bool boolField (const boost::json::object& object, const char* key)
    {
        const auto* value = object.if_contains (key);
        return value != nullptr && value->is_bool() && value->as_bool();
    }

    /// @brief Prints a JSON value as compact JSON on one line.
    /// @param value Value to print.
    void printJson (const boost::json::value& value)
    {
        std::cout << boost::json::serialize (value) << "\n";
    }

    /// @brief Returns the loopback agent API base URL.
    /// @return URL from `WGNET_LOCAL_API_URL` or `http://127.0.0.1:51823`.
    std::string localApiBase()
    {
        const auto* configured = std::getenv ("WGNET_LOCAL_API_URL");
        return configured != nullptr ? trimmedServer (configured) : std::string ("http://127.0.0.1:51823");
    }

    /// @brief Splits a comma-separated tag list.
    /// @param text Raw tag list.
    /// @return Trimmed non-empty tags.
    std::vector<std::string> splitTags (const std::string& text)
    {
        std::vector<std::string> tags;
        std::vector<std::string> parts;
        boost::algorithm::split (parts, text, boost::algorithm::is_any_of (","));

        for (auto& part : parts)
        {
            boost::algorithm::trim (part);

            if (! part.empty())
                tags.push_back (part);
        }

        return tags;
    }

    /// @brief Returns the default `agent.yaml` path for `wgnet join`.
    /// @return `/etc/wgnet/agent.yaml` for root, `$HOME/.wgnet/agent.yaml` otherwise.
    std::filesystem::path defaultAgentConfigPath()
    {
        const auto* home = std::getenv ("HOME");
        const auto homePath = home != nullptr ? std::string (home) : std::string ("/root");
        return homePath == "/root" ? std::filesystem::path ("/etc/wgnet/agent.yaml")
                                   : std::filesystem::path (homePath) / ".wgnet" / "agent.yaml";
    }
} // namespace

std::string_view LoginCommand::name() const noexcept
{
    return "login";
}

std::string_view LoginCommand::summary() const noexcept
{
    return "login --email E --password P   sign in to the control plane";
}

int LoginCommand::execute (const std::vector<std::string>& arguments, CliContext& context) const
{
    po::options_description options ("login");
    options.add_options() ("email", po::value<std::string>()->required(), "account e-mail")
        ("password", po::value<std::string>()->required(), "account password");
    const auto variables = parseOptions (arguments, options);
    const auto base = context.serverOption.has_value()
                          ? trimmedServer (*context.serverOption)
                          : (context.config.server.has_value() ? trimmedServer (*context.config.server)
                                                               : throw std::runtime_error ("--server is required"));
    boost::json::object body;
    body["email"] = variables["email"].as<std::string>();
    body["password"] = variables["password"].as<std::string>();
    const ApiClient client (base, std::nullopt);
    const auto result = client.post ("/v1/auth/login", body).as_object();
    context.config.server = base;
    context.config.token = stringField (result, "token");
    context.store.save (context.config);
    const auto* user = result.if_contains ("user");
    const auto email = user != nullptr && user->is_object() ? stringField (user->as_object(), "email") : std::string();
    std::cout << "signed in as " << email << "\n";
    return 0;
}

std::string_view LogoutCommand::name() const noexcept
{
    return "logout";
}

std::string_view LogoutCommand::summary() const noexcept
{
    return "logout                         forget the stored token";
}

int LogoutCommand::execute (const std::vector<std::string>& arguments, CliContext& context) const
{
    (void) arguments;
    context.config.token.reset();
    context.store.save (context.config);
    std::cout << "signed out\n";
    return 0;
}

std::string_view NetworkCommand::name() const noexcept
{
    return "network";
}

std::string_view NetworkCommand::summary() const noexcept
{
    return "network list | create NAME     list or create tenants/networks";
}

int NetworkCommand::execute (const std::vector<std::string>& arguments, CliContext& context) const
{
    po::options_description options ("network");
    options.add_options() ("action", po::value<std::string>()->required(), "list or create") ("name", po::value<std::string>(), "network name");
    po::positional_options_description positional;
    positional.add ("action", 1).add ("name", 1);
    const auto variables = parseOptions (arguments, options, positional);
    const auto action = variables["action"].as<std::string>();
    const ApiClient client (requireServer (context), context.config.token);

    if (action == "list")
    {
        const auto tenants = client.get ("/v1/tenants");

        if (context.jsonOutput)
        {
            printJson (tenants);
            return 0;
        }

        for (const auto& entry : tenants.as_array())
        {
            const auto& tenant = entry.as_object();
            std::cout << stringField (tenant, "id") << "\t" << stringField (tenant, "name") << "\t"
                      << stringField (tenant, "network_id") << "\t" << stringField (tenant, "cidr") << "\n";
        }

        return 0;
    }

    if (action == "create")
    {
        if (! variables.count ("name"))
            throw std::runtime_error ("usage: wgnet network create NAME");

        boost::json::object body;
        body["name"] = variables["name"].as<std::string>();
        const auto tenant = client.post ("/v1/tenants", body).as_object();
        context.config.networkId = stringField (tenant, "id");
        context.store.save (context.config);
        std::cout << "created network " << stringField (tenant, "name") << " (" << stringField (tenant, "id") << ")\n";
        return 0;
    }

    throw std::runtime_error ("usage: wgnet network list | create NAME");
}

std::string_view KeyCommand::name() const noexcept
{
    return "key";
}

std::string_view KeyCommand::summary() const noexcept
{
    return "key create [--expires-hours N] create a one-time enrollment key";
}

int KeyCommand::execute (const std::vector<std::string>& arguments, CliContext& context) const
{
    po::options_description options ("key");
    options.add_options() ("action", po::value<std::string>()->required(), "create") ("expires-hours", po::value<unsigned>()->default_value (24), "validity in hours");
    po::positional_options_description positional;
    positional.add ("action", 1);
    const auto variables = parseOptions (arguments, options, positional);

    if (variables["action"].as<std::string>() != "create")
        throw std::runtime_error ("usage: wgnet key create [--expires-hours N]");

    const auto network = requireNetwork (context);
    const ApiClient client (requireServer (context), context.config.token);
    boost::json::object body;
    body["expires_in_hours"] = variables["expires-hours"].as<unsigned>();
    const auto result = client.post ("/v1/tenants/" + network + "/keys", body).as_object();
    std::cout << stringField (result, "key") << "\n";
    return 0;
}

std::string_view NodeCommand::name() const noexcept
{
    return "node";
}

std::string_view NodeCommand::summary() const noexcept
{
    return "node list | revoke ID | delete ID";
}

int NodeCommand::execute (const std::vector<std::string>& arguments, CliContext& context) const
{
    po::options_description options ("node");
    options.add_options() ("action", po::value<std::string>()->required(), "list, revoke or delete") ("id", po::value<std::string>(), "node id");
    po::positional_options_description positional;
    positional.add ("action", 1).add ("id", 1);
    const auto variables = parseOptions (arguments, options, positional);
    const auto action = variables["action"].as<std::string>();
    const auto network = requireNetwork (context);
    const ApiClient client (requireServer (context), context.config.token);

    if (action == "list")
    {
        const auto nodes = client.get ("/v1/tenants/" + network + "/nodes");

        if (context.jsonOutput)
        {
            printJson (nodes);
            return 0;
        }

        for (const auto& entry : nodes.as_array())
        {
            const auto& node = entry.as_object();
            const bool direct = boolField (node, "direct_active");
            const bool relay = boolField (node, "relay_active");
            const std::string path = direct && relay ? "direct+relay" : direct ? "direct" : relay ? "relay" : "pending";
            std::cout << stringField (node, "name") << "\t" << stringField (node, "overlay_ip") << "\t"
                      << stringField (node, "status") << "\t" << path << "\t" << (boolField (node, "revoked") ? "true" : "false") << "\n";
        }

        return 0;
    }

    if (! variables.count ("id"))
        throw std::runtime_error ("usage: wgnet node list | revoke ID | delete ID");

    const auto nodeId = variables["id"].as<std::string>();

    if (action == "revoke")
    {
        (void) client.post ("/v1/tenants/" + network + "/nodes/" + nodeId + "/revoke", boost::json::object { });
        std::cout << "revoked " << nodeId << "\n";
        return 0;
    }

    if (action == "delete")
    {
        (void) client.del ("/v1/tenants/" + network + "/nodes/" + nodeId);
        std::cout << "deleted " << nodeId << "\n";
        return 0;
    }

    throw std::runtime_error ("usage: wgnet node list | revoke ID | delete ID");
}

std::string_view PolicyCommand::name() const noexcept
{
    return "policy";
}

std::string_view PolicyCommand::summary() const noexcept
{
    return "policy get | apply FILE        show or replace the tenant policy";
}

int PolicyCommand::execute (const std::vector<std::string>& arguments, CliContext& context) const
{
    po::options_description options ("policy");
    options.add_options() ("action", po::value<std::string>()->required(), "get or apply") ("file", po::value<std::string>(), "policy YAML file");
    po::positional_options_description positional;
    positional.add ("action", 1).add ("file", 1);
    const auto variables = parseOptions (arguments, options, positional);
    const auto action = variables["action"].as<std::string>();
    const auto network = requireNetwork (context);
    const ApiClient client (requireServer (context), context.config.token);

    if (action == "get")
    {
        printJson (client.get ("/v1/tenants/" + network + "/policy"));
        return 0;
    }

    if (action == "apply")
    {
        if (! variables.count ("file"))
            throw std::runtime_error ("usage: wgnet policy apply FILE");

        std::ifstream input (variables["file"].as<std::string>());

        if (! input.is_open())
            throw std::runtime_error ("cannot read " + variables["file"].as<std::string>());

        std::stringstream contents;
        contents << input.rdbuf();
        std::cout << client.putYaml ("/v1/tenants/" + network + "/policy", contents.str()) << "\n";
        return 0;
    }

    throw std::runtime_error ("usage: wgnet policy get | apply FILE");
}

std::string_view RelayCommand::name() const noexcept
{
    return "relay";
}

std::string_view RelayCommand::summary() const noexcept
{
    return "relay list                     list relays";
}

int RelayCommand::execute (const std::vector<std::string>& arguments, CliContext& context) const
{
    (void) arguments;
    const ApiClient client (requireServer (context), context.config.token);
    printJson (client.get ("/v1/relays"));
    return 0;
}

std::string_view JoinCommand::name() const noexcept
{
    return "join";
}

std::string_view JoinCommand::summary() const noexcept
{
    return "join --key K --region R --name N --tags a,b [--insecure] [--agent-config PATH]";
}

int JoinCommand::execute (const std::vector<std::string>& arguments, CliContext& context) const
{
    po::options_description options ("join");
    options.add_options() ("key", po::value<std::string>()->required(), "enrollment key") ("region", po::value<std::string>()->required(), "region")
        ("name", po::value<std::string>()->required(), "node name") ("tags", po::value<std::string>()->default_value (""), "comma-separated tags")
        ("agent-config", po::value<std::string>(), "output path") ("insecure", po::bool_switch()->default_value (false), "skip TLS verification");
    const auto variables = parseOptions (arguments, options);
    const auto base = requireServer (context);
    const auto target = variables.count ("agent-config") ? std::filesystem::path (variables["agent-config"].as<std::string>()) : defaultAgentConfigPath();
    std::error_code directoryError;
    std::filesystem::create_directories (target.parent_path(), directoryError);
    std::ofstream output (target, std::ios::trunc);

    if (! output.is_open())
        throw std::runtime_error ("cannot write " + target.string());

    const auto tags = splitTags (variables["tags"].as<std::string>());
    output << "server: " << base << "\n"
           << "enrollment_key: " << variables["key"].as<std::string>() << "\n"
           << "region: " << variables["region"].as<std::string>() << "\n"
           << "name: " << variables["name"].as<std::string>() << "\n"
           << "insecure: " << (variables["insecure"].as<bool>() ? "true" : "false") << "\n"
           << "tags: [";

    for (std::size_t index = 0; index < tags.size(); ++index)
        output << (index > 0 ? ", " : "") << tags[index];

    output << "]\n";
    output.close();
    ::chmod (target.c_str(), S_IRUSR | S_IWUSR);
    std::cout << "wrote " << target.string() << "\n";
    return 0;
}

std::string_view StatusCommand::name() const noexcept
{
    return "status";
}

std::string_view StatusCommand::summary() const noexcept
{
    return "status | peers                 query the local agent API";
}

int StatusCommand::execute (const std::vector<std::string>& arguments, CliContext& context) const
{
    (void) arguments;
    (void) context;
    const ApiClient client (localApiBase(), std::nullopt);
    printJson (client.get ("/status"));
    return 0;
}

std::string_view PeersCommand::name() const noexcept
{
    return "peers";
}

std::string_view PeersCommand::summary() const noexcept
{
    return "peers                          list local peer paths";
}

int PeersCommand::execute (const std::vector<std::string>& arguments, CliContext& context) const
{
    (void) arguments;
    (void) context;
    const ApiClient client (localApiBase(), std::nullopt);
    printJson (client.get ("/peers"));
    return 0;
}

} // namespace wgnet::cli

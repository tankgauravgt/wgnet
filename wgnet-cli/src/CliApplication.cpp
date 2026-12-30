#include "wgnet/cli/CliApplication.hpp"

#include <exception>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "wgnet/cli/CommandRegistry.hpp"
#include "wgnet/cli/Commands.hpp"

namespace wgnet::cli
{

namespace
{
    /// @brief Builds the registry with all concrete commands.
    /// @return The populated registry.
    CommandRegistry createRegistry()
    {
        CommandRegistry registry;
        registry.add (std::make_shared<LoginCommand>());
        registry.add (std::make_shared<LogoutCommand>());
        registry.add (std::make_shared<NetworkCommand>());
        registry.add (std::make_shared<KeyCommand>());
        registry.add (std::make_shared<NodeCommand>());
        registry.add (std::make_shared<PolicyCommand>());
        registry.add (std::make_shared<RelayCommand>());
        registry.add (std::make_shared<JoinCommand>());
        registry.add (std::make_shared<StatusCommand>());
        registry.add (std::make_shared<PeersCommand>());
        return registry;
    }

    /// @brief Prints the global usage text with all registered commands.
    /// @param registry Command registry.
    void printUsage (const CommandRegistry& registry)
    {
        std::cout << "Usage: wgnet [--server URL] [--json] <command> [options]\n\nCommands:\n";

        for (const auto* command : registry.all())
            std::cout << "  " << command->summary() << "\n";
    }
} // namespace

int CliApplication::run (int argc, char** argv)
{
    const std::vector<std::string> arguments (argv + 1, argv + argc);
    std::optional<std::string> serverOption;
    bool jsonOutput = false;
    std::string verb;
    std::vector<std::string> subArguments;

    for (std::size_t index = 0; index < arguments.size();)
    {
        const auto& argument = arguments[index];

        if (argument == "--json")
        {
            jsonOutput = true;
            ++index;
            continue;
        }

        if (argument == "--server" && index + 1 < arguments.size())
        {
            serverOption = arguments[index + 1];
            index += 2;
            continue;
        }

        if (argument.rfind ("--server=", 0) == 0)
        {
            serverOption = argument.substr (9);
            ++index;
            continue;
        }

        if (! argument.empty() && argument.front() == '-')
        {
            std::cerr << "Error: unknown option " << argument << "\n";
            return 1;
        }

        verb = argument;
        subArguments.assign (arguments.begin() + static_cast<std::ptrdiff_t> (index + 1), arguments.end());
        break;
    }

    const auto registry = createRegistry();

    if (verb.empty())
    {
        printUsage (registry);
        return 1;
    }

    const auto* command = registry.find (verb);

    if (command == nullptr)
    {
        std::cerr << "Error: unknown command " << verb << "\n";
        printUsage (registry);
        return 1;
    }

    try
    {
        CliConfigStore store (CliConfigStore::defaultPath());
        CliContext context { jsonOutput, serverOption, store, store.load() };
        return command->execute (subArguments, context);
    }
    catch (const std::exception& error)
    {
        std::cerr << "Error: " << error.what() << "\n";
        return 1;
    }
}

} // namespace wgnet::cli

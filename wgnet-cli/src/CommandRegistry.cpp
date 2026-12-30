#include "wgnet/cli/CommandRegistry.hpp"

#include <utility>

namespace wgnet::cli
{

void CommandRegistry::add (std::shared_ptr<Command> command)
{
    if (command == nullptr)
        return;

    const auto verb = std::string (command->name());
    commands[verb] = std::move (command);
}

const Command* CommandRegistry::find (std::string_view name) const
{
    const auto iterator = commands.find (std::string (name));
    return iterator == commands.end() ? nullptr : iterator->second.get();
}

std::vector<const Command*> CommandRegistry::all() const
{
    std::vector<const Command*> result;
    result.reserve (commands.size());

    for (const auto& [verb, command] : commands)
    {
        (void) verb;
        result.push_back (command.get());
    }

    return result;
}

} // namespace wgnet::cli

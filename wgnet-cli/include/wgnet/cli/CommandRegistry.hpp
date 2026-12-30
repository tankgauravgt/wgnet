#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include <boost/container/flat_map.hpp>

#include "wgnet/cli/Command.hpp"

namespace wgnet::cli
{

/**
 * @brief Registry mapping command verbs to their `Command` objects.
 */
class CommandRegistry
{
public:
    /// @brief Registers a command under its verb.
    /// @param command Command instance.
    void add (std::shared_ptr<Command> command);

    /// @brief Resolves a command verb.
    /// @param name Command verb.
    /// @return Registered command, or `nullptr` when unknown.
    const Command* find (std::string_view name) const;

    /// @brief Lists all registered commands sorted by verb.
    /// @return Command pointers in registration-key order.
    std::vector<const Command*> all() const;

private:
    boost::container::flat_map<std::string, std::shared_ptr<Command>> commands; ///< Commands indexed by verb.
};

} // namespace wgnet::cli

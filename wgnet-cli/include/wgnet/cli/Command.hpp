#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "wgnet/cli/CliConfigStore.hpp"

namespace wgnet::cli
{

/**
 * @brief Shared state handed to every CLI command.
 */
struct CliContext
{
    bool jsonOutput = false;                  ///< `--json` global flag.
    std::optional<std::string> serverOption;  ///< `--server` global flag.
    CliConfigStore& store;                    ///< Persistence for the CLI session.
    CliConfig config;                         ///< Loaded CLI session (commands may update and save it).
};

/**
 * @brief Command interface of the CLI Command pattern.
 *
 * Each CLI verb is a self-contained object owning its option definitions and execution
 * logic; `CommandRegistry` resolves the verb and `CliApplication` invokes it.
 */
class Command
{
public:
    virtual ~Command() = default;

    /// @brief Returns the command verb (for example `login` or `agent`).
    /// @return The verb text.
    virtual std::string_view name() const noexcept = 0;

    /// @brief Returns a one-line help text for the command.
    /// @return The summary text.
    virtual std::string_view summary() const noexcept = 0;

    /// @brief Executes the command with its arguments.
    /// @param arguments Command arguments (without the verb).
    /// @param context Shared CLI state.
    /// @return Process exit code (0 on success).
    virtual int execute (const std::vector<std::string>& arguments, CliContext& context) const = 0;
};

} // namespace wgnet::cli

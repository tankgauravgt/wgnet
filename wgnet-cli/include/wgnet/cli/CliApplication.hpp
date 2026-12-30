#pragma once

namespace wgnet::cli
{

/**
 * @brief Facade of the `wgnet` CLI: parses global options, resolves the command and runs it.
 */
class CliApplication
{
public:
    /// @brief Runs the CLI with process arguments.
    /// @param argc Argument count.
    /// @param argv Argument vector.
    /// @return Process exit code.
    static int run (int argc, char** argv);
};

} // namespace wgnet::cli

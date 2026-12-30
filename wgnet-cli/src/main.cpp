#include <csignal>

#include "wgnet/cli/CliApplication.hpp"

/// @file main.cpp
/// @brief Entry point of the `wgnet-cli` management CLI.

/**
 * @brief Ignores SIGPIPE and dispatches to the CLI facade (`wgnet-cli`).
 * @param argc Argument count.
 * @param argv Argument vector.
 * @return Process exit code.
 */
int main (int argc, char** argv)
{
    std::signal (SIGPIPE, SIG_IGN);
    return wgnet::cli::CliApplication::run (argc, argv);
}

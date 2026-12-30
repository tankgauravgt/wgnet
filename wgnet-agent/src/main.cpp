#include <csignal>
#include <filesystem>
#include <iostream>
#include <string>

#include "wgnet/agent/AgentConfig.hpp"
#include "wgnet/agent/AgentRuntime.hpp"

/// @file main.cpp
/// @brief Entry point of the `wgnet-agent` node agent daemon.

/**
 * @brief Parses `--config PATH` and runs the agent runtime.
 * @param argc Argument count.
 * @param argv Argument vector.
 * @return Process exit code (0 on clean shutdown, 1 on startup failure).
 */
int main (int argc, char** argv)
{
    std::signal (SIGPIPE, SIG_IGN);
    auto configPath = wgnet::agent::AgentConfig::defaultPath();

    for (int index = 1; index < argc; ++index)
    {
        const std::string argument (argv[index]);

        if (argument == "--config" && index + 1 < argc)
        {
            configPath = argv[++index];
        }
        else if (argument.rfind ("--config=", 0) == 0)
        {
            configPath = argument.substr (9);
        }
        else
        {
            std::cerr << "Usage: wgnet-agent [--config PATH]\n";
            return 1;
        }
    }

    return wgnet::agent::AgentRuntime::run (configPath);
}

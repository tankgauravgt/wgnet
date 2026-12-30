#include <csignal>
#include <exception>

#include "wgnet/core/Logger.hpp"
#include "wgnet/relay/RelayConfigBuilder.hpp"
#include "wgnet/relay/RelayServer.hpp"

/// @file main.cpp
/// @brief Entry point of the `wgnet-relay` binary.

/**
 * @brief Builds the relay configuration and runs the relay until termination.
 * @param argc Argument count.
 * @param argv Argument vector (`--key=value` overrides environment variables).
 * @return Process exit code.
 */
int main (int argc, char** argv)
{
    std::signal (SIGPIPE, SIG_IGN);

    try
    {
        const auto config = wgnet::relay::RelayConfigBuilder().applyArguments (argc, argv).build();
        return wgnet::relay::RelayServer::run (config);
    }
    catch (const std::exception& error)
    {
        wgnet::Logger::error ("wgnet::relay::main", error.what());
        return 1;
    }
}

#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "wgnet/agent/WireGuardDriver.hpp"
#include "wgnet/core/ProcessRunner.hpp"

namespace wgnet::agent
{

/**
 * @brief Adapter that drives kernel WireGuard through the `ip` and `wg` command-line tools.
 */
class KernelWireGuard final : public WireGuardDriver
{
public:
    /// @brief Creates a driver for one interface.
    /// @param interfaceName Kernel interface name (for example `wgnet0`).
    /// @param stateDirectory Directory receiving `wg.conf`.
    /// @param listenPort WireGuard UDP listen port.
    /// @param maximumMtu Requested MTU (capped at 1390).
    KernelWireGuard (std::string interfaceName, std::string stateDirectory, std::uint16_t listenPort, std::uint32_t maximumMtu);

    /// @brief Programs address, MTU, route and peers via `ip` and `wg setconf`.
    /// @param overlayIp Local overlay IPv4 address.
    /// @param privateKey Local WireGuard private key.
    /// @param peers Peer entries to install.
    /// @throws std::runtime_error When any external command fails.
    void apply (std::string_view overlayIp, std::string_view privateKey, const std::vector<WgPeer>& peers) override;

    /// @brief Parses `wg show <interface> dump`.
    /// @return Peer statistics indexed by public key.
    boost::container::flat_map<std::string, WgStat> stats() const override;

private:
    /// @brief Renders the `wg.conf` file contents.
    /// @param privateKey Local private key.
    /// @param peers Peer entries.
    /// @return The configuration text.
    std::string renderConfiguration (std::string_view privateKey, const std::vector<WgPeer>& peers) const;

    /// @brief Runs a command and throws when it fails.
    /// @param arguments Command and arguments.
    /// @param context Human-readable failure context.
    /// @return Captured standard output.
    std::string runChecked (const std::vector<std::string>& arguments, std::string_view context) const;

    std::string interfaceName;  ///< Kernel interface name.
    std::string stateDirectory; ///< Directory receiving wg.conf.
    std::uint16_t listenPort = 51821; ///< WireGuard listen port.
    std::uint32_t mtu = 1390;   ///< Effective MTU (capped).
    ProcessRunner runner;       ///< External command runner.
};

} // namespace wgnet::agent

#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace wgnet::agent
{

/**
 * @brief Agent configuration loaded from the flat `agent.yaml` file.
 */
struct AgentConfig
{
    std::string server;                  ///< Control-plane base URL (for example `http://cp:8080`).
    std::string enrollmentKey;           ///< One-time enrollment key (`wgk_...`).
    std::string region;                  ///< Region label used for relay selection.
    std::string name;                    ///< Node name reported during enrollment.
    std::vector<std::string> tags;       ///< Node tags reported during enrollment.
    std::string interfaceName = "wgnet0"; ///< Kernel WireGuard interface name.
    std::string stateDir = "/var/lib/wgnet"; ///< Directory for state.json and wg.conf.
    std::uint16_t publicPort = 51820;    ///< Shim public UDP port (direct probes/data).
    std::uint16_t relayPort = 51822;     ///< Shim relay-delivery UDP port.
    std::uint16_t wgPort = 51821;        ///< Kernel WireGuard UDP listen port.
    std::uint32_t mtu = 1390;            ///< Maximum WireGuard MTU (capped at 1390).
    std::string localApi = "127.0.0.1:51823"; ///< Loopback status API listen address.
    bool insecure = false;               ///< Skip TLS verification (self-signed relay certificate).
    std::string relayMode = "auto";      ///< `auto`, `udp` or `tcp` relay transport preference.

    /// @brief Loads and parses an agent configuration file.
    /// @param path Path to `agent.yaml`.
    /// @return The parsed configuration.
    /// @throws std::runtime_error When the file cannot be read.
    static AgentConfig load (const std::filesystem::path& path);

    /// @brief Returns the default configuration path (`WGNET_AGENT_CONFIG` or `/etc/wgnet/agent.yaml`).
    /// @return Default configuration file path.
    static std::filesystem::path defaultPath();
};

} // namespace wgnet::agent

#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "wgnet/agent/FirewallDriver.hpp"
#include "wgnet/core/ProcessRunner.hpp"

namespace wgnet::agent
{

/**
 * @brief Adapter that applies the ingress policy through the `nft` command-line tool.
 */
class NftablesFirewall final : public FirewallDriver
{
public:
    /// @brief Creates a firewall driver for an overlay interface.
    /// @param interfaceName Overlay interface name (`wgnet0`).
    explicit NftablesFirewall (std::string interfaceName);

    /// @brief Replaces the `inet wgnet` table with the rendered ruleset.
    /// @param rules Compiled rules for this node.
    /// @param defaultAction `deny` or `allow`.
    /// @throws std::runtime_error When `nft` rejects the script.
    void apply (const std::vector<IngressRule>& rules, std::string_view defaultAction) override;

private:
    std::string interfaceName; ///< Overlay interface name.
    ProcessRunner runner;      ///< External command runner.
};

} // namespace wgnet::agent

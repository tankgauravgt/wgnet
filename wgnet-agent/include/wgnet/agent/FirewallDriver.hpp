#pragma once

#include <string_view>
#include <vector>

#include "wgnet/agent/NodeConfig.hpp"

namespace wgnet::agent
{

/**
 * @brief Abstract ingress policy driver (Target of the agent's firewall Adapter).
 */
class FirewallDriver
{
public:
    virtual ~FirewallDriver() = default;

    /// @brief Installs the compiled ingress policy for the overlay interface.
    /// @param rules Compiled rules for this node.
    /// @param defaultAction `deny` or `allow`.
    /// @throws std::runtime_error When the firewall program rejects the ruleset.
    virtual void apply (const std::vector<IngressRule>& rules, std::string_view defaultAction) = 0;
};

} // namespace wgnet::agent

#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "wgnet/agent/NodeConfig.hpp"

namespace wgnet::agent
{

/**
 * @brief Builder that renders the nftables ruleset for one overlay interface.
 *
 * Fluent construction:
 * `NftablesScriptBuilder ("wgnet0").withRules (config.ingress).withDefaultAction (config.defaultAction).build()`.
 */
class NftablesScriptBuilder
{
public:
    /// @brief Starts a ruleset for the given overlay interface.
    /// @param interfaceName Overlay interface name (`wgnet0`).
    explicit NftablesScriptBuilder (std::string interfaceName);

    /// @brief Sets the compiled ingress rules.
    /// @param rules Compiled rules for this node.
    /// @return `*this` for chaining.
    NftablesScriptBuilder& withRules (const std::vector<IngressRule>& rules);

    /// @brief Sets the default action applied when no rule matches.
    /// @param action `deny` or `allow`.
    /// @return `*this` for chaining.
    NftablesScriptBuilder& withDefaultAction (std::string_view action);

    /// @brief Produces the nftables script text.
    /// @return The complete ruleset (`table inet wgnet { ... }`).
    std::string build() const;

private:
    /// @brief Appends one rule line for a compiled ingress rule.
    /// @param script Output stream.
    /// @param rule Rule to render.
    void appendRule (std::string& script, const IngressRule& rule) const;

    std::string interfaceName;         ///< Overlay interface name.
    std::vector<IngressRule> rules;    ///< Rules to render.
    std::string defaultAction = "deny"; ///< Default action when no rule matches.
};

} // namespace wgnet::agent

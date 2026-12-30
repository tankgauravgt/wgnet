#include "wgnet/agent/NftablesScriptBuilder.hpp"

#include <sstream>
#include <utility>

namespace wgnet::agent
{

NftablesScriptBuilder::NftablesScriptBuilder (std::string interfaceNameToUse)
    : interfaceName (std::move (interfaceNameToUse))
{
}

NftablesScriptBuilder& NftablesScriptBuilder::withRules (const std::vector<IngressRule>& rulesToUse)
{
    rules = rulesToUse;
    return *this;
}

NftablesScriptBuilder& NftablesScriptBuilder::withDefaultAction (std::string_view action)
{
    defaultAction = std::string (action);
    return *this;
}

void NftablesScriptBuilder::appendRule (std::string& script, const IngressRule& rule) const
{
    if (rule.sources.empty())
        return;

    script += "    ip saddr { ";

    for (std::size_t index = 0; index < rule.sources.size(); ++index)
    {
        if (index > 0)
            script += ", ";

        script += rule.sources[index];
    }

    script += " } ";

    if (rule.protocol == "tcp" || rule.protocol == "udp")
    {
        if (rule.ports.empty())
            return;

        script += rule.protocol + " dport { ";

        for (std::size_t index = 0; index < rule.ports.size(); ++index)
        {
            if (index > 0)
                script += ", ";

            script += std::to_string (rule.ports[index]);
        }

        script += " } accept\n";
    }
    else if (rule.protocol == "icmp")
    {
        script += "meta l4proto icmp accept\n";
    }
    else
    {
        script += "accept\n";
    }
}

std::string NftablesScriptBuilder::build() const
{
    std::string script;
    script.reserve (512);
    script += "table inet wgnet {\n"
              "  chain input {\n"
              "    type filter hook input priority 0; policy accept;\n"
              "    iifname \""
              + interfaceName
              + "\" jump wgnet_in\n"
                "  }\n"
                "  chain wgnet_in {\n"
                "    ct state established,related accept\n";

    for (const auto& rule : rules)
        appendRule (script, rule);

    script += defaultAction == "allow" ? "    accept\n" : "    counter drop\n";
    script += "  }\n}\n";
    return script;
}

} // namespace wgnet::agent

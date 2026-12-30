#include "wgnet/agent/NftablesFirewall.hpp"

#include <stdexcept>
#include <utility>

#include "wgnet/agent/NftablesScriptBuilder.hpp"

namespace wgnet::agent
{

NftablesFirewall::NftablesFirewall (std::string interfaceNameToUse)
    : interfaceName (std::move (interfaceNameToUse))
{
}

void NftablesFirewall::apply (const std::vector<IngressRule>& rules, std::string_view defaultAction)
{
#if !defined(__linux__)
    throw std::runtime_error ("nftables backend is only available on Linux");
#else
    (void) runner.run ({ "nft", "delete", "table", "inet", "wgnet" });
    const auto script = NftablesScriptBuilder (interfaceName).withRules (rules).withDefaultAction (defaultAction).build();
    const auto result = runner.run ({ "nft", "-f", "-" }, script);

    if (! result.succeeded())
        throw std::runtime_error ("nft apply: " + result.failureText());
#endif
}

} // namespace wgnet::agent

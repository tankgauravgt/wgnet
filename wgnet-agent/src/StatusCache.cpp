#include "wgnet/agent/StatusCache.hpp"

namespace wgnet::agent
{

void StatusCache::onStatus (const StatusReport& report)
{
    latestReport = report;
}

const std::optional<StatusReport>& StatusCache::latest() const noexcept
{
    return latestReport;
}

} // namespace wgnet::agent

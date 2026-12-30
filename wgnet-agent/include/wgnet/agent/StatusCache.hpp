#pragma once

#include <optional>

#include "wgnet/agent/StatusObserver.hpp"
#include "wgnet/agent/StatusReport.hpp"

namespace wgnet::agent
{

/**
 * @brief Observer caching the most recent status report for the local API and diagnostics.
 */
class StatusCache final : public StatusObserver
{
public:
    /// @brief Stores the newest report.
    /// @param report The report snapshot.
    void onStatus (const StatusReport& report) override;

    /// @brief Returns the most recent report.
    /// @return The cached report, or `std::nullopt` before the first publication.
    const std::optional<StatusReport>& latest() const noexcept;

private:
    std::optional<StatusReport> latestReport; ///< Most recent report.
};

} // namespace wgnet::agent

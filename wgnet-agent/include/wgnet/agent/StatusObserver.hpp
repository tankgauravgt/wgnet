#pragma once

namespace wgnet::agent
{

struct StatusReport;

/**
 * @brief Observer interface for periodic status reports (Observer pattern).
 */
class StatusObserver
{
public:
    virtual ~StatusObserver() = default;

    /// @brief Receives a freshly built status report.
    /// @param report The report snapshot.
    virtual void onStatus (const StatusReport& report) = 0;
};

} // namespace wgnet::agent
